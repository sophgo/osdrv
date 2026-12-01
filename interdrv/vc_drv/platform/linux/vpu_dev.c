#include <linux/slab.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/dma-mapping.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/of_device.h>
#include <linux/dma-buf.h>

#include <linux/poll.h>
#include <linux/io.h>
#include <linux/clk.h>
#include <linux/mm.h>
#include <stdarg.h>
#include <linux/seq_file.h>
#include <linux/of_address.h>
#include <generated/compile.h>

#include "osal.h"
#include "vpu_dev.h"
#include "vc_drv.h"
#include "vpu_manager.h"

extern unsigned int vpu_dev_debug;
module_param(vpu_dev_debug, uint, 0644);
MODULE_PARM_DESC(vpu_dev_debug, "debug control bit");

extern unsigned int venc_codec_debug;
module_param(venc_codec_debug, uint, 0644);
MODULE_PARM_DESC(venc_codec_debug, "codec control bit");

/* Keep the JPU (JPEG codec) device registration in lockstep with the
 * dispatcher-level switch: driver.mk defines JPU_ENABLE on the compile
 * line, and the same macro guards the jpege dispatch entries in
 * enc_ctx.c / venc.c.  Deriving BKE_JPU_ENABLE from it guarantees the
 * encoder software and the JPU hardware device are always registered
 * (or culled) together. */
#ifdef JPU_ENABLE
#define BKE_JPU_ENABLE
#endif

#define JPU_DRIVER_NAME         "jpu"
#define VENC_DRIVER_NAME		"vepu"

struct dev_info *g_vepu_io_info;
struct dev_info *g_jpu_io_info;
static struct device *g_venc_dev;
#if CONFIG_LOG
#define VC_DEV_LOG(fmt, args...)    \
	do {                                      \
		osal_printk("%s:%d: " fmt, __func__, __LINE__, ##args);  \
	} while (0)
#else
#define VC_DEV_LOG(fmt, args...) do {} while (0)
#endif
static const struct of_device_id vpu_venc_dt_match[] = {
	{
		.compatible = "cvitek,encoder-bke",
		.data = NULL,
	},
	{},
};

static void dev_venc_map_pld_es_dump(struct device *dev,
				      struct dev_info *io_info)
{
	struct device_node *node;
	struct resource res;
	void __iomem *virt;
	int index;

	if (!dev->of_node)
		return;

	index = of_property_match_string(dev->of_node, "memory-region-names",
					 "pld-es-dump");
	if (index < 0)
		return;

	node = of_parse_phandle(dev->of_node, "memory-region", index);
	if (!node) {
		dev_warn(dev, "PLD ES dump memory-region is invalid\n");
		return;
	}

	if (of_address_to_resource(node, 0, &res)) {
		dev_warn(dev, "PLD ES dump reserved memory has no valid reg\n");
		of_node_put(node);
		return;
	}
	of_node_put(node);

	/* This is a no-map RAM reservation.  Use the same explicit I/O mapping
	 * model as the fixed Coda common buffer instead of MEMREMAP_WB. */
	virt = devm_ioremap(dev, res.start, resource_size(&res));
	if (!virt) {
		dev_warn(dev, "PLD ES dump map failed phys=%pa end=%pa\n",
			 &res.start, &res.end);
		return;
	}

	io_info->pld_es_dump_virt = virt;
	io_info->pld_es_dump_phys = res.start;
	io_info->pld_es_dump_size = resource_size(&res);
	dev_info(dev, "PLD ES dump reserved phys=0x%llx size=0x%llx\n",
		 io_info->pld_es_dump_phys, io_info->pld_es_dump_size);
}

static void dev_venc_get_coda9_common(struct device *dev,
					     struct dev_info *io_info)
{
	struct device_node *node;
	struct resource res;
	int index;

	if (!dev->of_node)
		return;
	index = of_property_match_string(dev->of_node, "memory-region-names",
						 "coda9-common");
	if (index < 0)
		return;
	node = of_parse_phandle(dev->of_node, "memory-region", index);
	if (!node)
		return;
	if (of_address_to_resource(node, 0, &res)) {
		dev_warn(dev, "Coda9 common memory-region has no valid reg\n");
		of_node_put(node);
		return;
	}
	of_node_put(node);
	io_info->coda9_common_phys = res.start;
	io_info->coda9_common_size = resource_size(&res);
	dev_info(dev, "Coda9 common reserved phys=0x%llx size=0x%llx\n",
		 io_info->coda9_common_phys, io_info->coda9_common_size);
}

static int dev_venc_probe(osal_platform_device *pdev)
{
	int ret;
	struct device *dev = &((struct platform_device *)pdev->dev)->dev;
	struct dev_info *io_info = NULL;

	dev_info(dev, "probing start\n");
	io_info = devm_kzalloc(dev, sizeof(*io_info), GFP_KERNEL);
	if (!io_info)
		return -ENOMEM;
	osal_platform_set_drvdata(pdev, io_info);
	g_vepu_io_info = io_info;
	g_venc_dev = dev;
	if (dev->of_node == NULL) {
		ret = -ENODEV;
		goto failed;
	}
	dev_venc_map_pld_es_dump(dev, io_info);
	dev_venc_get_coda9_common(dev, io_info);

	io_info->vpu_irq = osal_platform_get_irq(pdev, 0);
	if (io_info->vpu_irq < 0) {
		dev_err(dev, "No interrupt resource found\n");
		ret = -ENODEV;
		goto failed;
	}

	io_info->reg_base = osal_devm_ioremap_resource_byname(pdev, "vepu");
	io_info->reg_top = osal_devm_ioremap_resource_byname(pdev, "vc_ctrl");
	io_info->sbm_reg_base = osal_devm_ioremap_resource_byname(pdev, "vc_sbm");
	io_info->mmu_reg_base = osal_devm_ioremap_resource_byname(pdev,
									 "vc_addr_remap");
	if (!io_info->reg_base || !io_info->reg_top || !io_info->sbm_reg_base ||
	    !io_info->mmu_reg_base) {
		dev_err(dev, "failed to map one or more VENC register resources\n");
		ret = -ENODEV;
		goto failed;
	}
	io_info->sbm_irq = osal_platform_get_irq_byname(pdev, "sbm_irq");
	io_info->keep_clocks_on = of_property_read_bool(dev->of_node,
						       "cvitek,keep-vpu-clocks-on");
	io_info->clk = osal_platform_get_clk_byname(pdev, "clk_vc_src0");

	if (!io_info->clk) {
		dev_err(dev, "can't get mandatory vepu clk clk_vc_src0\n");
		ret = -ENODEV;
		goto failed;
	}

	io_info->vpu_apb_clk = osal_platform_get_clk_byname(pdev, "clk_apb_h264c");
	if (!io_info->vpu_apb_clk) {
		dev_err(dev, "can't get mandatory vepu apb clk clk_apb_h264c\n");
		ret = -ENODEV;
		goto failed;
	}

	/* Shared domain clock (clk_axi_video_codec); listed by both codec
	 * nodes in DT, the CCF aggregates the enable count. */
	io_info->combo_axi_clk = osal_clk_get(dev, "clk_axi_video_codec");
	if (!io_info->combo_axi_clk)
		dev_info(dev, "can't get shared vepu bus clk clk_axi_video_codec\n");

	/* CODA9 core clock (clk_h264c), private to the venc node.  Optional:
	 * older DT may not list it - vc_clk_bundle_add() skips NULL and the
	 * CCF keeps CLK_IS_CRITICAL clocks enabled anyway. */
	io_info->h264c_clk = osal_clk_get(dev, "clk_h264c");
	if (!io_info->h264c_clk)
		dev_info(dev, "can't get vepu core clk clk_h264c\n");

	dev_info(dev, "venc resources irq=%d sbm_irq=%d clk=%p apb=%p\n",
		io_info->vpu_irq, io_info->sbm_irq, io_info->clk,
		io_info->vpu_apb_clk);

	if (io_info->sbm_irq < 0) {
		dev_err(dev, "No interrupt resource found\n");
		ret = -ENODEV;
		goto failed;
	}
	return 0;
failed:
	if (io_info) {
		if (io_info->h264c_clk) {
			osal_platform_put_clk(pdev, io_info->h264c_clk);
			io_info->h264c_clk = NULL;
		}
		if (io_info->vpu_apb_clk) {
			osal_platform_put_clk(pdev, io_info->vpu_apb_clk);
			io_info->vpu_apb_clk = NULL;
		}
		if (io_info->clk) {
			osal_platform_put_clk(pdev, io_info->clk);
			io_info->clk = NULL;
		}
		if (io_info->combo_axi_clk) {
			osal_clk_put(&pdev->dev, io_info->combo_axi_clk);
			io_info->combo_axi_clk = NULL;
		}
	}
	if (g_vepu_io_info == io_info)
		g_vepu_io_info = NULL;
	if (g_venc_dev == dev)
		g_venc_dev = NULL;
	osal_platform_set_drvdata(pdev, NULL);
	return ret;
}

static int dev_venc_remove(osal_platform_device *pdev)
{
	struct dev_info *io_info = osal_platform_get_drvdata(pdev);

	g_venc_dev = NULL;
	if (!io_info)
		return 0;

	if (io_info->h264c_clk)
		osal_platform_put_clk(pdev, io_info->h264c_clk);
	if (io_info->vpu_apb_clk)
		osal_platform_put_clk(pdev, io_info->vpu_apb_clk);
	if (io_info->clk)
		osal_platform_put_clk(pdev, io_info->clk);
	if (io_info->combo_axi_clk)
		osal_platform_put_clk(pdev, io_info->combo_axi_clk);

	if (g_vepu_io_info == io_info)
		g_vepu_io_info = NULL;
	osal_platform_set_drvdata(pdev, NULL);
	return 0;
}

static osal_platform_driver venc_driver = {
	.name = VENC_DRIVER_NAME,
	.probe = dev_venc_probe,
	.remove = dev_venc_remove,
	.of_match_table = "cvitek,encoder-bke",
};

void push_frame_to_fifo(int vd_chn)
{
	(void)vd_chn;
}

static int dev_jpu_probe(osal_platform_device *pdev)
{
	int ret;
	struct device *dev = &((struct platform_device *)pdev->dev)->dev;
	struct dev_info *io_info = NULL;

	dev_info(dev, "probing start\n");
	io_info = devm_kzalloc(dev, sizeof(*io_info), GFP_KERNEL);
	if (!io_info)
		return -ENOMEM;
	osal_platform_set_drvdata(pdev, io_info);
	g_jpu_io_info = io_info;
	io_info->reg_base = osal_devm_ioremap_resource_byname(pdev, "jpeg_ctrl");
	if (!io_info->reg_base) {
		ret = -ENODEV;
		goto failed;
	}
	io_info->vpu_irq = osal_platform_get_irq(pdev, 0);
	if (io_info->vpu_irq < 0) {
		dev_err(dev, "No interrupt resource found\n");
		ret = -ENODEV;
		goto failed;
	}

	io_info->clk = osal_platform_get_clk_byname(pdev, "clk_vc_src1");
	if (!io_info->clk)
		dev_info(dev, "can't get jpu clk\n");

	io_info->vpu_apb_clk = osal_platform_get_clk_byname(pdev, "clk_apb_jpeg");
	if (!io_info->vpu_apb_clk)
		dev_info(dev, "can't get jpu apb clk\n");

	/* Shared domain clocks (clk_axi_video_codec + clk_vc_src0): listed
	 * by this node too, so the CCF enable count aggregates them with the
	 * venc bundle.  Optional - chips where src0 is venc-private leave
	 * these NULL and the jpu bundle just has its own clocks. */
	io_info->combo_axi_clk = osal_clk_get(dev, "clk_axi_video_codec");
	if (!io_info->combo_axi_clk)
		dev_info(dev, "can't get jpu shared bus clk (optional)\n");
	io_info->shared_src0_clk = osal_clk_get(dev, "clk_vc_src0");
	if (!io_info->shared_src0_clk)
		dev_info(dev, "can't get jpu shared src0 clk (optional)\n");

	/* JPEG core gate (clk_jpeg).  Mandatory on cv190x: the JPEG register
	 * file sits behind this gate, so probe-time access hangs without it
	 * once the VC clocks are no longer CLK_IS_CRITICAL. */
	io_info->jpeg_clk = osal_platform_get_clk_byname(pdev, "clk_jpeg");
	if (!io_info->jpeg_clk) {
		dev_err(dev, "can't get jpu core clk clk_jpeg\n");
		ret = -ENODEV;
		goto failed;
	}

	dev_info(dev, "jpu reg mapped: virt-addr(%p).\n", io_info->reg_base);
	return 0;
failed:
	if (io_info->jpeg_clk)
		osal_platform_put_clk(pdev, io_info->jpeg_clk);
	if (io_info->vpu_apb_clk)
		osal_platform_put_clk(pdev, io_info->vpu_apb_clk);
	if (io_info->clk)
		osal_platform_put_clk(pdev, io_info->clk);
	g_jpu_io_info = NULL;
	osal_platform_set_drvdata(pdev, NULL);
	return ret;
}

static int dev_jpu_remove(osal_platform_device *pdev)
{
	struct dev_info *io_info = osal_platform_get_drvdata(pdev);

	if (io_info->combo_axi_clk)
		osal_platform_put_clk(pdev, io_info->combo_axi_clk);
	if (io_info->shared_src0_clk)
		osal_platform_put_clk(pdev, io_info->shared_src0_clk);
	if (io_info->jpeg_clk)
		osal_platform_put_clk(pdev, io_info->jpeg_clk);
	if (io_info->clk)
		osal_platform_put_clk(pdev, io_info->clk);
	
	if (g_jpu_io_info == io_info)
		g_jpu_io_info = NULL;
	osal_platform_set_drvdata(pdev, NULL);
	return 0;
}

static osal_platform_driver jpu_driver = {
	.name = JPU_DRIVER_NAME,
	.probe = dev_jpu_probe,
	.remove = dev_jpu_remove,
	.of_match_table = "cvitek,codec-jpeg",
};

int vpu_dev_register(osal_platform_device *pdev) {
	struct device *dev;
	int ret;

	if (!pdev) {
		pr_err("invalid param\n");
		return -EINVAL;
	}
	dev = &((struct platform_device *)pdev->dev)->dev;
	ret = osal_platform_driver_register(&venc_driver);
	if (ret) {
		dev_info(dev, "vepu register fail\n");
		return ret;
	}
	if (!g_vepu_io_info) {
		dev_err(dev, "vepu probe did not provide io info\n");
		osal_platform_driver_unregister(&venc_driver);
		return -ENODEV;
	}
#ifdef BKE_JPU_ENABLE
	dev_info(dev, "register jpeg driver\n");
	ret = osal_platform_driver_register(&jpu_driver);
	if (ret) {
		dev_info(dev, "jpu register fail\n");
		osal_platform_driver_unregister(&venc_driver);
		return ret;
	}
#endif
		/*
	 * Shared clocks (clk_axi_video_codec / clk_vc_src0) are declared by
	 * both codec nodes in DT and land in each dev_info via dev_venc_probe /
	 * dev_jpu_probe; the CCF enable count arbitrates the physical gate, so
	 * the manager no longer takes them as parameters.
	 */
	ret = vpu_manager_init(g_vepu_io_info, g_jpu_io_info);
	if (ret) {
		vpu_manager_remove();
#ifdef BKE_JPU_ENABLE
		osal_platform_driver_unregister(&jpu_driver);
#endif
		osal_platform_driver_unregister(&venc_driver);
	}

	return ret;
}

void vpu_dev_unregister(void)
{
	vpu_manager_remove();
	osal_platform_driver_unregister(&venc_driver);
#ifdef BKE_JPU_ENABLE
	osal_platform_driver_unregister(&jpu_driver);
#endif
}

void *phy_addr_vmap_ring_ptr(u64 phy_addr, u32 buf_size, uint32_t *map_ring)
{
	u64 end = 0, start = 0;
	int i =0;
	struct page **pages;
	int page_count;
	void *ptr = NULL;

	end = phy_addr + buf_size;
	start = phy_addr;
	end = round_up(end, PAGE_SIZE);

	if (phy_addr & 0xfff) {
		pr_err("alloc buf start is no 4k align");
		return NULL;
	}
	page_count = (((end - start) >> PAGE_SHIFT) + 1) * 2;
	pages = kmalloc_array(page_count, sizeof(*pages), GFP_KERNEL);
	if (!pages)
		return NULL;
	i = 0;
	while(start < end) {
		pages[i++] = phys_to_page(start);
		start += PAGE_SIZE;
	}
	start = phy_addr;
	while(start < end) {
		pages[i++]= phys_to_page(start);
		start += PAGE_SIZE;
	}
	ptr = vmap(pages, i, VM_MAP, PAGE_KERNEL);
	kfree(pages);
	*map_ring = 1;
	return ptr;
}

void phy_addr_vumap_ptr(void *ptr)
{
	vunmap(ptr);
}

int reg_write_relaxed(u32 val, u32 *reg)
{
	writel_relaxed(val, reg);
	return 0;
}

int reg_read_relaxed(u32 *reg)
{
	volatile unsigned int val;

	val =  readl_relaxed(reg);
	return val;
}

int reg_write(u32 val, u32 *reg)
{
	writel(val, reg);
	return 0;
}

int reg_read(u32 *reg)
{
	volatile unsigned int val;

	val =  readl(reg);
	return val;
}
void flush_reg(void)
{
	wmb();
}
void push_stream_to_fifo(int ve_chn)
{
	(void)ve_chn;
}

void push_err_ret_to_fifo(int ve_chn, int err_ret)
{
	(void)ve_chn;
	(void)err_ret;
}
int data_fifo_flush(int ve_chn)
{
	(void)ve_chn;
	return 0;
}

u8 *os_phys_to_virt_and_flush(u64 start_addr, u32 len) {
	void *vir_addr = phys_to_virt(start_addr);

	osal_dcache_region_inv(vir_addr, len);
	return vir_addr;
}

void vc_seq_puts(void *file, const char *s) {
	struct seq_file *m = (struct seq_file*)file;

	seq_puts(m, s);
}
void vc_seq_printf (void *file, const char *fmt, ...) {
	struct seq_file *m = file;
	va_list args;

	if (!file || !fmt)
		return;

	va_start(args, fmt);
	seq_vprintf(m, fmt, args);
	va_end(args);
}

char *get_ut_version(void)
{
	return UTS_VERSION;
}

char* vc_strcpy(char *dst, const char *src){
	return strcpy(dst, src);
}
