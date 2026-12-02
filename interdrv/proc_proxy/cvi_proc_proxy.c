// SPDX-License-Identifier: GPL-2.0
/*
 * Dual OS: expose the small-core `proc_xxx` debug output as /proc/soph/xxx
 * on the big core, separate from the existing /proc/cvitek nodes.
 *
 * A read of a node sends MSG_CMD_SYS_GET_PROC_TEXT over the cvi_msg channel
 * (cvi_ipcm.ko) and gets the text the small-core command printed, chunk by
 * chunk (see comm_proc_text.h).
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>

#include "ipcmsg_kern.h"
#include "comm_proc_text.h"

#define MSG_SERVICE_NAME	"CVI_MMF_MSG"
#define PROC_DIR		"soph"
#define MSG_TIMEOUT_MS		3000

struct proc_node {
	const char *name;	/* /proc/soph/<name> */
	const char *cmd;	/* small-core cli command */
	struct proc_dir_entry *entry;
};

static struct proc_node g_nodes[] = {
	{ "sys", "proc_sys", NULL },
	{ "vb", "proc_vb", NULL },
	{ "vi", "proc_vi", NULL },
	{ "vi_dbg", "proc_vi_dbg", NULL },
	{ "vpss", "proc_vpss", NULL },
	{ "vo", "proc_vo", NULL },
	{ "vo_disp", "proc_vo_disp", NULL },
	{ "gdc", "proc_gdc", NULL },
	{ "rgn", "proc_rgn", NULL },
	{ "venc", "proc_venc", NULL },
	{ "h264e", "proc_h264e", NULL },
	{ "h265e", "proc_h265e", NULL },
	{ "jpege", "proc_jpege", NULL },
	{ "rc", "proc_rc", NULL },
	{ "codec", "proc_codec", NULL },
	{ "vdec", "proc_vdec", NULL },
	{ "mipi_tx", "proc_mipi_tx", NULL },
	{ "mipi_rx", "proc_mipi_rx", NULL },
};

static bool g_dir_created;
static DEFINE_MUTEX(g_lock);	/* the small core keeps one capture at a time */

/* fetch the whole text of @cmd, returns its length or a negative errno */
static int fetch_text(int msg_id, const char *cmd, char *buf, bool *truncated)
{
	proc_text_req_s req = {};
	proc_text_resp_s *resp;
	unsigned int total = 0, resp_len;
	int ret = 0, ret_val;

	resp = kmalloc(sizeof(*resp), GFP_KERNEL);
	if (!resp)
		return -ENOMEM;

	strscpy(req.name, cmd, sizeof(req.name));
	*truncated = false;

	do {
		req.offset = total;
		if (ipcmsg_kern_send_sync(msg_id, PROC_TEXT_MSG_MOD_SYS, PROC_TEXT_MSG_CMD,
				&req, sizeof(req), resp, sizeof(*resp), &resp_len,
				&ret_val, MSG_TIMEOUT_MS)) {
			ret = -ETIMEDOUT;
			break;
		}
		if (ret_val || resp_len < offsetof(proc_text_resp_s, data) ||
		    resp->offset != total ||
		    resp->len > resp_len - offsetof(proc_text_resp_s, data) ||
		    total + resp->len > PROC_TEXT_BUF_MAX) {
			ret = -EIO;
			break;
		}
		memcpy(buf + total, resp->data, resp->len);
		total += resp->len;
		*truncated = resp->truncated;
		if (!resp->len || total >= resp->total)
			break;
	} while (1);

	kfree(resp);
	return ret ? ret : (int)total;
}

static int proc_node_show(struct seq_file *m, void *v)
{
	struct proc_node *node = m->private;
	bool truncated = false;
	char *buf;
	int len, msg_id;

	buf = vmalloc(PROC_TEXT_BUF_MAX);
	if (!buf)
		return -ENOMEM;

	/*
	 * Register the msg service only while reading. A resident service would
	 * make CVI_MSG_IsInited() of the media apps true before they init, and
	 * their CVI_MSG_Deinit() would tear it down under us.
	 */
	mutex_lock(&g_lock);
	msg_id = ipcmsg_kern_open(MSG_SERVICE_NAME);
	if (msg_id < 0) {
		len = -ENODEV;
	} else {
		len = fetch_text(msg_id, node->cmd, buf, &truncated);
		ipcmsg_kern_close(msg_id, MSG_SERVICE_NAME);
	}
	mutex_unlock(&g_lock);

	if (len < 0)
		seq_printf(m, "%s: small core not available (%d)\n", node->cmd, len);
	else
		seq_write(m, buf, len);
	if (len >= 0 && truncated)
		seq_puts(m, "\n[text truncated]\n");

	vfree(buf);
	return 0;
}

static int proc_node_open(struct inode *inode, struct file *file)
{
	/* the text can be longer than the default seq buffer, show() runs once */
	return single_open_size(file, proc_node_show, PDE_DATA(inode), PROC_TEXT_BUF_MAX + 64);
}

static const struct proc_ops proc_node_ops = {
	.proc_open	= proc_node_open,
	.proc_read	= seq_read,
	.proc_lseek	= seq_lseek,
	.proc_release	= single_release,
};

static int __init cvi_proc_proxy_init(void)
{
	char path[48];
	int i;

	for (i = 0; i < ARRAY_SIZE(g_nodes); i++) {
		snprintf(path, sizeof(path), PROC_DIR "/%s", g_nodes[i].name);
		g_nodes[i].entry = proc_create_data(path, 0444, NULL, &proc_node_ops, &g_nodes[i]);
		/* Create the proxy directory if it does not exist yet. */
		if (!g_nodes[i].entry && !g_dir_created && proc_mkdir(PROC_DIR, NULL)) {
			g_dir_created = true;
			g_nodes[i].entry = proc_create_data(path, 0444, NULL, &proc_node_ops, &g_nodes[i]);
		}
		if (!g_nodes[i].entry)
			pr_warn("cvi_proc_proxy: create %s fail\n", path);
	}

	return 0;
}

static void __exit cvi_proc_proxy_exit(void)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(g_nodes); i++)
		proc_remove(g_nodes[i].entry);
	if (g_dir_created)
		remove_proc_entry(PROC_DIR, NULL);
}

module_init(cvi_proc_proxy_init);
module_exit(cvi_proc_proxy_exit);

MODULE_DESCRIPTION("Show small-core proc info under /proc/soph on the big core");
MODULE_LICENSE("GPL");
