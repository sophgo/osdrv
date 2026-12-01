// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "vpu_common.h"
#include "vc_clk_bundle.h"
#include "vpu_debug.h"
#include "drv_venc.h"

/* Match venc.c's compile-time SBM trace switch. */
#ifndef VENC_SBM_DEBUG
#define VENC_SBM_DEBUG 1
#endif

#if VENC_SBM_DEBUG
extern struct sbm_dev *g_sbm_dev;
static void sbm_trace_ptr_state(const char *tag, int irq)
{
	void *base = g_sbm_dev ? g_sbm_dev->sbm_reg_base : NULL;
	u32 reg_00;
	u32 reg_0c;
	u32 reg_08;
	u32 reg_80;
	u32 reg_88;
	u32 reg_90;
	u32 reg_94;
	u32 push_cnt;
	u32 pop_cnt;

	if (!base)
		return;

	reg_00 = reg_read((u32 *)(base + 0x00));
	reg_0c = reg_read((u32 *)(base + 0x0c));
	reg_08 = reg_read((u32 *)(base + 0x08));
	reg_80 = reg_read((u32 *)(base + 0x80));
	reg_88 = reg_read((u32 *)(base + 0x88));
	reg_90 = reg_read((u32 *)(base + 0x90));
	reg_94 = reg_read((u32 *)(base + 0x94));
	push_cnt = reg_94 & 0x3f;
	pop_cnt = (reg_94 >> 16) & 0x3f;

	DRV_VENC_LOG("SBMDBG irq[%s] line=%d sw_ptr=%u hw_wptr=%u push=%u pop=%u pending=%u push_pos=%u "
		"[00]=%08x [08]=%08x [80]=%08x [88]=%08x [90]=%08x [94]=%08x\n",
		tag, irq, reg_0c & 0x1f, (reg_88 >> 16) & 0x1f,
		push_cnt, pop_cnt, (push_cnt - pop_cnt) & 0x3f,
		reg_90 & 0x3f, reg_00, reg_08, reg_80, reg_88, reg_90, reg_94);
}
#define SBM_IRQ_TRACE(tag, irq) sbm_trace_ptr_state((tag), (irq))
#else
#define SBM_IRQ_TRACE(tag, irq) do { } while (0)
#endif

#ifndef FPGA_PORTING
#define VPU_WORK_TIMEOUT_DELAY 10000
#define WAIT_TIMEOUT_DELAY 20000
#else
#define VPU_WORK_TIMEOUT_DELAY 100000
#define WAIT_TIMEOUT_DELAY 200000
#endif


struct vpu_manager *g_manager;
struct sbm_dev *g_sbm_dev;

#define SBM_IRQ_PUSH_MASK	(1U << 13)
#define SBM_IRQ_DONE_MASK	((1U << 0) | (1U << 1))
#define SBM_IRQ_WAIT_MASK	(SBM_IRQ_PUSH_MASK | SBM_IRQ_DONE_MASK)

struct sbm_wait_event {
	struct sbm_dev *dev;
	u32 mask;
};

#define osal_list_first_entry_or_null(ptr, type, member) \
    (osal_list_empty(ptr) ? NULL : osal_list_first_entry(ptr, type, member))

static int vpu_instance_remove_jobs(struct vpu_dev *vpu,
			     struct vpu_instance *instance)
{
	struct vpu_job *job = NULL, *n;

	/* clear instance pending list */
	osal_mutex_lock(&instance->pending_lock);
	osal_list_for_each_entry_safe(job, n,
				 &instance->pending_list,
				 pending_link) {
		/* abort job in jobqueue */
		osal_atomic_inc_return(&job->abort_request);
		osal_list_del_init(&job->pending_link);
		vpu_free_job(job);
	}
	osal_mutex_unlock(&instance->pending_lock);

	return 0;
}

static int
vpu_jobqueue_del_pending(struct vpu_jobqueue *queue,
			  struct vpu_job *job)
{
	if (!job->instance || !job->instance->vpu)
		return OSAL_EINVAL;

	osal_mutex_lock(&queue->pending_lock);
	osal_list_del_init(&job->queue_link);
	osal_mutex_unlock(&queue->pending_lock);

	return 0;
}

static struct vpu_job *
vpu_jobqueue_get_pending_job(struct vpu_jobqueue *queue)
{
	struct vpu_job *job = NULL;

	osal_mutex_lock(&queue->pending_lock);
	job = osal_list_first_entry_or_null(&queue->pending_list,
					struct vpu_job,
					queue_link);
	osal_mutex_unlock(&queue->pending_lock);

	return job;
}

static bool
vpu_jobqueue_is_running(struct vpu_jobqueue *queue)
{
	unsigned long flags;
	bool flag;

	osal_spin_lock_irqsave(&queue->running_lock, &flags);
	flag = !osal_list_empty(&queue->running_list);
	osal_spin_unlock_irqrestore(&queue->running_lock, &flags);

	return flag;
}

static int
vpu_jobqueue_pending_to_run(struct vpu_jobqueue *queue,
			     struct vpu_job *job)
{
	unsigned long flags;

	osal_mutex_lock(&queue->pending_lock);
	osal_spin_lock_irqsave(&queue->running_lock, &flags);
	osal_list_move_tail(&job->queue_link, &queue->running_list);
	osal_spin_unlock_irqrestore(&queue->running_lock, &flags);

	osal_mutex_unlock(&queue->pending_lock);

	return 0;
}

static int
vpu_jobqueue_add_pending(struct vpu_jobqueue *queue,
			     struct vpu_job *job)
{

	if (!job->instance || !job->instance->vpu)
		return OSAL_EINVAL;
	osal_mutex_lock(&queue->pending_lock);
	osal_list_add_tail(&job->queue_link, &queue->pending_list);
	osal_mutex_unlock(&queue->pending_lock);

	return 0;
}

static int
vpu_jobqueue_del_running(struct vpu_jobqueue *queue,
			  struct vpu_job *job)
{
	unsigned long flags;

	if (!job->instance || !job->instance->vpu)
		return OSAL_EINVAL;

	osal_spin_lock_irqsave(&queue->running_lock, &flags);
	osal_list_del_init(&job->queue_link);
	osal_spin_unlock_irqrestore(&queue->running_lock, &flags);
	return 0;
}

static struct vpu_instance *vpu_instance_init(void)
{
	struct vpu_instance *instance = osal_vzalloc(sizeof(*instance));

	if (!instance)
		return NULL;

	//instance->pid = current->pid;

	osal_mutex_init(&instance->pending_lock);
	OSAL_INIT_LIST_HEAD(&instance->pending_list);
	OSAL_INIT_LIST_HEAD(&instance->manager_link);
	OSAL_INIT_LIST_HEAD(&instance->instance_link);

	osal_atomic_set(&instance->job_count, 0);
	osal_atomic_set(&instance->release_request, 0);

	vpu_dbg_instance("instance %p init\n", instance);
	return instance;
}

static void vpu_instance_deinit_default(struct vpu_instance *instance)
{
	if (instance->vpu) {
		struct vpu_dev *vpu = instance->vpu;

		if (vpu->dev_ops->free_instance)
			vpu->dev_ops->free_instance(instance);
		vpu_instance_remove_jobs(vpu, instance);
	}

	if (instance->manager) {
		struct vpu_manager *manager = instance->manager;

		osal_mutex_lock(&manager->instance_lock);
		osal_list_del_init(&instance->manager_link);
		manager->instance_count--;
		osal_mutex_unlock(&manager->instance_lock);
	}
	osal_list_del_init(&instance->instance_link);
}

static void vpu_jobqueue_trigger_work(struct vpu_dev *vpu)
{
	//kthread_queue_work(&vpu->queue->worker, &vpu->work);
	vpu_debug(DEBUG_DEVICE, "dev %p triger work\n", vpu->reg_base);
	osal_wait_wakeup(&vpu->work_wait);
}

int vpu_instance_deinit(struct vpu_instance *instance)
{
	u32 job_count = osal_atomic_read(&instance->job_count);

	vpu_dbg_instance("instance %p:%d job %d release\n",
			instance, instance->index, job_count);
	if (job_count)
		return -1;

	if (instance->deinit)
		instance->deinit(instance);
	else
		vpu_err("invalid NULL instance deinit function\n");

	vpu_dbg_instance("instance %p:%d deinit\n", instance, instance->index);
	osal_mutex_destroy(&instance->pending_lock);
	osal_vfree(instance);
	return 0;
}

static void vpu_instance_attach_workqueue(struct vpu_instance *instance,
					 struct vpu_jobqueue *queue)
{
	vpu_dbg_instance("instance %p:%d attach\n", instance, instance->index);
	osal_mutex_lock(&queue->instance_lock);
	osal_list_add_tail(&instance->instance_link, &queue->instance_attach);
	osal_mutex_unlock(&queue->instance_lock);
}

static int
vpu_instance_push_pending(struct vpu_instance *instance,
			 struct vpu_job *job)
{
	osal_mutex_lock(&instance->pending_lock);
	osal_list_add_tail(&job->pending_link, &instance->pending_list);
	osal_mutex_unlock(&instance->pending_lock);

	return 0;
}

static int
vpu_instance_pop_pending(struct vpu_instance *instance,
			struct vpu_job *job)
{
	osal_mutex_lock(&instance->pending_lock);
	osal_list_del_init(&job->pending_link);
	osal_mutex_unlock(&instance->pending_lock);
	if(!osal_atomic_read(&job->abort_request)) {
		vpu_debug(DEBUG_TASK_INFO, "del instance pending & free job %p\n", job);
		vpu_free_job(job);
	}
	return 0;
}

static struct vpu_job *
vpu_instance_get_pending_job(struct vpu_instance *instance)
{
	struct vpu_job *job = NULL;

	osal_mutex_lock(&instance->pending_lock);
	job = osal_list_first_entry_or_null(&instance->pending_list,
					struct vpu_job,
					pending_link);
	osal_mutex_unlock(&instance->pending_lock);

	return job;

}


void vpu_job_timeout_process(struct vpu_dev *vpu)
{
	struct vpu_instance *instance = NULL;
	struct vpu_job *job = vpu->cur_job;

	if (!job) {
		vpu_err("job is null\n");
		return;
	}

	if (test_bit(TASK_STATE_DONE, &job->state)) {
		vpu_err("job has been done\n");
		return;
	}

	if (test_and_set_bit(TASK_STATE_HANDLE, &job->state)) {
		vpu_err("job has been handled\n");
		return;
	}

	if (!job->instance) {
		vpu_err("job %p, job->instance is null.\n", job);
		return;
	}
	instance = job->instance;

	if (!instance->vpu) {
		vpu_err("instance %p, instance->vpu is null.\n", instance);
		return;
	}

	/* hardware maybe dead, reset it */
	vpu_dev_reset(vpu);
	vpu_power_off(vpu);

	set_bit(TASK_STATE_TIMEOUT, &job->state);
	set_bit(TASK_STATE_DONE, &job->state);

	/* remove job from jobqueue running list */
	vpu_jobqueue_del_running(vpu->queue, job);

	/* Wake up the GET thread */
	osal_wait_wakeup(&job->wait);
	if (instance->callback)
		instance->callback(instance->chn_id);
	osal_spin_lock(&vpu->dev_spin_lock);
	vpu->cur_job = NULL;
	vpu->worker_state = VPU_STATE_IDLE;
	osal_spin_unlock(&vpu->dev_spin_lock);
}


static int vpu_process_job_default(struct vpu_instance *instance,
				struct vpu_job_msgs *msgs)
{
	struct vpu_job *job = NULL;
	struct vpu_dev *vpu = instance->vpu;

	if (!vpu) {
		vpu_err("clinet %d found invalid process function\n",
			instance->client_type);
		return OSAL_EINVAL;
	}
	if (vpu->dev_ops->alloc_job)
		job = vpu->dev_ops->alloc_job(instance, msgs);
	if (!job) {
		vpu_err("alloc job failed.\n");
		return -1;//OSAL_ENOMEM;
	}
	osal_wait_init(&job->wait);
	osal_atomic_set(&job->abort_request, 0);
	job->job_index = osal_atomic_read(&vpu->job_index);
	osal_atomic_inc_return(&vpu->job_index);
	vpu_time_record(job);
	//INIT_DELAYED_WORK(&job->timeout_work, vpu_job_timeout_work);
	osal_atomic_inc_return(&instance->job_count);
	vpu_instance_push_pending(instance, job);
	/* push current job to queue */
	osal_atomic_inc_return(&vpu->job_count);
	vpu_jobqueue_add_pending(vpu->queue, job);
	set_bit(TASK_STATE_PENDING, &job->state);
	/* trigger current queue to run job */
	vpu_jobqueue_trigger_work(vpu);
	return 0;
}
static int vpu_job_run(struct vpu_dev *vpu,
			struct vpu_job *job)
{
	int ret = 0;

	vpu_debug_enter();

	vpu_power_on(vpu);
	vpu_time_diff(job, "worker run");
	vpu_time_record(job);
	//vpu_debug_func(DEBUG_TASK_INFO, "run %s\n",
	//	       job->instance->pid, dev_name(vpu->dev));

	set_bit(TASK_STATE_START, &job->state);
	//schedule_delayed_work(&job->timeout_work,
	//		      msecs_to_jiffies(VPU_WORK_TIMEOUT_DELAY));
	job->irq_done = 0;
	job->timeout_skip = 0;
	if (vpu->dev_ops->run)
		vpu->dev_ops->run(vpu, job);
	vpu_debug_leave();

	return ret;
}

static void vpu_job_worker_default(struct vpu_dev *vpu)
{
	struct vpu_job *job;
	struct vpu_jobqueue *queue = vpu->queue;

	vpu_debug_enter();
again:
	job = vpu_jobqueue_get_pending_job(queue);
	if (!job)
		goto done;

	/* if job timeout or aborted, remove from que list */
	if (osal_atomic_read(&job->abort_request) > 0) {
		vpu_log("job is abort_request job %p\n", job);
		vpu_jobqueue_del_pending(queue, job);
		vpu_free_job(job);
		goto again;
	}

	/* get device for current job */
	vpu = job->instance->vpu;

	if (vpu_jobqueue_is_running(queue))
		job = NULL;

	/* Push a pending job to running queue */
	if (job) {
		struct vpu_dev *job_vpu = vpu_get_job_used_device(job, job->instance);

		vpu_jobqueue_pending_to_run(queue, job);
		set_bit(TASK_STATE_RUNNING, &job->state);
		osal_spin_lock(&vpu->dev_spin_lock);
		vpu->worker_state = VPU_STATE_RUNNING;
		osal_spin_unlock(&vpu->dev_spin_lock);
		if (vpu_job_run(job_vpu, job))
			vpu_jobqueue_del_running(queue, job);
		else
			goto again;
	}

done:
	osal_mutex_lock(&queue->instance_lock);
	while (queue->detach_count) {
		struct vpu_instance *instance = NULL;

		instance = osal_list_first_entry_or_null(&queue->instance_detach, struct vpu_instance,
						   instance_link);
		if (instance) {
			osal_list_del_init(&instance->instance_link);
			queue->detach_count--;
		}

		osal_mutex_unlock(&queue->instance_lock);

		if (instance) {
			//vpu_dbg_instance("%s detach count %d\n", dev_name(vpu->dev),
			//		queue->detach_count);
			vpu_instance_deinit(instance);
		}

		osal_mutex_lock(&queue->instance_lock);
	}
	osal_mutex_unlock(&queue->instance_lock);
}

static int get_job_wait_cond_func(const void *param)
{
	struct vpu_job *job = (struct vpu_job *)param;

	return test_bit(TASK_STATE_DONE, &job->state);
}

static int vpu_wait_result_default(struct vpu_instance *instance,
				   struct vpu_job_msgs *msgs)
{
	int ret;
	struct vpu_job *job;
	struct vpu_dev *vpu;

	job = vpu_instance_get_pending_job(instance);
	if (!job) {
		vpu_err("instance %p pending list is empty!\n", instance);
		return -1;//OSAL_EIO;
	}
	vpu = vpu_get_job_used_device(job, instance);
	/* Uninterruptible on purpose: the PM freezer's fake signal would kick
	 * us out mid-wait and be misread as a timeout below, aborting a
	 * healthy job and leaving job_count leaked (the abort path skips
	 * vpu_free_job) - strict suspend then fails with -EBUSY.  Real
	 * timeouts still fire; the wait is bounded by WAIT_TIMEOUT_DELAY. */
	ret = osal_wait_timeout_uninterruptible(&job->wait,
				 get_job_wait_cond_func, job,
				 WAIT_TIMEOUT_DELAY);

	if (ret > 0) {
		if (vpu->dev_ops->result)
			ret = vpu->dev_ops->result(vpu, job, msgs);
		else
			ret = 0;
		if (test_bit(TASK_STATE_TIMEOUT, &job->state))
			ret = OSAL_ETIME;
	} else {
		osal_atomic_inc_return(&job->abort_request);
		set_bit(TASK_STATE_ABORT, &job->state);
		vpu_err("timeout,instance %p:%d count %d cur_job %p index %d.\n",
			instance, instance->index,
			osal_atomic_read(&instance->job_count), job,
			job->job_index);
	}

	vpu_debug_func(DEBUG_TASK_INFO, "job %d\n",
		       job->job_index);
	vpu_instance_pop_pending(instance, job);
	return ret;
}

static int vpu_wait_result(struct vpu_instance *instance,
			   struct vpu_job_msgs *msgs)
{
	if (instance->wait_result)
		return instance->wait_result(instance, msgs);

	vpu_err("invalid NULL wait result function\n");
	return OSAL_EINVAL;
}

struct vpu_jobqueue *vpu_jobqueue_init(void)
{
	struct vpu_jobqueue *queue = osal_vzalloc(sizeof(*queue));
	if (!queue)
		return NULL;

	osal_mutex_init(&queue->instance_lock);
	osal_mutex_init(&queue->pending_lock);
	osal_spin_lock_init(&queue->running_lock);
	osal_mutex_init(&queue->dev_lock);
	OSAL_INIT_LIST_HEAD(&queue->instance_attach);
	OSAL_INIT_LIST_HEAD(&queue->instance_detach);
	OSAL_INIT_LIST_HEAD(&queue->pending_list);
	OSAL_INIT_LIST_HEAD(&queue->running_list);
	OSAL_INIT_LIST_HEAD(&queue->dev_list);

	queue->job_capacity = VPU_MAX_TASK_CAPACITY;
	osal_atomic_set(&queue->reset_request, 0);
	return queue;
}

static int vpu_process_request(struct vpu_instance *instance,
			       struct vpu_manager *manager,
			       struct vpu_request *req,
			       struct vpu_job_msgs *msgs)
{
	int ret = 0;
	struct vpu_dev *vpu;

	switch (req->cmd) {
	case VPU_CMD_SET_REG_WRITE:
	case VPU_CMD_SET_REG_READ: {
		msgs->flags |= req->flags;
		msgs->set_cnt++;
	} break;
	case VPU_CMD_POLL_HW_FINISH: {
		msgs->flags |= req->flags;
		msgs->poll_cnt++;
	} break;
	default: {
		vpu = instance->vpu;
		if (!vpu) {
			vpu_err("not find client %d\n",
				instance->client_type);
			return OSAL_EINVAL;
		}
		vpu_err("unknown cmd %x\n", req->cmd);
	} break;
	}
	return ret;
}

struct vpu_instance *vpu_instance_create(int client_type)
{
	int ret;
	struct vpu_dev *vpu;
	struct vpu_instance *instance = NULL;
	int device_type;

	if (!g_manager) {
		vpu_err("g_manager is no setup\n");
		return NULL;
	}
	instance = vpu_instance_init();
	if (!instance) {
		vpu_err("instance create fail\n");
		return NULL;
	}
	instance->manager = g_manager;
	instance->process_job = vpu_process_job_default;
	instance->wait_result = vpu_wait_result_default;
	instance->deinit = vpu_instance_deinit_default;
	if (instance->manager) {
		struct vpu_manager *manager = instance->manager;

		osal_mutex_lock(&manager->instance_lock);
		osal_list_add_tail(&instance->manager_link, &manager->instance_list);
		manager->instance_count++;
		osal_mutex_unlock(&manager->instance_lock);
	}
	client_type = array_index_nospec(client_type, VPU_CLIENT_BUTT);
	instance->client_type = (enum VPU_CLIENT_TYPE)client_type;

	// from client_type to device_type
	if( client_type == VPU_CLIENT_JPU_ENC || client_type == VPU_CLIENT_JPU_DEC)
		device_type = VPU_DEVICE_JPU;
	else
		device_type = VPU_DEVICE_VEPU;

	vpu = g_manager->sub_devices[device_type];
	if (!vpu) {
		vpu_err("vpu dev no setup\n");
		return NULL;
	}
	instance->vpu = vpu;
	if (vpu->dev_ops) {
		if (vpu->dev_ops->process_job)
			instance->process_job =
				vpu->dev_ops->process_job;

		if (vpu->dev_ops->wait_result)
			instance->wait_result =
				vpu->dev_ops->wait_result;

		if (vpu->dev_ops->deinit)
			instance->deinit = vpu->dev_ops->deinit;
	}
	instance->index = osal_atomic_read(&vpu->instance_index);
	osal_atomic_inc_return(&vpu->instance_index);
	if (vpu->dev_ops && vpu->dev_ops->init_instance) {
		ret = vpu->dev_ops->init_instance(instance);
		if (ret) {
			vpu_err("init instance fail");
			return NULL;
		}
	}
	vpu_instance_attach_workqueue(instance, vpu->queue);
	return instance;
}

int vpu_instance_register(struct vpu_instance *instance, void *fun, u32 chn_id)
{
	instance->callback = fun;
	instance->chn_id = chn_id;
	return 0;
}


int vpu_instance_destroy(struct vpu_instance *instance)
{
	vpu_debug_enter();
	if (!instance) {
		vpu_err("instance is null\n");
		return OSAL_EINVAL;
	}
	/* wait for job all done */
	osal_atomic_inc_return(&instance->release_request);

	vpu_instance_deinit(instance);

	return 0;
}

static inline int vpu_msg_is_last(struct vpu_request *req)
{
	int flag;

	if (req->flags & VPU_FLAGS_MULTI_MSG)
		flag = (req->flags & VPU_FLAGS_LAST_MSG) ? 1 : 0;
	else
		flag = 1;

	return flag;
}

static int vpu_process_job(struct vpu_instance *instance,
			    struct vpu_job_msgs *msgs)
{
	if (instance->process_job)
		return instance->process_job(instance, msgs);

	vpu_err("invalid NULL process job function\n");
	return OSAL_EINVAL;
}

static int check_cmd(u32 cmd)
{
	bool found = false;

	found = (cmd < VPU_CMD_SEND_BUTT) ? true : found;
	found = (cmd >= VPU_CMD_POLL_BASE && cmd < VPU_CMD_POLL_BUTT) ? true : found;

	return found ? 0 : OSAL_EINVAL;
}

static int extract_req(struct vpu_request *msg,
			    struct vpu_request *req)
{
	int ret = 0;

	req->cmd = msg->cmd;
	req->flags = msg->flags;
	req->size = msg->size;
	req->offset = msg->offset;
	req->data = msg->data;
	req->class_type = msg->class_type;

	ret = check_cmd(req->cmd);
	if (ret)
		vpu_err("cmd %x is not supproted.\n", req->cmd);

	return ret;
}

int vpu_instance_send_req(struct vpu_instance *instance,  void *reqs)
{
	struct vpu_job_msgs job_msgs;
	struct vpu_request *req = NULL;
	void *msg = reqs;
	int ret = 0;

	osal_memset(&job_msgs, 0, sizeof(job_msgs));
	do {
		req = &job_msgs.reqs[job_msgs.req_cnt];
		/* first, parse to fixed struct */
		{
			msg = (struct vpu_request *)msg;
			ret = extract_req(msg, req);
			if (ret)
				return OSAL_EOVERFLOW;

			msg += sizeof(struct vpu_request);
		}
		job_msgs.req_cnt++;
		/* check loop times */
		if (job_msgs.req_cnt > VPU_MAX_MSG_NUM) {
			vpu_err("fail, msg count %d more than %d.\n",
				job_msgs.req_cnt, VPU_MAX_MSG_NUM);
			return OSAL_EINVAL;
		}
		/* second, process request */
		ret = vpu_process_request(instance, instance->manager, req, &job_msgs);
		if (ret)
			return OSAL_EINVAL;
		/* last, process job message */
		if (vpu_msg_is_last(req)) {
			if (job_msgs.set_cnt > 0) {
				ret = vpu_process_job(instance, &job_msgs);
				if (ret)
					return ret;
			}
			if (job_msgs.poll_cnt > 0) {
				ret = vpu_wait_result(instance, &job_msgs);
				if (ret)
					return ret;
			}
		}
	} while (!vpu_msg_is_last(req));
	return 0;
}

int vpu_job_init(struct vpu_instance *instance, struct vpu_job *job)
{
	OSAL_INIT_LIST_HEAD(&job->pending_link);
	OSAL_INIT_LIST_HEAD(&job->queue_link);
	job->state = 0;
	job->instance = instance;

	return 0;
}

int vpu_job_finish(struct vpu_instance *instance,
		    struct vpu_job *job)
{
	struct vpu_dev *vpu = vpu_get_job_used_device(job, instance);

	if (vpu->dev_ops->finish)
		vpu->dev_ops->finish(vpu, job);

	set_bit(TASK_STATE_FINISH, &job->state);
	set_bit(TASK_STATE_DONE, &job->state);

	vpu_jobqueue_del_running(vpu->queue, job);
	vpu_time_diff(job, "hw_done");
	osal_spin_lock(&vpu->dev_spin_lock);
	vpu->cur_job = NULL;
	vpu->worker_state = VPU_STATE_IDLE;
	osal_spin_unlock(&vpu->dev_spin_lock);
	/* Wake up thread */
	osal_wait_wakeup(&job->wait);

	if (instance->callback)
		instance->callback(instance->chn_id);

	return 0;
}

void vpu_free_job(struct vpu_job *job)
{
	struct vpu_dev *vpu;
	struct vpu_instance *instance;

	if (!job->instance) {
		vpu_err("job %p, job->instance is null.\n", job);
		return;
	}
	instance = job->instance;

	vpu_debug_func(DEBUG_TASK_INFO, "job %d:%d free state 0x%lx abort %d\n",
				instance->index, job->job_index, job->state,
				osal_atomic_read(&job->abort_request));

	vpu = vpu_get_job_used_device(job, instance);
	if (vpu->dev_ops->free_job)
		vpu->dev_ops->free_job(instance, job);

	/* Decrease reference count */
	osal_atomic_dec_return(&instance->job_count);
	osal_atomic_dec_return(&vpu->job_count);
	osal_wait_wakeup(&vpu->suspend_wait);
	osal_wait_destroy(&job->wait);
}


int vpu_job_finalize(struct vpu_instance *instance,
		      struct vpu_job *job)
{
	job->state = 0;
	return 0;
}
static void vpu_attach_workqueue(struct vpu_dev *vpu,
				 struct vpu_jobqueue *queue)
{
	OSAL_INIT_LIST_HEAD(&vpu->queue_link);
	osal_mutex_lock(&queue->dev_lock);

	osal_list_add_tail(&vpu->queue_link, &queue->dev_list);
	vpu->queue = queue;

	if (queue->job_capacity > vpu->job_capacity)
		queue->job_capacity = vpu->job_capacity;

	osal_mutex_unlock(&queue->dev_lock);
}

static void vpu_detach_workqueue(struct vpu_dev *vpu)
{
	struct vpu_jobqueue *queue = vpu->queue;


	{
		osal_mutex_lock(&vpu->work_mutex);
		vpu->worker_stop = 1;
		osal_wait_wakeup(&vpu->work_finish_wait);
		osal_wait_wakeup(&vpu->work_wait);
		osal_mutex_unlock(&vpu->work_mutex);
	}

	if (vpu->work_job) {
		osal_kthread_destroy(vpu->work_job, 1);
		vpu->work_job = NULL;
	}
	{
		osal_mutex_lock(&vpu->isr_mutex);
		vpu->isr_stop = 1;
		osal_wait_wakeup(&vpu->isr_wait);
		osal_mutex_unlock(&vpu->isr_mutex);
	}
	if (vpu->isr_job) {
		osal_kthread_destroy(vpu->isr_job, 1);
		vpu->isr_job = NULL;
	}

	if (queue) {
		osal_mutex_lock(&queue->dev_lock);
		osal_list_del_init(&vpu->queue_link);
		vpu->queue = NULL;
		osal_mutex_unlock(&queue->dev_lock);
	}
	osal_mutex_destroy(&vpu->work_mutex);
	osal_wait_destroy(&vpu->work_wait);
	osal_wait_destroy(&vpu->work_finish_wait);
	osal_wait_destroy(&vpu->suspend_wait);
	osal_mutex_destroy(&vpu->isr_mutex);
	osal_spin_lock_destroy(&vpu->dev_spin_lock);
	osal_wait_destroy(&vpu->isr_wait);
}

static int vpu_attach_manager(struct vpu_dev *vpu, struct vpu_manager *manager)
{
	struct vpu_jobqueue *queue = NULL;
	int ret = 0;

	vpu->manager = g_manager;
	if (!vpu->manager) {
		vpu_err("failed attach manager\n");
		return OSAL_EINVAL;
	}
	if (vpu->jobqueue_node > VPU_DEVICE_BUTT) {
		vpu_err("jobqueue attach to invalid node %d\n",
			vpu->jobqueue_node);
		return OSAL_EINVAL;
	}
	queue = vpu->manager->job_queues[vpu->jobqueue_node];
	if (!queue) {
		vpu_err("jobqueue attach to invalid node %d\n",
			vpu->jobqueue_node);
		return -1;//OSAL_ENODEV;
	}
	vpu_attach_workqueue(vpu, queue);
	return ret;
}

int vpu_time_record(struct vpu_job *job)
{
	if (vpu_debug_unlikely(DEBUG_TIMING) && job)
		osal_gettimeofday(&job->start);

	return 0;
}

int vpu_time_diff(struct vpu_job *job, char *step)
{
	osal_timeval end;

	osal_gettimeofday(&end);
	vpu_debug(DEBUG_TIMING, "instance: %p, %s consume time: %ld us\n",
		job->instance, step,
		  (end.tv_sec  - job->start.tv_sec)  * 1000000 +
		  (end.tv_usec - job->start.tv_usec));

	return 0;
}

int vpu_get_clk_info(struct vpu_dev *vpu,
		     struct vpu_clk_info *clk_info,
		     const char *name)
{
	/*int index = of_property_match_string(vpu->dev->of_node,
					     "clock-names", name);

	if (index < 0)
		return OSAL_EINVAL;

	clk_info->clk = devm_clk_get(vpu->dev, name);*/

	return 0;
}

int vpu_power_on(struct vpu_dev *vpu)
{
	if (vpu->hw_ops->clk_on)
		vpu->hw_ops->clk_on(vpu);
	return 0;
}

int vpu_power_off(struct vpu_dev *vpu)
{

	if (vpu->hw_ops->clk_off)
		vpu->hw_ops->clk_off(vpu);

	return 0;
}

int vpu_dev_reset(struct vpu_dev *vpu)
{
	vpu_log("start resetting...\n");
	osal_atomic_set(&vpu->reset_request, 0);
	if (vpu->hw_ops->reset)
		vpu->hw_ops->reset(vpu);

	vpu_log("reset done\n");
	return 0;
}


int vpu_dev_handle_irq(int irq, void *param)
{
	struct vpu_dev *vpu = param;
	struct vpu_job *job = vpu->cur_job;
	int irq_ret = OSAL_IRQ_NONE;

	if (vpu->dev_ops->irq)
		irq_ret = vpu->dev_ops->irq(vpu);

	if (job) {
		if (irq_ret == OSAL_IRQ_WAKE_THREAD) {
			if (test_and_set_bit(TASK_STATE_HANDLE, &job->state)) {
				vpu_err("error, job has been handled, irq_status %08x\n",
					vpu->irq_status);
				irq_ret = OSAL_IRQ_HANDLED;
				goto done;
			}
			/* normal condition, set state and wake up isr thread */
			set_bit(TASK_STATE_IRQ, &job->state);
		}
	} else
		vpu_debug(DEBUG_IRQ_CHECK, "error, job is null\n");

	if (irq_ret == OSAL_IRQ_WAKE_THREAD) {
		osal_spin_lock(&vpu->dev_spin_lock);
		if (job)
			job->irq_done = 1;
		osal_wait_wakeup(&vpu->isr_wait);
		osal_spin_unlock(&vpu->dev_spin_lock);
	}
	irq_ret = OSAL_IRQ_HANDLED;
done:
	return irq_ret;
}

int vpu_dev_isr_sched(int irq, void *param)
{
	int ret = OSAL_IRQ_NONE;
	struct vpu_dev *vpu = param;
	struct vpu_job *job = NULL;

	osal_spin_lock(&vpu->dev_spin_lock);
	job = vpu->cur_job;
	if (job)
		job->irq_done = 0;
	osal_spin_unlock(&vpu->dev_spin_lock);
	if (vpu->dev_ops->isr)
		ret = vpu->dev_ops->isr(vpu);

	/* trigger current queue to run next job */
	if (ret == OSAL_IRQ_WAKE_THREAD) {
		vpu_power_off(vpu);
	    osal_wait_wakeup(&vpu->work_finish_wait);
	}

	return ret;
}

/*
 * PM domain gate over the per-device clock bundles.
 *
 * Suspend path (after vpu_dev_suspend_strict drained all hardware work):
 * each bundle that is currently on gets force-disabled and remembered
 * (vc_clk_bundle_pm_gate takes the bundle lock, so a concurrent runtime
 * on/off cannot interleave).  The CCF enable counts drop to zero, so the
 * shared clocks (bus, src0) actually stop once the last bundle releases
 * them - no manager-side refcount or snapshot machinery is needed.
 *
 * Resume path: re-enable exactly the bundles that were on.  Shared clocks
 * come back as soon as the first bundle re-enables them; codec-specific
 * restoration (coda9 firmware re-download etc.) is the caller's business.
 *
 * While gated, vc_clk_bundle_on() rejects new users, so a straggling
 * enable cannot resurrect the domain behind PM's back.
 */
int vpu_pm_gate_domain(struct vpu_manager *manager)
{
	int i;

	if (!manager)
		return -1;
	if (manager->domain_gated)
		return 0;

	for (i = 0; i < VPU_DEVICE_BUTT; i++) {
		struct vpu_dev *vpu = manager->sub_devices[i];

		if (!vpu)
			continue;
		vc_clk_bundle_pm_gate(&vpu->clk_bundle);
	}
	manager->domain_gated = true;
	return 0;
}

int vpu_pm_ungate_domain(struct vpu_manager *manager)
{
	int i;

	if (!manager)
		return -1;
	if (!manager->domain_gated)
		return 0;

	for (i = 0; i < VPU_DEVICE_BUTT; i++) {
		struct vpu_dev *vpu = manager->sub_devices[i];

		if (!vpu)
			continue;
		vc_clk_bundle_pm_restore(&vpu->clk_bundle);
	}
	manager->domain_gated = false;
	return 0;
}

static int job_finish_cond_func(const void *param)
{
	struct vpu_dev *vpu = (struct vpu_dev *)param;
	int flag = 0;

	osal_spin_lock(&vpu->dev_spin_lock);
	flag = vpu->worker_state != VPU_STATE_RUNNING;
	osal_spin_unlock(&vpu->dev_spin_lock);
	return flag;
}

static int job_queue_cond_func(const void *param)
{
	struct vpu_dev *vpu = (struct vpu_dev *)param;
	struct vpu_jobqueue *queue = vpu->queue;

	return (!osal_list_empty(&queue->pending_list)) || vpu->worker_stop;
}

static int isr_cond_func(const void *param)
{
	struct vpu_dev *vpu = (struct vpu_dev *)param;
	int flag = 0;

	osal_spin_lock(&vpu->dev_spin_lock);
	if (vpu->cur_job && vpu->cur_job->irq_done)
		flag = 1;
	osal_spin_unlock(&vpu->dev_spin_lock);
	return  flag || vpu->isr_stop;
}

int vpu_dev_work_thread(void *param) {
	struct vpu_dev *vpu = param;
	int  vpu_is_working = 0;

	while (!osal_kthread_should_stop()) {

		osal_mutex_lock(&vpu->work_mutex);
		if (vpu->worker_stop && (vpu->worker_state != VPU_STATE_RUNNING)) {
			vpu_debug(DEBUG_DEVICE,"stop\n");
			osal_mutex_unlock(&vpu->work_mutex);
			break;
		}
		osal_spin_lock(&vpu->dev_spin_lock);
		vpu_is_working = vpu->worker_state == VPU_STATE_RUNNING;
		osal_spin_unlock(&vpu->dev_spin_lock);
		if (vpu_is_working) {
			int ret;

			vpu_debug(DEBUG_DEVICE, "dev %p wait vpu idl in\n", vpu->reg_base);
			ret = osal_wait_timeout_interruptible(&vpu->work_finish_wait,
				job_finish_cond_func, vpu,
				VPU_WORK_TIMEOUT_DELAY);
			vpu_debug(DEBUG_DEVICE, "dev %p wait vpu idl done\n", vpu->reg_base);
			if (ret > 0)
				vpu_job_worker_default(vpu);
		} else {
			vpu_job_worker_default(vpu);
		}
		osal_mutex_unlock(&vpu->work_mutex);

		if (vpu->worker_state != VPU_STATE_RUNNING  && !vpu->worker_stop) {
			vpu_debug(DEBUG_DEVICE, "dev %p work_mutex wait\n", vpu->reg_base);
			osal_wait_interruptible(&vpu->work_wait, job_queue_cond_func, vpu);
		}
	}
	osal_kthread_exit();
	return 0;
}

int vpu_dev_isr_thread(void *param) {
	struct vpu_dev *vpu = param;

	while (!osal_kthread_should_stop()) {
		if (vpu->isr_stop)
			break;
		osal_mutex_lock(&vpu->isr_mutex);
		if(vpu->cur_job && vpu->cur_job->irq_done)
			vpu_dev_isr_sched(0, param);
		osal_mutex_unlock(&vpu->isr_mutex);
		if (!vpu->isr_stop) {
			vpu_debug(DEBUG_DEVICE, "dev %p isr_wait_mutex wait\n", vpu->reg_base);
			osal_wait_timeout_interruptible(&vpu->isr_wait,
				isr_cond_func, vpu, 100);
		}
	}
	osal_kthread_exit();
	return 0;
}

int vpu_dev_probe(struct vpu_dev *vpu,
		  struct vpu_manager *manager)
{
	int ret = 0;
	struct vpu_hw_info *hw_info = vpu->var->hw_info;
	const char *work_name = NULL;
	const char *isr_name = NULL;

	/* Prepare exactly the clocks this device's bundle enables.  Every
	 * handle the bundle holds (private AND shared) needs its own prepare
	 * before clk_enable - the CCF prepare count is per-handle.  Clocks
	 * acquired by other nodes (e.g. the vc_drv node) are separate handles
	 * prepared by their owners. */
	vc_clk_bundle_prepare(&vpu->clk_bundle);

	if(vpu->var->device_type == VPU_DEVICE_VEPU) {
		work_name = "vepu_work";
		isr_name = "vepu_isr";
	} else if (vpu->var->device_type == VPU_DEVICE_JPU) {
		work_name = "jpu_work";
		isr_name = "jpu_isr";
	} else {
		work_name = "";
		isr_name = "";
	}

	vpu->job_capacity = 1;
	vpu->hw_ops = vpu->var->hw_ops;
	vpu->dev_ops = vpu->var->dev_ops;
	osal_atomic_set(&vpu->power_enabled, 0);

	/* Get and attach to manager */
	ret = vpu_attach_manager(vpu, manager);
	if (ret) {
		vpu_err("failed to attach manager\n");
		return -1;
	}
	osal_spin_lock_init(&vpu->dev_spin_lock);
	osal_mutex_init(&vpu->work_mutex);
	osal_wait_init(&vpu->work_wait);
	osal_wait_init(&vpu->work_finish_wait);
	osal_wait_init(&vpu->suspend_wait);
	vpu->work_job = osal_kthread_create(vpu_dev_work_thread,
		vpu, work_name, 4096);
	osal_kthread_set_priority(vpu->work_job, OSAL_TASK_PRIORITY_HIGH);

	osal_mutex_init(&vpu->isr_mutex);
	osal_wait_init(&vpu->isr_wait);
	vpu->isr_job = osal_kthread_create(vpu_dev_isr_thread,
		vpu, isr_name, 8192);
	osal_kthread_set_priority(vpu->isr_job, OSAL_TASK_PRIORITY_HIGH);
	osal_atomic_set(&vpu->reset_request, 0);
	osal_atomic_set(&vpu->instance_index, 0);
	osal_atomic_set(&vpu->job_count, 0);
	osal_atomic_set(&vpu->job_index, 0);

	if (vpu->hw_ops->init) {
		ret = vpu->hw_ops->init(vpu);
		if (ret)
			goto failed;
	}
	/* read hardware id */
	if (hw_info->reg_id >= 0) {
		if (vpu->hw_ops->clk_on)
			vpu->hw_ops->clk_on(vpu);

		hw_info->hw_id = vpu_read(vpu, hw_info->reg_id);
		if (vpu->hw_ops->clk_off)
			vpu->hw_ops->clk_off(vpu);
	}
	return ret;
failed:
	vpu_detach_workqueue(vpu);
	return ret;
}

int vpu_dev_remove(struct vpu_dev *vpu)
{
	if (vpu->hw_ops->exit)
		vpu->hw_ops->exit(vpu);

	vc_clk_bundle_unprepare(&vpu->clk_bundle);
	vpu_detach_workqueue(vpu);
	/* worker/isr threads are gone now; the bundle lock is last to die */
	vc_clk_bundle_deinit(&vpu->clk_bundle);
	//device_init_wakeup(vpu->dev, false);
	return 0;
}

static int vpu_job_cond_func(const void *param)
{
	struct vpu_dev *vpu = (struct vpu_dev *)param;

	return !osal_atomic_read(&vpu->job_count);
}

void vpu_dev_suspend(struct vpu_manager *manager)
{
	int ret;
	int i;

	vpu_log("suspend in\n");
	for (i = 0; i < VPU_DEVICE_BUTT; i++) {
		if (manager && manager->sub_devices[i]) {
			struct vpu_dev *vpu = manager->sub_devices[i];

			ret = osal_wait_timeout_interruptible(&vpu->suspend_wait,
				vpu_job_cond_func, vpu,
				VPU_WORK_TIMEOUT_DELAY);
			if (ret <= 0)
				vpu_err("wait total %d running time out\n",
					osal_atomic_read(&vpu->job_count));
			}
	}
	vpu_log("suspend success\n");
}

/*
 * Strict drain for system suspend: unlike vpu_dev_suspend(), a job-count
 * timeout is an error.  Callers (vc_drv PM) use the return value to abort
 * the suspend so no clocks are gated while hardware is still running.
 * OSAL_EBUSY (-16) matches linux -EBUSY so the PM core treats it as "busy".
 */
int vpu_dev_suspend_strict(struct vpu_manager *manager)
{
	int ret;
	int i;

	if (!manager)
		return 0;

	for (i = 0; i < VPU_DEVICE_BUTT; i++) {
		struct vpu_dev *vpu = manager->sub_devices[i];

		if (!vpu)
			continue;

		ret = osal_wait_timeout_interruptible(&vpu->suspend_wait,
			vpu_job_cond_func, vpu, VPU_WORK_TIMEOUT_DELAY);
		if (ret <= 0) {
			vpu_err("dev %d busy at suspend: %d jobs running\n",
				i, osal_atomic_read(&vpu->job_count));
			return OSAL_EBUSY;
		}
	}
	return 0;
}

int vpu_remove_driver(struct vpu_manager *manager, int i)
{
	if (manager && manager->sub_devices[i]) {
		struct vpu_dev *vpu = manager->sub_devices[i];

		if (vpu->var->device_type == VPU_DEVICE_VEPU)
			venc_remove(manager->sub_devices[i]);
		else if (vpu->var->device_type == VPU_DEVICE_JPU)
			jpu_remove(manager->sub_devices[i]);
		manager->sub_devices[i] = NULL;
	}
	return 0;
}

int vpu_dev_register_manager(struct vpu_dev *vpu, struct vpu_manager *manager)
{
	enum VPU_DEVICE_TYPE device_type = vpu->var->device_type;

	manager->sub_devices[device_type] = vpu;
	set_bit(device_type, &manager->hw_support);

	return 0;
}

int sbm_irq_handler(int irq, void *param)
{
	struct vpu_dev *vpu = param;
	struct sbm_dev *sbm_dev = vpu ? &vpu->sbm_ctx : NULL;
	int irq_ret = OSAL_IRQ_NONE;
	u32 irq_status = 0;
	unsigned long flags;
	/* Snapshot producer state before the device-specific handler acks IRQ. */
	SBM_IRQ_TRACE("enter", irq);

	if (!sbm_dev)
		return irq_ret;

	/*
	 * REG_SBM + 0x08 is both the interrupt source latch and the enable/ack
	 * register on this block.  Read it before venc_sbm_irq() clears the bits,
	 * otherwise the waiter cannot distinguish PUSH from frame-done IRQs.
	 */
	irq_status = reg_read((u32 *)(sbm_dev->sbm_reg_base + 0x08));
	if (vpu->dev_ops->sbm_irq)
		irq_ret = vpu->dev_ops->sbm_irq(vpu);

	osal_spin_lock_irqsave(&sbm_dev->s_sbm_lock, &flags);
	sbm_dev->s_sbm_interrupt_status |= irq_status & SBM_IRQ_WAIT_MASK;
	sbm_dev->s_sbm_interrupt_flag =
		!!sbm_dev->s_sbm_interrupt_status;
	osal_spin_unlock_irqrestore(&sbm_dev->s_sbm_lock, &flags);
	osal_wait_wakeup(&sbm_dev->s_sbm_interrupt_wait_q);
	SBM_IRQ_TRACE("wake", irq);

	return irq_ret;
}

void wake_sbm_waitting(void)
{
	unsigned long flags;

	if (!g_sbm_dev)
		return;
	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	g_sbm_dev->s_sbm_exit_flag = 1;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
	osal_wait_wakeup(&g_sbm_dev->s_sbm_interrupt_wait_q);
}

void poll_wake_sbm_waitting(void)
{
	unsigned long flags;

	if (!g_sbm_dev)
		return;
	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	g_sbm_dev->s_sbm_poll_flag = 1;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
	osal_wait_wakeup(&g_sbm_dev->s_sbm_interrupt_wait_q);
}

void reset_wake_sbm_waitting(void)
{
	unsigned long flags;

	if (!g_sbm_dev)
		return;
	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	g_sbm_dev->s_sbm_reset = 1;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
	osal_wait_wakeup(&g_sbm_dev->s_sbm_interrupt_wait_q);
}

void clean_sbm_exit_flag(void)
{
	unsigned long flags;

	if (!g_sbm_dev)
		return;
	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	g_sbm_dev->s_sbm_exit_flag = 0;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
}

static int get_sbm_wait_cond_func(const void *param)
{
	struct sbm_wait_event *event = (struct sbm_wait_event *)param;
	struct sbm_dev *sbm_dev = event ? event->dev : NULL;
	unsigned long flags;
	int ret;

	if (!sbm_dev)
		return 0;

	osal_spin_lock_irqsave(&sbm_dev->s_sbm_lock, &flags);
	ret = (sbm_dev->s_sbm_interrupt_status & event->mask) ||
	      sbm_dev->s_sbm_exit_flag || sbm_dev->s_sbm_reset ||
	      sbm_dev->s_sbm_poll_flag;
	osal_spin_unlock_irqrestore(&sbm_dev->s_sbm_lock, &flags);

	return ret;
}

int sbm_wait_interrupt_event(int timeout, u32 mask, u32 *status);

int sbm_wait_interrupt(int timeout)
{
	u32 status = 0;

	return sbm_wait_interrupt_event(timeout, SBM_IRQ_DONE_MASK, &status);
}

int sbm_wait_interrupt_event(int timeout, u32 mask, u32 *status)
{
	int ret;
	unsigned long flags;
	struct sbm_wait_event event;

	if (!g_sbm_dev || !status)
		return -1;

	event.dev = g_sbm_dev;
	event.mask = mask;
	ret = osal_wait_timeout_interruptible(
			&g_sbm_dev->s_sbm_interrupt_wait_q,
			get_sbm_wait_cond_func, &event,
			timeout);
	if (!ret)
		return -1;

	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	*status = g_sbm_dev->s_sbm_interrupt_status & mask;
	g_sbm_dev->s_sbm_interrupt_status &= ~mask;
	g_sbm_dev->s_sbm_poll_flag = 0;
	g_sbm_dev->s_sbm_reset = 0;
	g_sbm_dev->s_sbm_interrupt_flag =
		!!g_sbm_dev->s_sbm_interrupt_status;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
	return ret;
}

void clean_sbm_interrupt_flag(void)
{
	unsigned long flags;

	if (!g_sbm_dev)
		return;
	osal_spin_lock_irqsave(&g_sbm_dev->s_sbm_lock, &flags);
	g_sbm_dev->s_sbm_interrupt_flag = 0;
	g_sbm_dev->s_sbm_interrupt_status = 0;
	osal_spin_unlock_irqrestore(&g_sbm_dev->s_sbm_lock, &flags);
}

enum REG_TYPE {
	REG_SBM = 0,
	REG_REMAP,
} ;

unsigned int vc_lite_mmu_read_reg(enum REG_TYPE e_reg_type, u32 addr)
{
	u32 *reg_addr = NULL;

	switch (e_reg_type) {
	case REG_SBM:
		reg_addr = (u32 *)(g_sbm_dev->sbm_reg_base + addr);
		break;
	case REG_REMAP:
		reg_addr = (u32 *)(g_sbm_dev->mmu_reg_base + addr);
		break;
	default:
		break;
	}

	if (!reg_addr)
		return 0;

	return reg_read(reg_addr);
}

void vc_lite_mmu_write_reg(enum REG_TYPE e_reg_type, u32 addr, u32 data)
{
	u32 *reg_addr = NULL;

	switch (e_reg_type) {
	case REG_SBM:
		reg_addr = (u32 *)(g_sbm_dev->sbm_reg_base + addr);
		break;
	case REG_REMAP:
		reg_addr = (u32 *)(g_sbm_dev->mmu_reg_base + addr);
		break;
	default:
		break;
	}

	if (!reg_addr)
		return;
	reg_write(data, reg_addr);
}
int venc_sbm_irq(struct vpu_dev *vpu)
{
	//struct venc_dev *enc = to_venc_dev(vpu);
	u32 val = 0;
	// sbm interrupt enable (1: enable, 0: disable/clear)
	val = vc_lite_mmu_read_reg(REG_SBM, 0x08);

	//osal_printk("venc_sbm_irq: sbm interrupt status 0x%08x\n", val);
	// [13]: push0
	val &= ~(0x1 << 13);
	if (val & 0x1) //for ve frame done
		val &= ~(0x1);

	if (val & 0x2) //for jpeg frame done
		val &= ~(0x2);

	vc_lite_mmu_write_reg(REG_SBM, 0x08, val);
	return OSAL_IRQ_HANDLED;
}
void vc_start_smb(int is_jpg)
{
	int reg = 0;
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
	if (is_jpg)
		reg |= (1 << 15); //set bit15
	else
		reg |= (1 << 7); // set bit7
	//osal_printk("vc_start_smb: is_jpg=%d reg %x\n", is_jpg, reg);
	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
}

void sbm_dump_reg(struct vpu_dev *vpu)
{
	u32 i;

	if (!(vpu_dev_debug & DEBUG_DUMP_SBM_REG))
		return;
	vpu_log("=== %s ===\n", __func__);
	for (i = 0; i < 0x100; i += 4) {
		vpu_log("reg[0x%0x] = 0x%08x\n", i, vc_lite_mmu_read_reg(REG_SBM, i));
	}
	vpu_log("=== %s ===\n", __func__);
}

u64 vpu_instance_get_share_buf(struct vpu_instance *instance)
{
	struct vpu_dev *vpu = instance->vpu;
	if (vpu && vpu->dev_ops->get_share_buf) {
		return vpu->dev_ops->get_share_buf(vpu);
	}
	return 0;
}

int vpu_save_overflow_stream(struct stream_overflow_s *rs, u32 len, u64 start_addr)
{
	u8 *output_stream  = os_phys_to_virt_and_flush(start_addr, len);
	int required_size = rs->size + len;
	int ret = 0;

	if (!output_stream) {
		return 1;
	}

	if (required_size > rs->capacity) {
		int  new_capacity = rs->capacity ? rs->capacity * 2 : required_size;
		struct stream_overflow_s new_rs;

		while (new_capacity < required_size) {
			new_capacity *= 2;
		}

		ret = osal_ion_alloc((unsigned long *)&new_rs.phy_addr, (void *)&new_rs.stream, (uint8_t *)"ovf_buf",
				new_capacity, 1);
		if (ret)
			return 1;

		if (rs->stream) {
			osal_memcpy(new_rs.stream, rs->stream, rs->size);
			osal_ion_free(rs->phy_addr);
		}

		rs->stream = new_rs.stream;
		rs->phy_addr = new_rs.phy_addr;
		rs->capacity = new_capacity;
	}
	osal_memcpy(rs->stream + rs->size, output_stream, len);
	rs->size += len;
	return 0;
}
