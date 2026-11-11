#include "osal.h"
#include "ldc_debug.h"
#include "ldc_core.h"
#include "ldc_init.h"
#include "ldc.h"

static const char *const ldc_irq_name[LDC_DEV_MAX_CNT] = {"ldc0"};
static const char *const ldc_clk_name[LDC_DEV_MAX_CNT] = {"reg_clk_ldc_vip_en"};
static const char *const ldc_reg_name[] = {"ldc0"};

int ldc_init_resources(osal_platform_device *pdev, struct ldc_ctx *ctx)
{
	int i;
	void *reg_base;
	int irq_num;

	for (i = 0; i < 1; ++i) {
		reg_base = osal_devm_ioremap_resource_byname(pdev, ldc_reg_name[i]);
		if (!reg_base) {
			TRACE_LDC(DBG_ERR, "%s ioremap failed\n", ldc_reg_name[i]);
			return OSAL_ENODEV;
		}
		TRACE_LDC(DBG_INFO, "%s virt-addr(%px).\n", ldc_reg_name[i], reg_base);
	}
	ldc_set_base_addr(reg_base, 0);

	for (i = 0; i < LDC_DEV_MAX_CNT; ++i) {
		irq_num = osal_platform_get_irq_byname(pdev, ldc_irq_name[i]);
		if (irq_num < 0) {
			TRACE_LDC(DBG_ERR, "No IRQ resource for %s\n", ldc_irq_name[i]);
			return OSAL_ENODEV;
		}
		TRACE_LDC(DBG_INFO, "irq(%d) for %s\n", irq_num, ldc_irq_name[i]);
		ctx->core[i].irq_num = irq_num;
	}

	for (i = 0; i < LDC_DEV_MAX_CNT; ++i) {
		ctx->core[i].ldc_clk = osal_platform_get_clk_byname(pdev, ldc_clk_name[i]);
		if (ctx->core[i].ldc_clk == NULL)
			TRACE_LDC(DBG_ERR, "Cannot get source clk for ldc%d\n", i);
	}

	return 0;
}

void ldc_deinit_resources(osal_platform_device *pdev, struct ldc_ctx *ctx)
{
	int i;

	for (i = 0; i < LDC_DEV_MAX_CNT; ++i) {
		osal_platform_put_clk(pdev, ctx->core[i].ldc_clk);
		ctx->core[i].ldc_clk = NULL;
	}
	ldc_set_base_addr(NULL, 0);
}
