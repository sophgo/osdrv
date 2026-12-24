/*
 * Copyright Cvitek Technologies Inc.
 *
 * Created Time: July, 2020
 */
#include <linux/vmalloc.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/sched.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/semaphore.h>
#include <uapi/linux/sched/types.h>
#include <linux/moduleparam.h>
#include <asm/io.h>

#include "linux/comm_vdec.h"
#include "h265_interface.h"
#include "main_helper.h"
#include "vpuapi.h"
#include "vpuapifunc.h"
#include "vdi.h"
#include "debug.h"
#include "vincent.h"
#include "base_ctx.h"
#include "vb.h"
#include "linux/comm_video.h"
#include "vbq.h"
#include "bind.h"
#include "datastructure.h"
#if defined(MEDIA_V3)
#include "mmu.h"
#endif

#define IS_VALID_PA(pa) (((pa) != 0) && ((pa) != (PhysicalAddress)(-1)))
#define EXTRA_FRAME_BUFFER_NUM 1
#define MAX_DPB_NUM 31
#define USERDATA_SIZE 1024
#define MAX_WIDTH_AXI 4608
#define MAX_VDEC_HANDLE (VDEC_MAX_CHN_NUM * MAX_NUM_SOPHON_SOC)
#define MAX_TIMEOUT 6000
extern wait_queue_head_t *tVdecWaitQueue;

#define VDEC_MAX_WORKERS 4

#if defined(MEDIA_V3)      /* cv84x2/cv84x6: 4 decode cores, one thread can't saturate */
#define VDEC_NTHREAD_DEFAULT 2
#else                      /* bm1688/cv186x: 2 decode cores, keep single thread */
#define VDEC_NTHREAD_DEFAULT 1
#endif

int vdec_nthread = VDEC_NTHREAD_DEFAULT;
module_param(vdec_nthread, int, 0444);
MODULE_PARM_DESC(vdec_nthread, "VDEC per-core decode worker threads [1..4] (snapshotted at insmod; default 2 on cv84x2/cv84x6, 1 on bm1688; run-time sysfs change needs module reload)");


static int vdec_nthread_active = 1;

/* Decode core count (core 0 is encode); channel_index steps by this on one core, so shard by dividing first then mod. */
#define VDEC_NDEC_CORES (MAX_NUM_VPU_CORE - 1)

typedef struct _src_info {
    PhysicalAddress stream_addr;
    unsigned int stream_len;
}SRC_INFO;

typedef struct _timestamp_info {
    Uint64 pts;
    Uint64 dts;
}TIMESTAMP_INFO;

typedef struct _frame_info {
    unsigned char frame_idx;
    unsigned char interlaced_frame;
    unsigned char pic_type;
    unsigned int seqenceno;
    unsigned int decode_hwtime;
}FRAME_INFO;

typedef enum {
    DISPLAY_MODE_PREVIEW,
    DISPLAY_MODE_PLAYBACK,
}DISPLAY_MODE;

typedef struct decoder_handle{
    DecHandle handle;
    DecOpenParam *open_param;
    FrameBuffer *pst_frame_buffer;
    vb_blk *pst_frame_blk;
    DecInitialInfo *seq_info;
    DecGetFramebufInfo *fb_info;
    DecOutputInfo *output_info;
    int core_idx;
    int channel_index;
    u32 decode_seg_us;
    seq_status seq_status;
    int numOfDecFbc;
    int numOfDecwtl;
    TiledMapType map_type;
    Queue *display_frame;
    Queue *busy_src_buffer;
    Queue *free_src_buffer;
    int stop_wait_interrupt;
    struct semaphore sem_release;
    PhysicalAddress bitstream_buffer[COMMAND_QUEUE_DEPTH];
    unsigned int bitstream_size;
    unsigned char bitstream_idx;
    int frame_buffer_count;
    VB_INFO vb_info;
    FrameBufferFormat wtl_format;
    int cbcr_interleave;
    int nv21;
    Queue *timestamp_decode;
    Queue *timestamp_display;
    TIMESTAMP_INFO *timestamp_pool;
    int is_bind_mode;
    struct vb_jobs_t jobs;
    int cmd_queue_depth;
    int stride_align;
    int user_pic_enable;
    int user_pic_mode;
    int loop_flag;
    DispFrameCfg usr_pic;
    DISPLAY_MODE display_mode;
    char decode_one_frame;
    int frame_num;
    unsigned char bsBufFlag[4];
    int frameBufFlag;
    int emptyBufSize;
    int wait_decoded_finish;
    unsigned char async_getframe;
    struct completion semGetFrameCmd;
    int timeout_count;
    int soc_idx;
}DECODER_HANDLE;

typedef struct _handle_pool{
    DECODER_HANDLE *handle[MAX_VDEC_HANDLE];
    int inuse[MAX_VDEC_HANDLE];
    int handle_count;
    struct mutex handle_mutex;
}handle_pool;

/* One pool per decode core, allocated only for the cores of the chips that
 * are actually present (vdec_init_handle_pool is called per chip). A static
 * pool for every core of every possible card reserves about 120 MB that is
 * almost never used. */
static handle_pool *vdec_handle_pool[MAX_NUM_VPU_CORE] = {0};

/* Per-worker thread arg (core + worker id) and handle. stop_thread stays per-core:
 * all workers on a core share one stop flag. */
struct vdec_worker_arg { int core_idx; int worker_id; };
static struct vdec_worker_arg vdec_worker_args[MAX_NUM_VPU_CORE][VDEC_MAX_WORKERS];
static void *thread_handle[MAX_NUM_VPU_CORE][VDEC_MAX_WORKERS];
static int stop_thread[MAX_NUM_VPU_CORE] = {0};
static int thread_decode(void *param);

int vdec_init_handle_pool(int soc_idx)
{
    int i, w;
    int start_idx;
    int end_idx;
    char thread_name[32] = {0};

    if (soc_idx < 0 || soc_idx >= MAX_NUM_SOPHON_SOC)
        return -1;

    /* Snapshot and clamp the knob to [1, VDEC_MAX_WORKERS]; all thread striding
     * uses vdec_nthread_active afterwards (sysfs changes need a module reload). */
    if (vdec_nthread < 1)
        vdec_nthread_active = 1;
    else if (vdec_nthread > VDEC_MAX_WORKERS)
        vdec_nthread_active = VDEC_MAX_WORKERS;
    else
        vdec_nthread_active = vdec_nthread;

    VLOG(INFO, "vdec: per-core decode workers = %d\n", vdec_nthread_active);

    start_idx = soc_idx * MAX_NUM_VPU_CORE_CHIP + 1;
    end_idx = (soc_idx + 1) * MAX_NUM_VPU_CORE_CHIP;

    for (i=start_idx; i<end_idx; i++) {
        if (!vdec_handle_pool[i]) {
            vdec_handle_pool[i] = vzalloc(sizeof(handle_pool));
            if (!vdec_handle_pool[i]) {
                VLOG(ERR, "vdec: no memory for the handle pool of core %d\n", i);
                return -ENOMEM;
            }
        }
        mutex_init(&vdec_handle_pool[i]->handle_mutex);

        stop_thread[i] = 0;
        for (w=0; w<vdec_nthread_active; w++) {
            vdec_worker_args[i][w].core_idx  = i;
            vdec_worker_args[i][w].worker_id = w;
            if (vdec_nthread_active == 1)
                sprintf(thread_name, "vdec_core%d", i);        /* original name, bm1688 stays equivalent */
            else
                sprintf(thread_name, "vdec_core%d_w%d", i, w);
            thread_handle[i][w] = osal_thread_create(thread_decode, &vdec_worker_args[i][w], thread_name);
        }
    }

    return 0;
}

int vdec_deinit_handle_pool(void)
{
    int i, w;

    for (i=1; i<MAX_NUM_VPU_CORE; i++) {
        stop_thread[i] = 1;
        for (w=0; w<vdec_nthread_active; w++) {
            if (thread_handle[i][w])
                kthread_stop(thread_handle[i][w]);
        }
    }

    /* the threads were the only users of the pools: release them now */
    for (i=1; i<MAX_NUM_VPU_CORE; i++) {
        if (vdec_handle_pool[i]) {
            vfree(vdec_handle_pool[i]);
            vdec_handle_pool[i] = NULL;
        }
    }

    return 0;
}

static int vdec_insert_handle(DECODER_HANDLE *pst_handle)
{
    if (pst_handle == NULL)
        return -1;
    if (pst_handle->core_idx < 0 || pst_handle->core_idx >= MAX_NUM_VPU_CORE)
        return -1;
    if (pst_handle->channel_index < 0 || pst_handle->channel_index >= MAX_VDEC_HANDLE)
        return -1;
    if (!vdec_handle_pool[pst_handle->core_idx])
        return -1;

    mutex_lock(&vdec_handle_pool[pst_handle->core_idx]->handle_mutex);
    vdec_handle_pool[pst_handle->core_idx]->handle[pst_handle->channel_index] = pst_handle;
    vdec_handle_pool[pst_handle->core_idx]->handle_count++;
    mutex_unlock(&vdec_handle_pool[pst_handle->core_idx]->handle_mutex);
    return 0;
}

static int vdec_remove_handle(DECODER_HANDLE *pst_handle)
{
    if (pst_handle == NULL)
        return -1;
    if (pst_handle->core_idx < 0 || pst_handle->core_idx >= MAX_NUM_VPU_CORE)
        return -1;
    if (pst_handle->channel_index < 0 || pst_handle->channel_index >= MAX_VDEC_HANDLE)
        return -1;
    if (!vdec_handle_pool[pst_handle->core_idx])
        return -1;

    mutex_lock(&vdec_handle_pool[pst_handle->core_idx]->handle_mutex);
    if (vdec_handle_pool[pst_handle->core_idx]->handle[pst_handle->channel_index]) {
        vdec_handle_pool[pst_handle->core_idx]->handle[pst_handle->channel_index] = NULL;
        if (vdec_handle_pool[pst_handle->core_idx]->handle_count > 0)
            vdec_handle_pool[pst_handle->core_idx]->handle_count--;
    }
    mutex_unlock(&vdec_handle_pool[pst_handle->core_idx]->handle_mutex);
    return 0;
}

int vdec_get_handle_count(int core_idx)
{
    int count;

    if (core_idx < 0 || core_idx >= MAX_NUM_VPU_CORE || !vdec_handle_pool[core_idx])
        return 0;

    mutex_lock(&vdec_handle_pool[core_idx]->handle_mutex);
    count = vdec_handle_pool[core_idx]->handle_count;
    mutex_unlock(&vdec_handle_pool[core_idx]->handle_mutex);

    return count;
}

static DECODER_HANDLE *vdec_acquire_handle(int core_idx, int chn_idx)
{
    DECODER_HANDLE *h;

    if (core_idx < 0 || core_idx >= MAX_NUM_VPU_CORE)
        return NULL;
    if (chn_idx < 0 || chn_idx >= MAX_VDEC_HANDLE)
        return NULL;
    if (!vdec_handle_pool[core_idx])
        return NULL;

    mutex_lock(&vdec_handle_pool[core_idx]->handle_mutex);
    h = vdec_handle_pool[core_idx]->handle[chn_idx];
    if (h)
        vdec_handle_pool[core_idx]->inuse[chn_idx]++;
    mutex_unlock(&vdec_handle_pool[core_idx]->handle_mutex);

    return h;
}

static void vdec_put_handle(int core_idx, int chn_idx)
{
    if (core_idx < 0 || core_idx >= MAX_NUM_VPU_CORE || !vdec_handle_pool[core_idx])
        return;

    mutex_lock(&vdec_handle_pool[core_idx]->handle_mutex);
    if (vdec_handle_pool[core_idx]->inuse[chn_idx] > 0)
        vdec_handle_pool[core_idx]->inuse[chn_idx]--;
    mutex_unlock(&vdec_handle_pool[core_idx]->handle_mutex);
}

static void vdec_wait_handle_idle(int core_idx, int chn_idx)
{
    unsigned long deadline = jiffies + msecs_to_jiffies(5000);
    int warned = 0;
    int busy;

    if (core_idx < 0 || core_idx >= MAX_NUM_VPU_CORE || !vdec_handle_pool[core_idx])
        return;

    /* Must not free the handle while a worker still holds it (inuse>0), or we
     * reintroduce the use-after-free. Never return early: warn once for
     * diagnosis if a worker looks stuck, but keep waiting until it is idle. */
    do {
        mutex_lock(&vdec_handle_pool[core_idx]->handle_mutex);
        busy = vdec_handle_pool[core_idx]->inuse[chn_idx];
        mutex_unlock(&vdec_handle_pool[core_idx]->handle_mutex);
        if (!busy)
            break;
        if (!warned && time_after(jiffies, deadline)) {
            warned = 1;
            VLOG(ERR, "core %d chn %d still busy after 5s, worker may be stuck\n",
                 core_idx, chn_idx);
        }
        usleep_range(50, 100);
    } while (busy);
}

static int add_user_cnt(vb_blk blk)
{
    struct vb_s *vb;

    if (blk == VB_INVALID_HANDLE)
        return -1;

    if (blk == 0)
        return -1;

    vb = (struct vb_s *)blk;
    atomic_fetch_add(1, &vb->usr_cnt);

    return 0;
}

static int is_available(vb_blk blk)
{
    struct vb_s *vb;

    if (blk == VB_INVALID_HANDLE)
        return 0;

    if (blk == 0)
        return 0;

    vb = (struct vb_s *)blk;
    if (atomic_read(&vb->usr_cnt) == 1)
        return 1;

    return 0;
}

int frame_bufer_add_user(void *pHandle, int frame_idx)
{
    vb_blk blk;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    if ((frame_idx < 0) || (frame_idx >= MAX_GDI_IDX))
            return 0;

    if (pst_handle->open_param->wtlEnable) {
        blk = pst_handle->pst_frame_blk[frame_idx + pst_handle->numOfDecFbc];
    } else {
        blk = pst_handle->pst_frame_blk[frame_idx];
    }

    return add_user_cnt(blk);
}

static void set_default_dec_param(DecOpenParam* pop)
{
    osal_memset(pop, 0, sizeof(DecOpenParam));

    pop->bitstreamMode   = BS_MODE_PIC_END;
    pop->streamEndian    = VPU_STREAM_ENDIAN;
    pop->frameEndian     = VPU_FRAME_ENDIAN;
    pop->cbcrInterleave  = FALSE;
    pop->nv21            = FALSE;
    pop->bitstreamFormat = STD_HEVC;
    pop->wtlEnable       = TRUE;
    pop->wtlMode         = FF_FRAME;
    pop->bitstreamBufferSize = 1024 * 1024;
}

static int alloc_framebuffer(void *pHandle)
{
    int ret;
    int frameBufferSize;
    int stride;
    int i;
    DRAMConfig DramCfg = {0};
    FrameBufferAllocInfo alloc_info = {0};
    PhysicalAddress addr;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    FrameBufferFormat format;
    vb_blk blk;
    vpu_buffer_t vb;

    if(pst_handle->frameBufFlag == 0) {
        /* Reserve only the SPS-required DPB frames plus any user-requested extra
         * frames. The cmd_queue_depth framebuffers are not needed for correctness,
         * so dropping them saves per-frame device memory (FBC + MV + FBC tables,
         * and the linear/wtl buffer when enabled). */
        pst_handle->numOfDecFbc = pst_handle->seq_info->minFrameBufferCount;
        pst_handle->numOfDecFbc += pst_handle->frame_buffer_count;
        if (pst_handle->numOfDecFbc > MAX_DPB_NUM) {
            pst_handle->numOfDecFbc = MAX_DPB_NUM;
            VLOG(ERR, "The number of decoding buffers exceeds the IP limit(%d,%d)\n", pst_handle->numOfDecFbc, MAX_DPB_NUM);
        }

        if (pst_handle->open_param->wtlEnable)
            pst_handle->numOfDecwtl = pst_handle->numOfDecFbc;
        else
            pst_handle->numOfDecwtl = 0;
    }
    VLOG(INFO, "numOfDecFbc:%d numOfDecwtl:%d minFrameBufferCount:%d frame_buffer_count:%d cmd_queue_depth:%d\n",
        pst_handle->numOfDecFbc, pst_handle->numOfDecwtl,
        pst_handle->seq_info->minFrameBufferCount, pst_handle->frame_buffer_count, pst_handle->cmd_queue_depth);

    format = (pst_handle->seq_info->lumaBitdepth > 8 ||
              pst_handle->seq_info->chromaBitdepth > 8) ?
              FORMAT_420_P10_16BIT_LSB : FORMAT_420;
    stride = VPU_GetFrameBufStride(pst_handle->handle, pst_handle->seq_info->picWidth,
             pst_handle->seq_info->picHeight, format, 0, pst_handle->map_type);

    if (pst_handle->stride_align)
        stride = ALIGN(stride, pst_handle->stride_align);

    frameBufferSize = VPU_GetFrameBufSize(pst_handle->handle, pst_handle->core_idx, stride,
             pst_handle->seq_info->picHeight, pst_handle->map_type, format, 0, &DramCfg);

    for(i=0; i<pst_handle->numOfDecFbc; i++) {
        if(pst_handle->frameBufFlag == 0) {
            if (pst_handle->vb_info.vb_mode == VB_SOURCE_USER) {
                blk = platform_vb_get_block_with_id(pst_handle->soc_idx, pst_handle->vb_info.frame_buffer_vb_pool, frameBufferSize, ID_VDEC);
                if (blk == VB_INVALID_HANDLE)
                    blk = platform_vb_get_block_with_id(pst_handle->soc_idx, VB_STATIC_POOLID, frameBufferSize, ID_VDEC);
            } else {
                blk = platform_vb_get_block_with_id(pst_handle->soc_idx, VB_STATIC_POOLID, frameBufferSize, ID_VDEC);
            }
        }
        else {
            blk = platform_vb_create_block(pst_handle->soc_idx, pst_handle->pst_frame_buffer[i].bufY, NULL, VB_EXTERNAL_POOLID, 1);
        }

        if (blk == VB_INVALID_HANDLE)
            return RETCODE_FAILURE;

        addr = vb_handle2phys_addr(blk);
        if (addr == 0)
            return RETCODE_FAILURE;

        add_user_cnt(blk);
        vb.phys_addr = addr;
        vb.size = frameBufferSize;
#ifdef MEDIA_V3
        mmu_alloc_virt_addr(pst_handle->core_idx, &vb);
        pst_handle->pst_frame_buffer[i].phys_addr_36bit = vb.phys_addr_36bit;
        pst_handle->pst_frame_buffer[i].mmu_entry_index = vb.mmu_entry_index;
        pst_handle->pst_frame_buffer[i].mmu_entry_num = vb.mmu_entry_num;
#endif
        pst_handle->pst_frame_buffer[i].bufY  = vb.phys_addr;
        pst_handle->pst_frame_buffer[i].bufCb = (PhysicalAddress)-1;
        pst_handle->pst_frame_buffer[i].bufCr = (PhysicalAddress)-1;
        pst_handle->pst_frame_buffer[i].updateFbInfo = TRUE;
        pst_handle->pst_frame_buffer[i].size  = frameBufferSize;
        pst_handle->pst_frame_buffer[i].width = pst_handle->seq_info->picWidth;
        pst_handle->pst_frame_buffer[i].height = pst_handle->seq_info->picHeight;
        pst_handle->pst_frame_buffer[i].stride = stride;
        pst_handle->pst_frame_blk[i] = blk;
        VLOG(INFO, "allocate fbc frame buffer. physaddr= 0x%lx ~ 0x%lx\n", vb.phys_addr, vb.phys_addr+frameBufferSize);
    }

    alloc_info.nv21    = 0;
    alloc_info.format  = format;
    alloc_info.type    = FB_TYPE_CODEC;
    alloc_info.num     = pst_handle->numOfDecFbc;
    alloc_info.mapType = pst_handle->map_type;
    alloc_info.stride  = stride;
    alloc_info.height  = pst_handle->seq_info->picHeight;
    ret = VPU_DecAllocateFrameBuffer(pst_handle->handle, alloc_info, pst_handle->pst_frame_buffer);
    if (ret != RETCODE_SUCCESS) {
        VLOG(ERR, "VPU_DecAllocateFrameBuffer failed! ret = %08x\n", ret);
        return ret;
    }

    if (pst_handle->open_param->wtlEnable) {
        stride = VPU_GetFrameBufStride(pst_handle->handle, pst_handle->seq_info->picWidth,
            pst_handle->seq_info->picHeight, FORMAT_420, 0, LINEAR_FRAME_MAP);

        if (pst_handle->stride_align)
            stride = ALIGN(stride, pst_handle->stride_align);

        frameBufferSize = VPU_GetFrameBufSize(pst_handle->handle, pst_handle->core_idx, stride,
            pst_handle->seq_info->picHeight, LINEAR_FRAME_MAP, FORMAT_420, 0, &DramCfg);

        for(i=pst_handle->numOfDecFbc; i<pst_handle->numOfDecFbc+pst_handle->numOfDecwtl; i++) {
            if(pst_handle->frameBufFlag == 0) {
                if (pst_handle->vb_info.vb_mode == VB_SOURCE_USER) {
                    blk = platform_vb_get_block_with_id(pst_handle->soc_idx, pst_handle->vb_info.frame_buffer_vb_pool, frameBufferSize, ID_VDEC);
                    if (blk == VB_INVALID_HANDLE) {
                        blk = platform_vb_get_block_with_id(pst_handle->soc_idx, VB_STATIC_POOLID, frameBufferSize, ID_VDEC);
                    }
                } else {
                    blk = platform_vb_get_block_with_id(pst_handle->soc_idx, VB_STATIC_POOLID, frameBufferSize, ID_VDEC);
                }
            }
            else {
                blk = platform_vb_create_block(pst_handle->soc_idx, pst_handle->pst_frame_buffer[i].bufY, NULL, VB_EXTERNAL_POOLID, 1);
            }

            if (blk == VB_INVALID_HANDLE)
                return RETCODE_FAILURE;

            addr = vb_handle2phys_addr(blk);
            if (addr == 0)
                return RETCODE_FAILURE;

            add_user_cnt(blk);
            vb.phys_addr = addr;
            vb.size = frameBufferSize;
#ifdef MEDIA_V3
            mmu_alloc_virt_addr(pst_handle->core_idx, &vb);
            pst_handle->pst_frame_buffer[i].phys_addr_36bit = vb.phys_addr_36bit;
            pst_handle->pst_frame_buffer[i].mmu_entry_index = vb.mmu_entry_index;
            pst_handle->pst_frame_buffer[i].mmu_entry_num   = vb.mmu_entry_num;
#endif
            pst_handle->pst_frame_buffer[i].bufY  = vb.phys_addr;
            pst_handle->pst_frame_buffer[i].bufCb = (PhysicalAddress)-1;
            pst_handle->pst_frame_buffer[i].bufCr = (PhysicalAddress)-1;
            pst_handle->pst_frame_buffer[i].updateFbInfo = TRUE;
            pst_handle->pst_frame_buffer[i].size  = frameBufferSize;
            pst_handle->pst_frame_buffer[i].width = pst_handle->seq_info->picWidth;
            pst_handle->pst_frame_buffer[i].height = pst_handle->seq_info->picHeight;
            pst_handle->pst_frame_buffer[i].stride = stride;
            pst_handle->pst_frame_blk[i] = blk;
            VLOG(INFO, "allocate linear frame buffer. physaddr= 0x%lx ~ 0x%lx\n", vb.phys_addr, vb.phys_addr+frameBufferSize);
        }

        alloc_info.cbcrInterleave = pst_handle->cbcr_interleave;
        alloc_info.nv21    = pst_handle->nv21;
        alloc_info.format  = FORMAT_420;
        alloc_info.type    = FB_TYPE_CODEC;
        alloc_info.num     = pst_handle->numOfDecwtl;
        alloc_info.mapType = LINEAR_FRAME_MAP;
        alloc_info.stride  = stride;
        alloc_info.height  = pst_handle->seq_info->picHeight;
        ret = VPU_DecAllocateFrameBuffer(pst_handle->handle, alloc_info,
            &(pst_handle->pst_frame_buffer[pst_handle->numOfDecFbc]));
        if (ret != RETCODE_SUCCESS) {
            VLOG(ERR, "VPU_DecAllocateFrameBuffer failed! ret = %08x\n", ret);
            return ret;
        }
    }

    ret = VPU_DecRegisterFrameBufferEx(pst_handle->handle, pst_handle->pst_frame_buffer, pst_handle->numOfDecFbc,
        pst_handle->numOfDecwtl, stride, pst_handle->seq_info->picHeight, pst_handle->map_type);
    if (ret != RETCODE_SUCCESS) {
        VLOG(ERR, "VPU_DecRegisterFrameBufferEx failed! ret = %08x\n", ret);
        return ret;
    }

    return 0;
}
static int free_framebuffer(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    int i;
    vb_blk blk;
    struct vb_s *vb;
    int user_cnt;
    long mod_id;

    VPU_DecGiveCommand(pst_handle->handle, DEC_FREE_FRAME_BUFFER, NULL);
    VPU_DecGiveCommand(pst_handle->handle, DEC_RESET_FRAMEBUF_INFO, NULL);

    for (i=0; i<MAX_REG_FRAME; i++) {
        if (pst_handle->pst_frame_buffer[i].bufY == 0)
            continue;

        blk = pst_handle->pst_frame_blk[i];
        vb = (struct vb_s *)blk;
#ifdef MEDIA_V3
        {
            vpu_buffer_t vdb;

            vdb.phys_addr = pst_handle->pst_frame_buffer[i].bufY;
        vdb.size = pst_handle->pst_frame_buffer[i].size;
        vdb.mmu_entry_index = pst_handle->pst_frame_buffer[i].mmu_entry_index;
        vdb.mmu_entry_num = pst_handle->pst_frame_buffer[i].mmu_entry_num;
        mmu_free_virt_addr(pst_handle->core_idx, &vdb);
        }
#endif
        memset(&pst_handle->pst_frame_buffer[i], 0, sizeof(FrameBuffer));
        pst_handle->pst_frame_blk[i] = 0;
        do {
            mod_id = atomic64_read(&vb->mod_ids);
            if ((mod_id & ~BIT(ID_VDEC)) != 0) {
                atomic_sub(1, &vb->usr_cnt);
                break;
            }

            user_cnt = atomic_read(&vb->usr_cnt);
            if (user_cnt > 1)
                atomic_sub(user_cnt-1, &vb->usr_cnt);
        } while(user_cnt != 1);

        vb_release_block(blk);
    }

    return 0;
}

static int release_framebuffer(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    int i = 0;
    int ret;
    int frame_idx;

    if (pst_handle->open_param->wtlEnable)
        i = pst_handle->numOfDecFbc;

    for (; i<MAX_REG_FRAME; i++) {
        if (pst_handle->pst_frame_blk[i] == 0)
            break;

        if (is_available(pst_handle->pst_frame_blk[i])) {
            if (pst_handle->open_param->wtlEnable)
                frame_idx = i - pst_handle->numOfDecFbc;
            else
                frame_idx = i;

            ret = VPU_DecClrDispFlag(pst_handle->handle, frame_idx);
            if (ret == RETCODE_SUCCESS)
                add_user_cnt(pst_handle->pst_frame_blk[i]);
        }
    }

    return 0;
}

static int fill_vbbuffer(void *pHandle)
{
    vb_blk blk;
    struct vb_s *vb;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    FRAME_INFO *frame_info;
    int index_frame;
    struct video_buffer *vb_buf;
    mmf_chn_s src_chn = {0};
    int ret;

    src_chn.mod_id = ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = pst_handle->channel_index;

    frame_info = (FRAME_INFO *)Queue_Peek(pst_handle->display_frame);
    if (frame_info == NULL) {
        return -1;
    }

    index_frame = frame_info->frame_idx;
    if (pst_handle->open_param->wtlEnable)
        index_frame += pst_handle->numOfDecFbc;

    blk = pst_handle->pst_frame_blk[index_frame];
    vb = (struct vb_s *)blk;
    vb_buf = &vb->buf;

    memset(vb_buf, 0, sizeof(struct video_buffer));
    vb_buf->size.width = pst_handle->seq_info->picCropRect.right;
    vb_buf->size.height = pst_handle->seq_info->picCropRect.bottom;
    vb_buf->stride[0] = pst_handle->pst_frame_buffer[index_frame].stride;
    if (pst_handle->pst_frame_buffer[index_frame].cbcrInterleave) {
        if (pst_handle->pst_frame_buffer[index_frame].nv21)
            vb_buf->pixel_format = PIXEL_FORMAT_NV21;
        else
            vb_buf->pixel_format = PIXEL_FORMAT_NV12;
        vb_buf->stride[1] = vb_buf->stride[0];
        vb_buf->stride[2] = 0;
    } else {
        vb_buf->pixel_format = PIXEL_FORMAT_YUV_PLANAR_420;
        vb_buf->stride[1] = vb_buf->stride[0] >> 1;
        vb_buf->stride[2] = vb_buf->stride[0] >> 1;
    }

    if (pst_handle->open_param->wtlEnable) {//yuv
        vb_buf->phy_addr[0] = pst_handle->pst_frame_buffer[index_frame].bufY;
        vb_buf->phy_addr[1] = pst_handle->pst_frame_buffer[index_frame].bufCb;
        vb_buf->phy_addr[2] = pst_handle->pst_frame_buffer[index_frame].bufCr;

        vb_buf->length[0] = vb_buf->stride[0] * vb_buf->size.height;
        vb_buf->length[1] = vb_buf->stride[1] * vb_buf->size.height >> 1;
        vb_buf->length[2] = vb_buf->stride[2] * vb_buf->size.height >> 1;
        vb_buf->compress_mode = COMPRESS_MODE_NONE;
    } else {//fbc
        VPU_DecGiveCommand(pst_handle->handle, DEC_GET_FRAMEBUF_INFO, pst_handle->fb_info);
        vb_buf->phy_addr[0] = pst_handle->fb_info->vbFbcYTbl[index_frame].phys_addr;
        vb_buf->phy_addr[1] = pst_handle->fb_info->vbFbcCTbl[index_frame].phys_addr;
        vb_buf->phy_addr[2] = pst_handle->pst_frame_buffer[index_frame].bufY;
        vb_buf->compress_expand_addr = pst_handle->pst_frame_buffer[index_frame].bufCb;
        vb_buf->compress_mode = COMPRESS_MODE_FRAME;

    }
    if(vb_buf->pixel_format == PIXEL_FORMAT_NV21 || vb_buf->pixel_format == PIXEL_FORMAT_NV12){
        vb_buf->phy_addr[2] = 0;
        vb_buf->length[2] = 0;
    }

    vb_buf->sequence = frame_info->seqenceno;
    vb_buf->frm_num = frame_info->seqenceno;
    vb_buf->frame_crop.start_y = pst_handle->seq_info->picCropRect.top;
    vb_buf->frame_crop.end_y = pst_handle->seq_info->picCropRect.bottom;
    vb_buf->frame_crop.start_x = pst_handle->seq_info->picCropRect.left;
    vb_buf->frame_crop.end_x = pst_handle->seq_info->picCropRect.right;

    ret = vb_done_handler(src_chn, CHN_TYPE_OUT, &pst_handle->jobs, blk);
    if (ret == 0) {
        Queue_Dequeue(pst_handle->display_frame);
    } else if (pst_handle->display_mode == DISPLAY_MODE_PREVIEW) {
        vb_release_block(blk);
        Queue_Dequeue(pst_handle->display_frame);
    }

    return RETCODE_SUCCESS;
}

static int sequence_change(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    CodecInst *pCodecInst = pst_handle->handle;
    DecInfo *pDecInfo = &pCodecInst->CodecInfo->decInfo;
    int ret;

    if (Queue_Get_Cnt(pst_handle->display_frame)) {
        return RETCODE_FAILURE;
    }

    free_framebuffer(pst_handle);
    VPU_DecGiveCommand(pst_handle->handle, DEC_GET_SEQ_INFO, pst_handle->seq_info);

    pst_handle->frameBufFlag = 0;
    pDecInfo->frameBufFlag = 0;
    ret = alloc_framebuffer(pst_handle);
    if (ret ==  RETCODE_SUCCESS)
        pst_handle->seq_status = SEQ_DECODE_START;
    else
        pst_handle->seq_status = SEQ_DECODE_FINISH;

    return ret;
}
static int update_bind_mode(DECODER_HANDLE *pst_handle)
{
    int ret;
    mmf_chn_s src_chn = {0};
    mmf_bind_dest_s bind_dst = {0};

    src_chn.mod_id = ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = pst_handle->channel_index;
    ret = bind_get_dst(&src_chn, &bind_dst);
    if (ret == 0)
        pst_handle->is_bind_mode = 1;

    return RETCODE_SUCCESS;
}

static int fill_command_queue(DECODER_HANDLE *pst_handle)
{
    int ret;
    SRC_INFO *src_info;
    DecParam dec_param = {0};

    if (vdi_get_suspend_state()) {
        return RETCODE_QUEUEING_FAILURE;
    }

    if ((!pst_handle->decode_one_frame) &&
        (pst_handle->seq_status != SEQ_CHANGE) &&
        (pst_handle->seq_status != SEQ_DECODE_FINISH) &&
        (!pst_handle->stop_wait_interrupt)) {
        if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
            src_info = (SRC_INFO *)Queue_Peek(pst_handle->busy_src_buffer);
            if (src_info) {
                ret = VPU_DecSetRdPtr(pst_handle->handle, src_info->stream_addr, TRUE);
                if (ret != RETCODE_SUCCESS) {
                    VLOG(ERR, "VPU_DecSetRdPtr failed! ret=%d\n", ret);
                    return ret;
                }

                ret = VPU_DecUpdateBitstreamBuffer(pst_handle->handle, src_info->stream_len);
                if (ret != RETCODE_SUCCESS) {
                    VLOG(ERR, "VPU_DecUpdateBitstreamBuffer failed! ret=%d\n", ret);
                    return ret;
                }
                pst_handle->decode_one_frame = 1;
            }
        } else if (pst_handle->open_param->bitstreamMode == BS_MODE_INTERRUPT) {
            if (pst_handle->seq_status != SEQ_DECODE_FINISH)
                pst_handle->decode_one_frame = 1;

            if (pst_handle->seq_status == SEQ_INIT_NON) {
                Uint32 room;
                VPU_DecGetBitstreamBuffer(pst_handle->handle, NULL, NULL, &room);
                if (room == (pst_handle->bitstream_size - 1))//stream buffer is empty
                    pst_handle->decode_one_frame = 0;
            }
        }
    }

    if (pst_handle->decode_one_frame) {
        if (pst_handle->seq_status == SEQ_INIT_NON) {
            ret = VPU_DecIssueSeqInit(pst_handle->handle);
            if (RETCODE_SUCCESS != ret) {
                VLOG(ERR, "VPU_DecIssueSeqInit failed! ret=%08x\n", ret);
                return ret;
            }
            pst_handle->seq_status = SEQ_INIT_START;
        }

        if (pst_handle->seq_status == SEQ_DECODE_START) {
            ret = VPU_DecStartOneFrame(pst_handle->handle, &dec_param);
            if (ret != RETCODE_SUCCESS) {
                if (ret != RETCODE_QUEUEING_FAILURE)
                    VLOG(ERR, "VPU_DecStartOneFrame failed! ret=%08x\n", ret);
                pst_handle->decode_one_frame = 0;
                return ret;
            }

            Queue_Dequeue(pst_handle->busy_src_buffer);
            pst_handle->decode_one_frame = 0;
        }
    }

    return RETCODE_SUCCESS;
}

static int get_outputinfo(DECODER_HANDLE *pst_handle, int timeout)
{
    int ret;
    SecAxiUse  sec_axi_info = {0};
    unsigned int height_from_user, width_from_user;

    ret = VPU_WaitInterruptEx(pst_handle->handle, timeout);
    if (ret < 0) {
        pst_handle->timeout_count++;
        if (pst_handle->timeout_count > MAX_TIMEOUT) {
            QueueStatusInfo queue_status = {0};
            VPU_DecGiveCommand(pst_handle->handle, DEC_GET_QUEUE_STATUS, &queue_status);
            VLOG(INFO, "VPU_WaitInterruptEx timeout! status:%d, inst_cnt:%d, report_cnt:%d, free_src_buffer:%d, busy_src_buffer:%d,disp_queue:%d\n",
                 pst_handle->seq_status, queue_status.instanceQueueCount, queue_status.reportQueueCount,
                 Queue_Get_Cnt(pst_handle->free_src_buffer),
                 Queue_Get_Cnt(pst_handle->busy_src_buffer),
                 Queue_Get_Cnt(pst_handle->display_frame));
        }

        return RETCODE_FAILURE;
    }

    if (ret > 0) {
        VPU_ClearInterruptEx(pst_handle->handle, ret);
    }

    pst_handle->timeout_count = 0;
    if (ret & (1<<INT_WAVE5_INIT_SEQ)){
        height_from_user = pst_handle->seq_info->picHeight;
        width_from_user = pst_handle->seq_info->picWidth;

        ret = VPU_DecCompleteSeqInit(pst_handle->handle, pst_handle->seq_info);
        if (ret == RETCODE_REPORT_NOT_READY)
            return RETCODE_SUCCESS;

        if (ret != RETCODE_SUCCESS) {
            VLOG(ERR, "VPU_DecCompleteSeqInit failed! ret = %08x\n", ret);

            pst_handle->decode_one_frame = 0;
            pst_handle->seq_status = SEQ_INIT_NON;

            Queue_Enqueue(pst_handle->free_src_buffer, &pst_handle->bitstream_buffer[pst_handle->bitstream_idx]);
            pst_handle->bitstream_idx++;
            pst_handle->bitstream_idx %= pst_handle->cmd_queue_depth;

            return ret;
        }

        if (pst_handle->open_param->wtlEnable == TRUE)
            VPU_DecGiveCommand(pst_handle->handle, DEC_SET_WTL_FRAME_FORMAT, (void *)&pst_handle->wtl_format);

        if (pst_handle->seq_info->picWidth <= MAX_WIDTH_AXI) {
            sec_axi_info.u.wave.useIpEnable    = TRUE;
            sec_axi_info.u.wave.useLfRowEnable = TRUE;
            sec_axi_info.u.wave.useBitEnable   = TRUE;
        }
        VPU_DecGiveCommand(pst_handle->handle, SET_SEC_AXI, &sec_axi_info);
        vdi_update_resolution(pst_handle->core_idx, pst_handle->handle->instIndex, pst_handle->seq_info->picWidth, pst_handle->seq_info->picHeight);
        if(pst_handle->frameBufFlag == 1)
        {
            if(height_from_user != 0 && width_from_user != 0 && (height_from_user != pst_handle->seq_info->picHeight || width_from_user != pst_handle->seq_info->picWidth)){
                VLOG(ERR, "The size information does not match. input width:%d pic width:%d input height:%d pic height:%d",
                    width_from_user, pst_handle->seq_info->picWidth, height_from_user, pst_handle->seq_info->picHeight);
                pst_handle->seq_status = SEQ_DECODE_WRONG_RESOLUTION;
                return RETCODE_FAILURE;
            }

            if(pst_handle->numOfDecFbc < pst_handle->seq_info->minFrameBufferCount ||
                pst_handle->numOfDecwtl < (pst_handle->open_param->wtlEnable ? pst_handle->seq_info->frameBufDelay : 0)) {
                VLOG(ERR, "framebuffers cnt is less than the VPU minimum require. minFrameBufferCount:%d  frameBufDelayCount:%d\n",
                pst_handle->seq_info->minFrameBufferCount, pst_handle->seq_info->frameBufDelay);
                pst_handle->seq_status = SEQ_DECODE_FRAMEBUFFER_NOTENOUGH;
                return RETCODE_FAILURE;
            }
        }

        ret = alloc_framebuffer(pst_handle);
        if (ret != RETCODE_SUCCESS) {
            pst_handle->seq_status = SEQ_DECODE_FINISH;
            VLOG(ERR, "alloc_framebuffer failed! ret = %08x\n",ret);
            return RETCODE_FAILURE;
        }

        if(pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END && pst_handle->timestamp_pool == NULL) {
            pst_handle->timestamp_pool = (TIMESTAMP_INFO *)osal_calloc(1, sizeof(TIMESTAMP_INFO) * (pst_handle->numOfDecFbc + pst_handle->numOfDecwtl + 1));
            if (pst_handle->timestamp_pool == NULL) {
                VLOG(ERR, "timestamp pool alloc failed!\n");
                return RETCODE_FAILURE;
            }
        }

        pst_handle->seq_status = SEQ_DECODE_START;
    } else if (ret & (1<<INT_WAVE5_DEC_PIC)) {
        ret = VPU_DecGetOutputInfo(pst_handle->handle, pst_handle->output_info);
        if (ret != RETCODE_SUCCESS) {
            vdi_update_channel_frames(pst_handle->core_idx, pst_handle->handle->instIndex, ENCODE_FAIL, 1);
            return ret;
        }


        if (pst_handle->output_info->sequenceChanged)
            pst_handle->seq_status = SEQ_CHANGE;

        if (pst_handle->output_info->indexFrameDisplay == DISPLAY_IDX_FLAG_SEQ_END)
            pst_handle->seq_status = SEQ_DECODE_FINISH;

        if(pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
            /* Only a real decoded frame consumes a pts. A SKIP interrupt
             * (indexFrameDecoded < 0) carries no frame, so dequeuing on it
             * would misalign pts against the following frames. */
            if (pst_handle->output_info->indexFrameDecoded >= 0) {
                TIMESTAMP_INFO *timestamp_decode =
                    (TIMESTAMP_INFO *)Queue_Dequeue(pst_handle->timestamp_decode);
                if (timestamp_decode != NULL) {
                    pst_handle->timestamp_pool[pst_handle->output_info->indexFrameDecoded].pts = timestamp_decode->pts;
                    pst_handle->timestamp_pool[pst_handle->output_info->indexFrameDecoded].dts = timestamp_decode->dts;
                }
            }
        }

        if (pst_handle->output_info->indexFrameDisplay >= 0) {
            FRAME_INFO frame_info;
            TIMESTAMP_INFO timestamp_display = {0};
            frame_info.frame_idx = pst_handle->output_info->indexFrameDisplay;
            frame_info.seqenceno = ++pst_handle->frame_num;//pst_handle->output_info->sequenceNo;
            frame_info.pic_type = pst_handle->output_info->picType;
            frame_info.interlaced_frame = pst_handle->output_info->interlacedFrame;
            if (pst_handle->output_info->indexFrameDecoded >= 0)
                pst_handle->decode_seg_us =
                    (pst_handle->output_info->seekCycle +
                     pst_handle->output_info->parseCycle +
                     pst_handle->output_info->DecodedCycle)
                    / (VDEC_STAT_CYCLES_CLK/1000000);
            frame_info.decode_hwtime = pst_handle->decode_seg_us;
            Queue_Enqueue(pst_handle->display_frame, &frame_info);

            if(pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
                timestamp_display.pts = pst_handle->timestamp_pool[pst_handle->output_info->indexFrameDisplay].pts;
                if(pst_handle->output_info->indexFrameDecoded >= 0)
                    timestamp_display.dts = pst_handle->timestamp_pool[pst_handle->output_info->indexFrameDecoded].dts;
                Queue_Enqueue(pst_handle->timestamp_display, &timestamp_display);
            }

            wake_up(&tVdecWaitQueue[pst_handle->channel_index]);
            complete(&pst_handle->semGetFrameCmd);
        }

        if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
            if ((pst_handle->output_info->indexFrameDecoded >= 0) ||
                (pst_handle->output_info->indexFrameDecoded == DECODED_IDX_FLAG_SKIP)) {
                Queue_Enqueue(pst_handle->free_src_buffer, &pst_handle->bitstream_buffer[pst_handle->bitstream_idx]);
                pst_handle->bitstream_idx++;
                pst_handle->bitstream_idx %= pst_handle->cmd_queue_depth;
            }
        }
    }

    return 0;
}

static int process_data(DECODER_HANDLE *pst_handle, int timeout)
{
    QueueStatusInfo queue_status = {0};
    int i;
    int ret;
    int fill_queue_cnt = 0;

    VPU_DecGiveCommand(pst_handle->handle, DEC_GET_QUEUE_STATUS, &queue_status);
    if (pst_handle->stop_wait_interrupt) {
        FRAME_INFO *frame_info;
        if ((!queue_status.instanceQueueCount && queue_status.reportQueueEmpty) || (pst_handle->seq_status == SEQ_CHANGE)) {
            if (pst_handle->seq_status >= SEQ_CHANGE) {
                free_framebuffer(pst_handle);
            }
            vdec_remove_handle(pst_handle);
            up(&pst_handle->sem_release);
            return RETCODE_SUCCESS;
        }

        frame_info = (FRAME_INFO *)Queue_Dequeue(pst_handle->display_frame);
        if (frame_info != NULL) {
            VPU_DecClrDispFlag(pst_handle->handle, frame_info->frame_idx);
        }

        pst_handle->decode_one_frame = 0;
        VPU_DecFrameBufferFlush(pst_handle->handle, NULL, NULL);
    } else if (pst_handle->user_pic_enable) {
        if (pst_handle->user_pic_mode) {
            wake_up(&tVdecWaitQueue[pst_handle->channel_index]);
        } else if (pst_handle->seq_status == SEQ_DECODE_FINISH) {
            wake_up(&tVdecWaitQueue[pst_handle->channel_index]);
        }
    }

    update_bind_mode(pst_handle);
    if (pst_handle->seq_status > SEQ_INIT_START)
        release_framebuffer(pst_handle);

    if (pst_handle->seq_status == SEQ_CHANGE) {
        ret = sequence_change(pst_handle);
        if (ret != RETCODE_SUCCESS)
            return ret;

        if(pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
            osal_free(pst_handle->timestamp_pool);
            pst_handle->timestamp_pool = osal_calloc(1, sizeof(TIMESTAMP_INFO) * (pst_handle->numOfDecFbc + pst_handle->numOfDecwtl));
            if (pst_handle->timestamp_pool == NULL) {
                VLOG(ERR, "timestamp pool alloc failed!\n");
                return RETCODE_FAILURE;
            }
        }
    }

    VPU_DecGiveCommand(pst_handle->handle, DEC_GET_QUEUE_STATUS, &queue_status);
    if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END)
        fill_queue_cnt = pst_handle->cmd_queue_depth - queue_status.instanceQueueCount;
    else
        fill_queue_cnt = queue_status.instanceQueueFull ? 0 : (pst_handle->cmd_queue_depth - queue_status.instanceQueueCount);

    for (i=0; i<fill_queue_cnt; i++)
        fill_command_queue(pst_handle);

    get_outputinfo(pst_handle, timeout);

    return RETCODE_SUCCESS;
}

static int thread_decode(void *param)
{
    int i;
    struct vdec_worker_arg *warg = (struct vdec_worker_arg *)param;
    int core_idx  = warg->core_idx;
    int worker_id = warg->worker_id;
    int stride    = vdec_nthread_active;
    DECODER_HANDLE *pst_handle;

    while(!stop_thread[core_idx]) {
        if (vdec_get_handle_count(core_idx) == 0) {
            msleep_interruptible(1);
            continue;
        }

        /* Static sharding: worker w owns slots whose in-core ordinal
         * (i/VDEC_NDEC_CORES) % stride == w (single-writer).
         * stride==1 is the original full scan. */
        for (i=0; i<MAX_VDEC_HANDLE; i++) {
            if (((i / VDEC_NDEC_CORES) % stride) != worker_id)
                continue;

            /* acquire (read slot + inuse++) is mutually exclusive with remove_handle
             * and holds inuse to block vdec_close's free; put when done. NULL means
             * the slot was removed, so skip it. */
            pst_handle = vdec_acquire_handle(core_idx, i);
            if (pst_handle == NULL)
                continue;

            process_data(pst_handle, 30);
            vdec_put_handle(core_idx, i);
        }
        usleep_range(5, 10);    // delay more to give idle time to OS;
    }

    return 0;
}

int vdec_open(InitDecConfig *pInitDecCfg, void **pHandle)
{
    int                 fw_size;
    Uint16*             pus_bitCode;
    int                 core_idx = 1;
    int                 ret = RETCODE_FAILURE;
    vpu_buffer_t        vb_buffer;
    int                 cyclePerTick = 32768;
    DECODER_HANDLE      *pst_handle = NULL;
    VpuAttr             product_attr;
    int                 i;
    int                 reinit_count = 0;
    buffer_info_s       *buf_info;
    CodecInst*          pCodecInst;
    DecInfo*            pDecInfo;

    /* socIdx selects the chip and comes from user space: refuse an
     * out-of-range one before any core array is indexed. */
    if (pInitDecCfg->socIdx < 0 || pInitDecCfg->socIdx >= platform_get_soc_cnt()) {
        VLOG(ERR, "invalid socIdx %d, only %d device(s) present\n",
             pInitDecCfg->socIdx, platform_get_soc_cnt());
        return RETCODE_INVALID_PARAM;
    }

    core_idx = VPU_DecRequestCore(pInitDecCfg->socIdx);
    if (core_idx < 0) {
        VLOG(ERR, "no decode core on socIdx %d\n", pInitDecCfg->socIdx);
        return RETCODE_INVALID_PARAM;
    }

    pus_bitCode = (Uint16*)bit_code;
    fw_size = sizeof(bit_code) / sizeof(bit_code[0]);
reinit:
#ifdef MEDIA_V3
    mmu_set_config(core_idx, pInitDecCfg->mmuMode);
#endif
    ret = VPU_InitWithBitcode(core_idx, pus_bitCode, fw_size);
    if ((ret == RETCODE_VPU_RESPONSE_TIMEOUT) && (reinit_count < 3)) {
        reinit_count++;
        goto reinit;
    } else if ((ret != RETCODE_SUCCESS) && (ret != RETCODE_CALLED_BEFORE)) {
        VLOG(ERR, "VPU_InitWithBitcode failed! ret = %08x\n", ret);
        goto fail;
    }

    ret = PrintVpuProductInfo(core_idx, &product_attr);
    if (ret == RETCODE_VPU_RESPONSE_TIMEOUT) {
        VLOG(ERR, "PrintVpuProductInfo failed! ret = %08x\n", ret);
        goto fail;
    }

    pst_handle = osal_calloc(1, sizeof(DECODER_HANDLE));
    if (pst_handle == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->pst_frame_buffer = osal_calloc(1, MAX_REG_FRAME*sizeof(FrameBuffer));
    if (pst_handle->pst_frame_buffer == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->pst_frame_blk = osal_calloc(1, MAX_REG_FRAME*sizeof(vb_blk));
    if (pst_handle->pst_frame_blk == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->fb_info = osal_calloc(1, sizeof(DecGetFramebufInfo));
    if (pst_handle->fb_info == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->seq_info = osal_calloc(1, sizeof(DecInitialInfo));
    if (pst_handle->seq_info == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->output_info = osal_calloc(1, sizeof(DecOutputInfo));
    if (pst_handle->output_info == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    pst_handle->open_param = osal_calloc(1, sizeof(DecOpenParam));
    if (pst_handle->open_param == NULL) {
        ret = RETCODE_FAILURE;
        goto fail;
    }

    if ((pInitDecCfg->cmdQueueDepth > 0) && (pInitDecCfg->cmdQueueDepth <= COMMAND_QUEUE_DEPTH))
        pst_handle->cmd_queue_depth = pInitDecCfg->cmdQueueDepth;
    else
        pst_handle->cmd_queue_depth = COMMAND_QUEUE_DEPTH;
    set_default_dec_param(pst_handle->open_param);
    pst_handle->timestamp_pool = NULL;
    pst_handle->timestamp_decode = Queue_Create_With_Lock(32, sizeof(TIMESTAMP_INFO));
    pst_handle->timestamp_display = Queue_Create_With_Lock(32, sizeof(TIMESTAMP_INFO));
    pst_handle->display_frame = Queue_Create_With_Lock(32, sizeof(FRAME_INFO));
    pst_handle->busy_src_buffer = Queue_Create_With_Lock(pst_handle->cmd_queue_depth, sizeof(SRC_INFO));
    pst_handle->free_src_buffer = Queue_Create_With_Lock(pst_handle->cmd_queue_depth, sizeof(PhysicalAddress));
    pst_handle->map_type = COMPRESSED_FRAME_MAP;
    pst_handle->core_idx = core_idx;
    pst_handle->soc_idx = pInitDecCfg->socIdx;
    pst_handle->frame_buffer_count = pInitDecCfg->frameBufferCount;
    pst_handle->async_getframe = pInitDecCfg->async_getframe;
    pst_handle->open_param->coreIdx = core_idx;
    pst_handle->open_param->bitstreamMode = pInitDecCfg->BsMode;
    pst_handle->channel_index = pInitDecCfg->chnNum;
    pst_handle->wtl_format = FORMAT_420;
    pst_handle->open_param->wtlEnable = pInitDecCfg->wtl_enable;
    pst_handle->seq_info->picWidth = pInitDecCfg->picWidth;
    pst_handle->seq_info->picHeight = pInitDecCfg->picHeight;
    init_completion(&pst_handle->semGetFrameCmd);
    if (pInitDecCfg->codec == CODEC_H265)
        pst_handle->open_param->bitstreamFormat = STD_HEVC;
    else
        pst_handle->open_param->bitstreamFormat = STD_AVC;

    if (pInitDecCfg->bsBufferSize)
        vb_buffer.size = pInitDecCfg->bsBufferSize;
    else
        vb_buffer.size = pst_handle->open_param->bitstreamBufferSize;

    osal_memset(pst_handle->bsBufFlag, 0, 4);
    if (pInitDecCfg->bitstream_buffer != NULL) {
        if(pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END)
            osal_memset(pst_handle->bsBufFlag, 1, pst_handle->cmd_queue_depth);
        else
            pst_handle->bsBufFlag[0] = 1;
    }
    if(pInitDecCfg->frame_buffer == NULL || pInitDecCfg->Ytable_buffer == NULL || pInitDecCfg->Ctable_buffer == NULL)
        pst_handle->frameBufFlag = 0;
    else
        pst_handle->frameBufFlag = 1;

    if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
        for (i=0; i<pst_handle->cmd_queue_depth; i++) {
            if(pst_handle->bsBufFlag[i] == 0) {
                if(vdi_allocate_dma_memory(core_idx, &vb_buffer, "DEC_BS", 0) < 0) {
                    ret = RETCODE_INSUFFICIENT_RESOURCE;
                    goto fail;
                }
            }
            else {
                buf_info = (buffer_info_s *)pInitDecCfg->bitstream_buffer;
#ifdef MEDIA_V3
                if (mmu_is_enabled(core_idx)) {
                    /* MMU enabled: attach + map user buffer in place, no cross-4G bounce */
                    vb_buffer.phys_addr = buf_info[i].phys_addr;
                    vb_buffer.size = buf_info[i].size;
                    vb_buffer.virt_addr = (unsigned long)phys_to_virt(buf_info[i].phys_addr);
                    vb_buffer.base = vb_buffer.virt_addr;
                    vdi_attach_dma_memory(core_idx, &vb_buffer, 1);
                }
                else
#endif
                if(CheckTopAddr(core_idx, buf_info[i].phys_addr, buf_info[i].size)) {
                    vb_buffer.phys_addr = buf_info[i].phys_addr;
                    vb_buffer.size = buf_info[i].size;
                    vb_buffer.virt_addr = (unsigned long)phys_to_virt(vb_buffer.phys_addr);
                    vb_buffer.base = vb_buffer.virt_addr;
                    vdi_attach_dma_memory(core_idx, &vb_buffer, 1);
                }
                else {
                    if(vdi_allocate_dma_memory(core_idx, &vb_buffer, "DEC_BS", 0) < 0) {
                        ret = RETCODE_INSUFFICIENT_RESOURCE;
                        goto fail;
                    }
                    pst_handle->bsBufFlag[i] = 0;
                    VLOG(WARN, "core:%d Bitstream buf%d across 4G memory.\n", core_idx, i);
                }
            }

            pst_handle->bitstream_buffer[i] = vb_buffer.phys_addr;
            Queue_Enqueue(pst_handle->free_src_buffer, &vb_buffer.phys_addr);
        }
        pst_handle->bitstream_size = vb_buffer.size;
        pst_handle->open_param->bitstreamBufferSize = 0;
        pst_handle->open_param->bitstreamBuffer = 0;

    } else if (pst_handle->open_param->bitstreamMode == BS_MODE_INTERRUPT) {
        if(pst_handle->bsBufFlag[0] == 0) {
            if(vdi_allocate_dma_memory(core_idx, &vb_buffer, "DEC_BS", 0) < 0) {
                ret = RETCODE_INSUFFICIENT_RESOURCE;
                goto fail;
            }
        }
        else {
            buf_info = (buffer_info_s *)pInitDecCfg->bitstream_buffer;
#ifdef MEDIA_V3
            if (mmu_is_enabled(core_idx)) {
                /* MMU enabled: attach + map user buffer in place, no cross-4G bounce */
                vb_buffer.phys_addr = buf_info[0].phys_addr;
                vb_buffer.size = buf_info[0].size;
                vb_buffer.virt_addr = (unsigned long)phys_to_virt(buf_info[0].phys_addr);
                vb_buffer.base = vb_buffer.virt_addr;
                vdi_attach_dma_memory(core_idx, &vb_buffer, 1);
            }
            else
#endif
            if(CheckTopAddr(core_idx, buf_info[0].phys_addr, buf_info[0].size)) {
                vb_buffer.phys_addr = buf_info[0].phys_addr;
                vb_buffer.size = buf_info[0].size;
                vb_buffer.virt_addr = (unsigned long)phys_to_virt(vb_buffer.phys_addr);
                vb_buffer.base = vb_buffer.virt_addr;
                vdi_attach_dma_memory(core_idx, &vb_buffer, 1);
            }
            else {
                if(vdi_allocate_dma_memory(core_idx, &vb_buffer, "DEC_BS", 0) < 0) {
                    ret = RETCODE_INSUFFICIENT_RESOURCE;
                    goto fail;
                }
                pst_handle->bsBufFlag[0] = 0;
                VLOG(WARN, "core:%d Bitstream buf0 across 4G memory.\n", core_idx);
            }
        }
        pst_handle->bitstream_buffer[0] = vb_buffer.phys_addr;
        pst_handle->bitstream_size = vb_buffer.size;
        pst_handle->open_param->bitstreamBufferSize = vb_buffer.size;
        pst_handle->open_param->bitstreamBuffer = pst_handle->bitstream_buffer[0];
    }
    pst_handle->open_param->cmdQueueDepth = pst_handle->cmd_queue_depth;
    pst_handle->open_param->reorderEnable = pInitDecCfg->reorder_enable;

    ret = VPU_DecOpen(&pst_handle->handle, pst_handle->open_param);
    if (ret != RETCODE_SUCCESS) {
        VLOG(ERR, "Failed to VPU_DecOpen(ret:%d)\n", ret);
        goto fail;
    }

    if(pst_handle->frameBufFlag == 1) {
        pCodecInst = pst_handle->handle;
        pDecInfo = &pCodecInst->CodecInfo->decInfo;
        pDecInfo->frameBufFlag = 1;
        pst_handle->numOfDecFbc = pInitDecCfg->numOfDecFbc;
        pst_handle->numOfDecwtl = pInitDecCfg->numOfDecwtl;
        buf_info = (buffer_info_s *)pInitDecCfg->frame_buffer;
        VLOG(INFO, "Frame buffer alloc by user. numOfDecFbc:%d numOfDecwtl:%d\n", pst_handle->numOfDecFbc, pst_handle->numOfDecwtl);
        for(i=0; i<(pst_handle->numOfDecFbc+pst_handle->numOfDecwtl); i++) {
            pst_handle->pst_frame_buffer[i].bufY = buf_info[i].phys_addr;
            pst_handle->pst_frame_buffer[i].size = buf_info[i].size;
        }

        buf_info = (buffer_info_s *)pInitDecCfg->Ytable_buffer;
        for(i=0; i<(pst_handle->numOfDecFbc); i++) {
            pDecInfo->vbFbcYTbl[i].phys_addr = buf_info[i].phys_addr;
            pDecInfo->vbFbcYTbl[i].size = buf_info[i].size;
            pDecInfo->vbFbcYTbl[i].virt_addr =  (unsigned long)phys_to_virt(buf_info[i].phys_addr);
            vdi_attach_dma_memory(core_idx, &pDecInfo->vbFbcYTbl[i], 1);
        }
        buf_info = (buffer_info_s *)pInitDecCfg->Ctable_buffer;
        for(i=0; i<(pst_handle->numOfDecFbc); i++) {
            pDecInfo->vbFbcCTbl[i].phys_addr = buf_info[i].phys_addr;
            pDecInfo->vbFbcCTbl[i].size = buf_info[i].size;
            pDecInfo->vbFbcCTbl[i].virt_addr =  (unsigned long)phys_to_virt(buf_info[i].phys_addr);
            vdi_attach_dma_memory(core_idx, &pDecInfo->vbFbcCTbl[i], 1);
        }
    }


    if (TRUE == product_attr.supportNewTimer)
        cyclePerTick = 256;
    VPU_DecGiveCommand(pst_handle->handle, SET_CYCLE_PER_TICK,     (void *)&cyclePerTick);
    base_mod_jobs_init(&pst_handle->jobs, 1, 1, 0);
    sema_init(&pst_handle->sem_release, 0);
    *pHandle = pst_handle;
    vdec_insert_handle(pst_handle);
    pst_handle->wait_decoded_finish  = 1;

    return RETCODE_SUCCESS;

fail:

    VPU_DecReleaseCore(core_idx);
    VPU_DeInit(core_idx);

    if (pst_handle == NULL)
        return ret;

    for (i=0; i<pst_handle->cmd_queue_depth; i++) {
        /* use real bitstream_size (open_param->bitstreamBufferSize is 0 for PIC_END, would leak);
         * MMU entry + real phys are recovered from the VDI pool inside vdi_free/dettach. */
        vb_buffer.size = pst_handle->bitstream_size;
        vb_buffer.phys_addr = pst_handle->bitstream_buffer[i];
        if (vb_buffer.phys_addr) {
            if(pst_handle->bsBufFlag[i] == 0)
                vdi_free_dma_memory(pst_handle->core_idx, &vb_buffer, 0, 0);
            else
                vdi_dettach_dma_memory(pst_handle->core_idx, &vb_buffer);
        }
    }

    Queue_Destroy(pst_handle->display_frame);
    Queue_Destroy(pst_handle->busy_src_buffer);
    Queue_Destroy(pst_handle->free_src_buffer);
    Queue_Destroy(pst_handle->timestamp_decode);
    Queue_Destroy(pst_handle->timestamp_display);

    if (pst_handle->pst_frame_buffer)
        vfree(pst_handle->pst_frame_buffer);

    if (pst_handle->pst_frame_blk)
        vfree(pst_handle->pst_frame_blk);

    if (pst_handle->fb_info)
        vfree(pst_handle->fb_info);

    if (pst_handle->seq_info)
        vfree(pst_handle->seq_info);

    if (pst_handle->output_info)
        vfree(pst_handle->output_info);

    if (pst_handle->open_param)
        vfree(pst_handle->open_param);

    if (pst_handle)
        vfree(pst_handle);

    return ret;
}

int vdec_close(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    vpu_buffer_t vb;
    int i;
    int ret;

    if (pst_handle == NULL)
        return 0;

    if (pst_handle->wait_decoded_finish) {
        pst_handle->wait_decoded_finish = 0;
        pst_handle->stop_wait_interrupt = 1;
        down(&pst_handle->sem_release);
    }

    vdec_remove_handle(pst_handle);

    vdec_wait_handle_idle(pst_handle->core_idx, pst_handle->channel_index);

    for (i=0; i<pst_handle->cmd_queue_depth; i++) {
        /* MMU entry + real phys are recovered from the VDI pool inside vdi_free/dettach */
        vb.size = pst_handle->bitstream_size;
        vb.phys_addr = pst_handle->bitstream_buffer[i];
        if (vb.phys_addr) {
            if(pst_handle->bsBufFlag[i] == 0)
                vdi_free_dma_memory(pst_handle->core_idx, &vb, 0, 0);
            else
                vdi_dettach_dma_memory(pst_handle->core_idx, &vb);
            pst_handle->bitstream_buffer[i] = 0;
        }
    }

    do {
        VPU_DecFrameBufferFlush(pst_handle->handle, NULL, NULL);
        ret = VPU_DecClose(pst_handle->handle);
        if (ret != RETCODE_SUCCESS)
            msleep(1);
    } while (ret == RETCODE_VPU_STILL_RUNNING);

    VPU_DecReleaseCore(pst_handle->core_idx);
    VPU_DeInit(pst_handle->core_idx);

    Queue_Destroy(pst_handle->display_frame);
    Queue_Destroy(pst_handle->busy_src_buffer);
    Queue_Destroy(pst_handle->free_src_buffer);
    Queue_Destroy(pst_handle->timestamp_decode);
    Queue_Destroy(pst_handle->timestamp_display);

    if(pst_handle->timestamp_pool) {
        vfree(pst_handle->timestamp_pool);
        pst_handle->timestamp_pool = NULL;
    }

    if (pst_handle->pst_frame_buffer) {
        vfree(pst_handle->pst_frame_buffer);
        pst_handle->pst_frame_buffer = NULL;
    }

    if (pst_handle->pst_frame_blk) {
        vfree(pst_handle->pst_frame_blk);
        pst_handle->pst_frame_blk = NULL;
    }

    if (pst_handle->fb_info) {
        vfree(pst_handle->fb_info);
        pst_handle->fb_info = NULL;
    }

    if (pst_handle->seq_info) {
        vfree(pst_handle->seq_info);
        pst_handle->seq_info = NULL;
    }

    if (pst_handle->output_info) {
        vfree(pst_handle->output_info);
        pst_handle->output_info = NULL;
    }

    if (pst_handle->open_param) {
        vfree(pst_handle->open_param);
        pst_handle->open_param = NULL;
    }

    base_mod_jobs_exit(&pst_handle->jobs);
    osal_free(pst_handle);
    return 0;
}

int vdec_reset(void *pHandle)
{

    return 0;
}

int vdec_decode_frame(void *pHandle, DecOnePicCfg *pdopc, int timeout_ms)
{
    PhysicalAddress rd_ptr;
    PhysicalAddress wr_ptr;
    Uint32 room = 0;
    Uint32 temp_room = 0;
    int ret = RETCODE_SUCCESS;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    PhysicalAddress *buffer_addr;
    QueueStatusInfo queue_status = {0};
    SRC_INFO src_info;
    TIMESTAMP_INFO timestamp_info;

    if (pst_handle->user_pic_enable && pdopc->bsLen)
        return RETCODE_QUEUEING_FAILURE;

    if(pst_handle->seq_status == SEQ_DECODE_WRONG_RESOLUTION ||
        pst_handle->seq_status == SEQ_DECODE_FRAMEBUFFER_NOTENOUGH) {
        return RETCODE_INVALID_PARAM;
    }

    if (vdi_get_suspend_state()) {
        return RETCODE_QUEUEING_FAILURE;
    }

    if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
        if (pst_handle->seq_status == SEQ_INIT_START) {
            return RETCODE_QUEUEING_FAILURE;
        }
        VPU_DecGiveCommand(pst_handle->handle, DEC_GET_QUEUE_STATUS, &queue_status);
        if (queue_status.instanceQueueFull)
            return RETCODE_QUEUEING_FAILURE;

        if (pdopc->bsLen > 0 && pst_handle->loop_flag) {
            pst_handle->loop_flag = 0;
            pst_handle->seq_status = SEQ_DECODE_START;
        } else if (pdopc->bsLen == 0) {
            if(pst_handle->seq_status == SEQ_INIT_NON)
                return RETCODE_QUEUEING_FAILURE;

            if (queue_status.instanceQueueCount || Queue_Get_Cnt(pst_handle->display_frame)) {
                if (pst_handle->is_bind_mode)
                    fill_vbbuffer(pst_handle);
                return RETCODE_QUEUEING_FAILURE;
            } else if (pst_handle->seq_status == SEQ_DECODE_FINISH) {
                pst_handle->loop_flag = 1;
                return RETCODE_SUCCESS;
            }
        }

        buffer_addr = (PhysicalAddress *)Queue_Dequeue(pst_handle->free_src_buffer);
        if (buffer_addr == NULL)
            return RETCODE_QUEUEING_FAILURE;

        if (pst_handle->bitstream_size < pdopc->bsLen) {
            VLOG(ERR, "stream buffer full\n");
            return -1;
        }

        vdi_write_memory(pst_handle->core_idx, *buffer_addr, pdopc->bsAddr, pdopc->bsLen, HOST_ENDIAN);
        src_info.stream_addr = *buffer_addr;
        src_info.stream_len = pdopc->bsLen;
        Queue_Enqueue(pst_handle->busy_src_buffer, &src_info);
        if (pdopc->bsLen) {
            timestamp_info.pts = pdopc->pts;
            timestamp_info.dts = pdopc->dts;
            Queue_Enqueue(pst_handle->timestamp_decode, (void *)&timestamp_info);
        }

        if (pdopc->bsLen == 0) {
            if (pst_handle->seq_status != SEQ_DECODE_FINISH)
                return RETCODE_QUEUEING_FAILURE;
        }
    } else if (pst_handle->open_param->bitstreamMode == BS_MODE_INTERRUPT) {
        VPU_DecGetBitstreamBuffer(pst_handle->handle, &rd_ptr, &wr_ptr, &room);
        pst_handle->emptyBufSize = room;
        if (room < pdopc->bsLen)
            return RETCODE_QUEUEING_FAILURE;

        if (pdopc->bsLen > 0) {
            if (wr_ptr + pdopc->bsLen > pst_handle->bitstream_buffer[0] + pst_handle->bitstream_size) {
                temp_room = pst_handle->bitstream_buffer[0] + pst_handle->bitstream_size - wr_ptr;
                vdi_write_memory(pst_handle->core_idx, wr_ptr, pdopc->bsAddr, temp_room, HOST_ENDIAN);
                wr_ptr = pst_handle->bitstream_buffer[0];
                vdi_write_memory(pst_handle->core_idx, wr_ptr, pdopc->bsAddr + temp_room,
                    pdopc->bsLen - temp_room, HOST_ENDIAN);
            } else {
                vdi_write_memory(pst_handle->core_idx, wr_ptr, pdopc->bsAddr, pdopc->bsLen, HOST_ENDIAN);
            }
        }

        ret = VPU_DecUpdateBitstreamBuffer(pst_handle->handle, pdopc->bsLen);
        if (ret != RETCODE_SUCCESS) {
            VLOG(ERR, "VPU_DecUpdateBitstreamBuffer failed! ret = %08x\n",ret);
            return ret;
        }

        if (pdopc->bsLen == 0) {
            if ((pst_handle->seq_status != SEQ_DECODE_FINISH) || Queue_Get_Cnt(pst_handle->display_frame)) {
                if (pst_handle->is_bind_mode)
                    fill_vbbuffer(pst_handle);
                return RETCODE_QUEUEING_FAILURE;
            }
        }
    }
    vdi_update_channel_frames(pst_handle->core_idx, pst_handle->handle->instIndex, IN_FRAME, 1);
    if (pst_handle->is_bind_mode)
        fill_vbbuffer(pst_handle);

    return ret;
}

static int get_user_pic(void *pHandle, DispFrameCfg *pdfc)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    vdi_update_channel_frames(pst_handle->core_idx, pst_handle->handle->instIndex, OUT_FRAME, 1);
    memcpy(pdfc, &pst_handle->usr_pic, sizeof(DispFrameCfg));

    return 0;
}

static int get_codec_pic(void *pHandle, DispFrameCfg *pdfc)
{
    FRAME_INFO *frame_info;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    TIMESTAMP_INFO *timestamp_info;
    DecOutputInfo info;
    int index_frame;

    frame_info = (FRAME_INFO *)Queue_Dequeue(pst_handle->display_frame);
    if (frame_info == NULL) {
        return DRV_ERR_VDEC_BUF_EMPTY;
    }

    pdfc->width = pst_handle->seq_info->picCropRect.right;
    pdfc->height = pst_handle->seq_info->picCropRect.bottom;
    index_frame = pdfc->indexFrameDisplay = frame_info->frame_idx;
    info.indexFrameDisplay = index_frame;
    VPU_DecGiveCommand(pst_handle->handle, DEC_GET_DISPLAY_OUTPUT_INFO, &info);
    if (pst_handle->open_param->wtlEnable) {//yuv
        index_frame += pst_handle->numOfDecFbc;
        pdfc->cbcrInterleave = pst_handle->pst_frame_buffer[index_frame].cbcrInterleave;
        pdfc->nv21 = pst_handle->pst_frame_buffer[index_frame].nv21;
        pdfc->strideY = pst_handle->pst_frame_buffer[index_frame].stride;
        if (pdfc->cbcrInterleave)
            pdfc->strideC = pdfc->strideY;
        else
            pdfc->strideC = pdfc->strideY >> 1;
#ifdef MEDIA_V3
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[index_frame].bufY, &pdfc->phyAddr[0]);
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[index_frame].bufCb, &pdfc->phyAddr[1]);
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[index_frame].bufCr, &pdfc->phyAddr[2]);
#else
        pdfc->phyAddr[0] = pst_handle->pst_frame_buffer[index_frame].bufY;
        pdfc->phyAddr[1] = pst_handle->pst_frame_buffer[index_frame].bufCb;
        pdfc->phyAddr[2] = pst_handle->pst_frame_buffer[index_frame].bufCr;
#endif
        pdfc->addr[0] = (void *)phys_to_virt(pdfc->phyAddr[0]);
        pdfc->addr[1] = (void *)phys_to_virt(pdfc->phyAddr[1]);
        pdfc->addr[2] = (void *)phys_to_virt(pdfc->phyAddr[2]);
        pdfc->length[0] = pdfc->strideY * pdfc->height;
        pdfc->length[1] = pdfc->strideC * pdfc->height >> 1;
        pdfc->length[2] = (!pdfc->cbcrInterleave) ? pdfc->length[1] : 0;
        pdfc->bCompressFrame = 0;;
    } else {//fbc
        VPU_DecGiveCommand(pst_handle->handle, DEC_GET_FRAMEBUF_INFO, pst_handle->fb_info);
        pdfc->cbcrInterleave = pst_handle->pst_frame_buffer[index_frame].cbcrInterleave;
        pdfc->nv21 = pst_handle->pst_frame_buffer[index_frame].nv21;
        pdfc->strideY = pst_handle->pst_frame_buffer[index_frame].stride;
        if (pdfc->cbcrInterleave)
            pdfc->strideC = pdfc->strideY;
        else
            pdfc->strideC = pdfc->strideY >> 1;
#ifdef MEDIA_V3
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[index_frame].bufY, &pdfc->phyAddr[0]);
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[index_frame].bufCb, &pdfc->phyAddr[1]);
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->fb_info->vbFbcYTbl[index_frame].phys_addr, &pdfc->phyAddr[2]);
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->fb_info->vbFbcCTbl[index_frame].phys_addr, &pdfc->phyAddr[3]);
#else
        pdfc->phyAddr[0] = pst_handle->pst_frame_buffer[index_frame].bufY;
        pdfc->phyAddr[1] = pst_handle->pst_frame_buffer[index_frame].bufCb;
        pdfc->phyAddr[2] = pst_handle->fb_info->vbFbcYTbl[index_frame].phys_addr;
        pdfc->phyAddr[3] = pst_handle->fb_info->vbFbcCTbl[index_frame].phys_addr;
#endif
        pdfc->addr[0] = (void *)phys_to_virt(pdfc->phyAddr[0]);
        pdfc->addr[1] = (void *)phys_to_virt(pdfc->phyAddr[1]);
        pdfc->addr[2] = (void *)phys_to_virt(pdfc->phyAddr[2]);
        pdfc->addr[3] = (void *)phys_to_virt(pdfc->phyAddr[3]);
        pdfc->length[0] = pdfc->strideY * pdfc->height;
        pdfc->length[1] = VPU_ALIGN16(pdfc->strideC)*pdfc->height;
        pdfc->length[2] = CalculateAuxBufferSize(AUX_BUF_TYPE_FBC_Y_OFFSET,
            pst_handle->open_param->bitstreamFormat, pdfc->width, pdfc->height);
        pdfc->length[3] = CalculateAuxBufferSize(AUX_BUF_TYPE_FBC_C_OFFSET,
            pst_handle->open_param->bitstreamFormat, pdfc->width, pdfc->height);
        pdfc->bCompressFrame = 1;
    }

    if (pst_handle->open_param->bitstreamMode == BS_MODE_PIC_END) {
        timestamp_info = (TIMESTAMP_INFO *)Queue_Dequeue(pst_handle->timestamp_display);
        if (timestamp_info) {
            pdfc->pts = timestamp_info->pts;
            pdfc->dts = timestamp_info->dts;
        }
    }

    pdfc->endian = HOST_ENDIAN;
    pdfc->picType = info.picType;
    pdfc->seqenceNo = frame_info->seqenceno;
    pdfc->interlacedFrame = frame_info->interlaced_frame;
    pdfc->decHwTime = frame_info->decode_hwtime;
    vdi_update_channel_frames(pst_handle->core_idx, pst_handle->handle->instIndex, OUT_FRAME, 1);
    return 0;
}

int vdec_get_frame(void *pHandle, DispFrameCfg *pdfc, int timeout_ms)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    int ret = RETCODE_SUCCESS;

    timeout_ms = (timeout_ms < 0) ? (2 * 1000) : timeout_ms;
    if (timeout_ms > 10 * 1000)
        timeout_ms = 10 * 1000;

    if (!pst_handle->user_pic_enable && pst_handle->async_getframe)     // async get frame
        return get_codec_pic(pHandle, pdfc);

    if (!pst_handle->user_pic_enable && !pst_handle->async_getframe) {  //sync get frame
        if (timeout_ms == 0) {
            return get_codec_pic(pHandle, pdfc);
        } else {
            ret = wait_for_completion_timeout(&pst_handle->semGetFrameCmd,
                msecs_to_jiffies(timeout_ms));

            if (ret >= 0) {
                if (Queue_Get_Cnt(pst_handle->display_frame) > 0)
                    return get_codec_pic(pHandle, pdfc);

                return -2;
            }
        }
    }

    if (!pst_handle->user_pic_mode &&
        pst_handle->seq_status != SEQ_DECODE_FINISH &&
        Queue_Get_Cnt(pst_handle->display_frame)) //enable user pic and instant=0
        return get_codec_pic(pHandle, pdfc);

    return get_user_pic(pHandle, pdfc);
}

void vdec_release_frame(void *pHandle, void *arg, PhysicalAddress addr)
{
    int frame_idx = (uintptr_t)arg;
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    PhysicalAddress _addr;
    vb_blk blk;
    struct vb_s *vb;

    if ((frame_idx < 0) || (frame_idx >= MAX_GDI_IDX))
        return ;

    if (pst_handle->open_param->wtlEnable) {
#ifdef MEDIA_V3
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[frame_idx + pst_handle->numOfDecFbc].bufY, &_addr);
#else
        _addr = pst_handle->pst_frame_buffer[frame_idx + pst_handle->numOfDecFbc].bufY;
#endif
        blk = pst_handle->pst_frame_blk[frame_idx + pst_handle->numOfDecFbc];
    } else {
#ifdef MEDIA_V3
        mmu_get_phys_addr(pst_handle->core_idx, pst_handle->pst_frame_buffer[frame_idx].bufY, &_addr);
#else
        _addr = pst_handle->pst_frame_buffer[frame_idx].bufY;
#endif
        blk = pst_handle->pst_frame_blk[frame_idx];
    }

    if (_addr != addr) {
        return ;
    }

    vb = (struct vb_s *)blk;

    if (atomic_read(&vb->usr_cnt) <= 1)
        return ;

    atomic_add_unless(&vb->usr_cnt, -1, 1);

    return ;
}

void vdec_attach_vb(void *pHandle, VB_INFO vb_info)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    pst_handle->vb_info = vb_info;

    return;
}

int vdec_get_display_frame_count(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    if (pst_handle->user_pic_enable) {
        if (pst_handle->user_pic_mode)
            return 1;

        if (pst_handle->seq_status == SEQ_DECODE_FINISH)
            return 1;
    }

    return Queue_Get_Cnt(pst_handle->display_frame);
}

void vdec_attach_callback(DRV_VDEC_DRV_CALLBACK pCbFunc)
{
    return;
}

void set_cbcr_format(void *pHandle, int cbcrInterleave, int nv21)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    pst_handle->cbcr_interleave = cbcrInterleave;
    pst_handle->nv21 = nv21;
    VPU_DecSetCbCr(pst_handle->handle, cbcrInterleave, nv21);

    return ;
}

void get_status(void *pHandle, void* status)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    vdec_chn_status_s *_status = status;

    _status->u8BusySrcBuffer = Queue_Get_Cnt(pst_handle->busy_src_buffer);
    _status->u8FreeSrcBuffer = Queue_Get_Cnt(pst_handle->free_src_buffer);
    _status->u32EmptyStreamBufSzie = pst_handle->emptyBufSize;
    _status->u8Status = pst_handle->seq_status;

    _status->stSeqinitalInfo.s32PicWidth = pst_handle->seq_info->picWidth;
    _status->stSeqinitalInfo.s32PicHeight = pst_handle->seq_info->picHeight;
    _status->stSeqinitalInfo.s32FRateNumerator = pst_handle->seq_info->fRateNumerator;
    _status->stSeqinitalInfo.s32FRateDenominator = pst_handle->seq_info->fRateDenominator;
    _status->stSeqinitalInfo.stPicCropRect.top = pst_handle->seq_info->picCropRect.top;
    _status->stSeqinitalInfo.stPicCropRect.bottom = pst_handle->seq_info->picCropRect.bottom;
    _status->stSeqinitalInfo.stPicCropRect.right = pst_handle->seq_info->picCropRect.right;
    _status->stSeqinitalInfo.stPicCropRect.left = pst_handle->seq_info->picCropRect.left;
    _status->stSeqinitalInfo.s32MinFrameBufferCount = pst_handle->seq_info->minFrameBufferCount;
    _status->stSeqinitalInfo.s32FrameBufDelay = pst_handle->seq_info->frameBufDelay;
    _status->stSeqinitalInfo.s32Profile = pst_handle->seq_info->profile;
    _status->stSeqinitalInfo.s32Level = pst_handle->seq_info->level;
    _status->stSeqinitalInfo.s32Interlace = pst_handle->seq_info->interlace;
    _status->stSeqinitalInfo.s32MaxNumRefFrmFlag = pst_handle->seq_info->maxNumRefFrmFlag;
    _status->stSeqinitalInfo.s32MaxNumRefFrm = pst_handle->seq_info->maxNumRefFrm;
    _status->stSeqinitalInfo.s32AspectRateInfo = pst_handle->seq_info->aspectRateInfo;
    _status->stSeqinitalInfo.s32BitRate = pst_handle->seq_info->bitRate;
    _status->stSeqinitalInfo.s32LumaBitdepth = pst_handle->seq_info->lumaBitdepth;
    _status->stSeqinitalInfo.s32ChromaBitdepth = pst_handle->seq_info->chromaBitdepth;
    _status->stSeqinitalInfo.u8CoreIdx = pst_handle->core_idx;
}

static int flush_decode(void *param)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)param;
    DecOnePicCfg dopc = {0};

    while(1) {
        if (vdec_decode_frame(pst_handle, &dopc, 0) == RETCODE_SUCCESS)
            break;
        msleep(10);
    }

    return 0;
}

int set_stride_align(void *pHandle, int align)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    pst_handle->stride_align = align;
    return 0;
}

int set_user_pic(void *pHandle, const DispFrameCfg *frame_cfg)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    memcpy(&pst_handle->usr_pic, frame_cfg, sizeof(DispFrameCfg));

    return 0;
}

int enable_user_pic(void *pHandle, int instant)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    void *thread_handle;
    char thread_name[32] = {0};

    pst_handle->user_pic_enable = 1;
    pst_handle->user_pic_mode = instant;

    if (instant)
        return 0;

    //create thread to flush vcodec
    sprintf(thread_name, "vdec_core%d_%d_flush", pst_handle->core_idx, pst_handle->channel_index);
    thread_handle = osal_thread_create(flush_decode, pst_handle, thread_name);
    if (thread_handle == NULL)
        return RETCODE_FAILURE;

    return 0;
}

int disable_user_pic(void *pHandle)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;
    int ret;

    if (pst_handle->wait_decoded_finish) {
        pst_handle->stop_wait_interrupt = 1;
        down(&pst_handle->sem_release);
        pst_handle->wait_decoded_finish  = 0;
    }
    vdec_remove_handle(pst_handle);
    /* After unlinking, wait for this slot's inuse to reach zero (blocking a worker
     * that may still be in process_data) before Close/Open rebuilds the firmware
     * instance, to avoid concurrent access to the handle. */
    vdec_wait_handle_idle(pst_handle->core_idx, pst_handle->channel_index);

    do {
        VPU_DecFrameBufferFlush(pst_handle->handle, NULL, NULL);
        ret = VPU_DecClose(pst_handle->handle);
    } while (ret == RETCODE_VPU_STILL_RUNNING);

    ret = VPU_DecOpen(&pst_handle->handle, pst_handle->open_param);
    if (ret != RETCODE_SUCCESS) {
        VLOG(ERR, "Failed to VPU_DecOpen(ret:%d)\n", ret);
        return ret;
    }

    pst_handle->stop_wait_interrupt = 0;
    pst_handle->user_pic_enable = 0;
    pst_handle->seq_status = SEQ_INIT_NON;
    vdec_insert_handle(pst_handle);
    pst_handle->wait_decoded_finish  = 1;

    return 0;
}

int set_display_mode(void *pHandle, int display_mode)
{
    DECODER_HANDLE *pst_handle = (DECODER_HANDLE *)pHandle;

    pst_handle->display_mode = display_mode;
    return 0;
}
