#include <linux/slab.h>
#include <linux/mm.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/compat.h>
#include <linux/uaccess.h>
#include <linux/clk.h>
#include <linux/version.h>
#include <linux/ctype.h>
#include <linux/cost_time.h>
#include <linux/arm-smccc.h>
#include <linux/clk-provider.h>
#include <linux/dma-mapping.h>
#include <linux/dma-map-ops.h>
#include <linux/of_reserved_mem.h>
#include <linux/io.h>

#include "rtos_cmdqu.h"

#define OPTEE_SMC_CALL_CV_C906 0x03000014

#define MAILBOX_FIELD 0x1900400
#define CA53_MAGIC_HEADER 0xA55ACA53 // master cpu is ca53
#define RTOS_MAGIC_HEADER CA53_MAGIC_HEADER

static phys_addr_t c906l_memory_region;
static size_t c906l_memory_region_size;

struct transfer_config_t {
	uint32_t conf_magic;
	uint32_t conf_size;  //conf_size exclude mcu_status & linux_status
	uint32_t isp_buffer_addr;
	uint32_t isp_buffer_size;
	uint32_t encode_img_addr;
	uint32_t encode_img_size;
	uint32_t encode_buf_addr;
	uint32_t encode_buf_size;
	uint8_t  dump_print_enable;
	uint8_t  dump_print_size_idx;
	uint16_t image_type;
	uint16_t checksum; // checksum exclude mcu_status & linux_status
	uint8_t  mcu_status;
	uint8_t  linux_status;
} __packed;
void init_comm_info(void)
{
	struct transfer_config_t *transfer_config = NULL;
	struct transfer_config_t transfer_config_s;
	unsigned char           *ptr      = (unsigned char *)&transfer_config_s;
	unsigned short           checksum = 0;
	int i = 0;

	transfer_config = ioremap(MAILBOX_FIELD, sizeof(struct transfer_config_t));
	transfer_config_s.conf_magic      = RTOS_MAGIC_HEADER;
	transfer_config_s.conf_size       = (uint32_t)((uintptr_t)&(transfer_config_s.checksum) - (uintptr_t)&(transfer_config_s.conf_magic));
	transfer_config_s.isp_buffer_addr = 0;
	transfer_config_s.isp_buffer_size = 0;
	transfer_config_s.encode_img_addr = 0;
	transfer_config_s.encode_img_size = 0;
	transfer_config_s.encode_buf_addr = 0;
	transfer_config_s.encode_buf_size = 0;
	transfer_config_s.dump_print_enable   = 0;
	transfer_config_s.dump_print_size_idx = 17;
	transfer_config_s.image_type          = 0;
	transfer_config_s.mcu_status          = 3;
	for (i = 0; i < transfer_config_s.conf_size; i++) {
		checksum += ptr[i];
	}

	transfer_config_s.checksum = checksum;
	memcpy_toio((void *)transfer_config, (void *)&transfer_config_s,
			   sizeof(struct transfer_config_t));

	iounmap(transfer_config);
}

static int bringup_c906l(unsigned long bootaddr)
{
	int ret;
    struct arm_smccc_res res = { 0 };
	struct clk *clk = clk_get_sys(NULL, "clk_efuse_clk");

	if (IS_ERR(clk)) {
		ret = PTR_ERR(clk);
		pr_err("Failed to get clk_efuse_clk: %d\n", ret);
		return ret;
	}

	//read sec reg to check if efuse is ready
	clk_prepare_enable(clk);
	arm_smccc_smc(OPTEE_SMC_CALL_CV_C906, bootaddr,
		      0, 0, 0, 0, 0, 0, &res);
	clk_disable_unprepare(clk);
	pr_info("Started from 0x%lx\n", bootaddr);
	return 0;
}


static int load_firmware_to_memory_region(void *vaddr, size_t size)
{
    int ret = 0;
    const char *fw_name = "/lib/firmware/rtos.bin";
	struct file *fp = NULL;
	loff_t pos = 0;
	struct inode *inode = NULL;
	size_t firmware_size;
	mm_segment_t old_fs;
	ssize_t read_bytes;

	/* 1. 打开固件文件 */
	fp = filp_open(fw_name, O_RDONLY, 0);
	if (IS_ERR(fp)) {
		ret = PTR_ERR(fp);
		pr_err("Failed to open firmware file %s: %d\n", fw_name, ret);
		return ret;
	}

	inode = fp->f_path.dentry->d_inode;
	firmware_size = inode->i_size;

	if (firmware_size > size) {
		ret = -EINVAL;
		pr_err("Firmware size %zu exceeds maximum allowed size %zu\n",
				firmware_size, size);
		goto close_file;
	}

	pr_info("Load firmware %s size %zu\n", fw_name, firmware_size);

	old_fs = get_fs();
	set_fs(KERNEL_DS);

	read_bytes = kernel_read(fp, vaddr, firmware_size, &pos);
	if (read_bytes != firmware_size) {
		ret = -EIO;
		pr_err("Failed to read firmware file %s: %d\n", fw_name, ret);
		goto restore_fs;
	}

	pr_info("Firmware loaded to ION memory successfully\n");
restore_fs:
	set_fs(old_fs);
close_file:
	filp_close(fp, NULL);

    return ret;
}

int cvitek_get_memory_region(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct reserved_mem *rmem;
	struct of_phandle_iterator it;

	of_phandle_iterator_init(&it, np, "memory-region", NULL, 0);
	while (of_phandle_iterator_next(&it) == 0) {
		rmem = of_reserved_mem_lookup(it.node);
		if (!rmem) {
			pr_err("unable to acquire memory-region\n");
			return -EINVAL;
		}
		/*  No need to map vdev buffer */
		pr_debug("Memory region: %s\n", it.node->name);
		pr_debug("Memory region base: %pa, size: %llx\n", &rmem->base, rmem->size);
		c906l_memory_region = rmem->base;
		c906l_memory_region_size = rmem->size;
		return 0;
	}
	pr_err("unable to find memory-region\n");
	return -EINVAL;
}

int enable_c906l_clk(void)
{
	int ret;
    struct clk *clk = clk_get_sys(NULL, "clk_rv1");

	if (IS_ERR(clk)) {
		ret = PTR_ERR(clk);
		pr_err("Failed to get clk_rv1: %d\n", ret);
		return ret;
	}
	if(!__clk_is_enabled(clk)) {
		ret = clk_prepare_enable(clk);
		if (ret) {
			pr_err("Failed to enable clk_rv1: %d\n", ret);
			return ret;
		}
	}
	pr_info("Enabled C906L clk.\n");
	return 0;
}
int disable_c906l_clk(void)
{
    int ret;
    struct clk *clk = clk_get_sys(NULL, "clk_rv1");

	if (IS_ERR(clk)) {
		ret = PTR_ERR(clk);
		pr_err("Failed to get clk_rv1: %d\n", ret);
		return ret;
	}

	if(__clk_is_enabled(clk))
		clk_disable_unprepare(clk);
	pr_info("Stopped C906L.\n");

	return 0;
}

int start_c906l(void)
{
	void *mem = NULL;
	int ret = 0;
	phys_addr_t c906l_bootaddr = c906l_memory_region;

	mem = memremap(c906l_memory_region, c906l_memory_region_size, MEMREMAP_WB);
	if (!mem) {
		pr_err("Failed to map memory region\n");
		return -EINVAL;
	}
	ret = load_firmware_to_memory_region(mem, c906l_memory_region_size);
	if(ret < 0) {
		pr_err("Failed to load firmware to memory region\n");
		return ret;
	}
	memunmap(mem);
	arch_sync_dma_for_device(c906l_memory_region, c906l_memory_region_size, DMA_TO_DEVICE);
	init_comm_info();
	enable_c906l_clk();
	return bringup_c906l(c906l_bootaddr);
}

int stop_c906l(void)
{
    int ret;

	ret = disable_c906l_clk();
	//并且加上复位
	return 0;
}

int is_alive_c906l(void)
{
    int ret;
	cmdqu_t cmdq;
	struct clk *clk = clk_get_sys(NULL, "clk_rv1");

	if (IS_ERR(clk)) {
		ret = PTR_ERR(clk);
		pr_err("Failed to get clk_rv1: %d\n", ret);
		return ret;
	}

	ret = __clk_is_enabled(clk);
	if (ret) {
		pr_info("C906L is alive.\n");
	} else {
		pr_info("C906L is not alive.\n");
	}
	cmdq.ip_id = IP_SYSTEM;
	cmdq.cmd_id = SYS_CMD_INFO_LINUX_INIT_DONE;
	cmdq.param_ptr = 0;
	cmdq.resv.mstime = 200;
#ifdef CONFIG_PM_SLEEP
	ret = rtos_cmdqu_send_wait(&cmdq, SYS_CMD_INFO_RTOS_INIT_DONE);
	if (ret)
		pr_err("SYS_CMD_INFO_LINUX_INIT_DONE fail\n");
	else
		pr_info("##### SYS_CMD_INFO_LINUX_INIT_DONE success #####\n");
#endif
	return ret;
}

EXPORT_SYMBOL(start_c906l);
EXPORT_SYMBOL(stop_c906l);
EXPORT_SYMBOL(is_alive_c906l);
