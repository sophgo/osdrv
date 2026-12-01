#include "osal.h"
#include "defines.h"
#include "sys_uapi.h"
#include "sys_common.h"
#include "sys_debug.h"

/* register bank */
#define RTC_ST_ON_REASON 0xF8
#define GP_REG3_OFFSET 0x8C

/* TOP chip_version register fields */
#define TOP_CHIP_VERSION_MASK 0xFFFF

/* RTC_ST_ON_REASON fields (RTC register manual, base 0x05026000) */
#define RTC_ON_REASON_STATE_MASK 0xF
#define RTC_ON_REASON_STATE_SUSP 0x9
#define RTC_ON_REASON_STATE_PWR_CYC_OR_WARM 0x3
#define RTC_ON_REASON_INPUT_SHIFT 16
#define RTC_ON_REASON_INPUT_WDT (1 << 11)   /* REQ_WDG_RST */
#define RTC_ON_REASON_INPUT_WARM_RST (1 << 10) /* REQ_WARM_RST */

static uintptr_t top_base, rtc_base;

unsigned int sys_comm_read_chip_id(void)
{
	unsigned int chip_id = osal_io_read(top_base + GP_REG3_OFFSET);

	TRACE_SYS(DBG_DEBUG, "chip_id=0x%x\n", chip_id);

	switch (chip_id) {
	case 0x1900B:
		return E_CHIPID_CV1900B;
	case 0x1901C:
		return E_CHIPID_CV1901C;
	case 0x1904B:
		return E_CHIPID_CV1904G;
	default:
		return E_CHIPID_UNKOWN;
	}
}
osal_module_export(sys_comm_read_chip_id);

unsigned int sys_comm_read_chip_version(void)
{
	unsigned int chip_version = 0;

	/* [15:0]=chip_version, [31:16]=chip_id: only the low field is the version */
	chip_version = osal_io_read(top_base) & TOP_CHIP_VERSION_MASK;

	TRACE_SYS(DBG_DEBUG, "chip_version=0x%x\n", chip_version);

	switch (chip_version) {
	case 0x0:
		return E_CHIPVERSION_U01;
	default:
		return E_CHIPVERSION_U02;
	}
}
osal_module_export(sys_comm_read_chip_version);

unsigned int sys_comm_read_chip_pwr_on_reason(void)
{
	unsigned int reason = 0;
	unsigned int state, input;

	reason = osal_io_read(rtc_base + RTC_ST_ON_REASON);

	TRACE_SYS(DBG_DEBUG, "pwr on reason = 0x%x\n", reason);

	state = reason & RTC_ON_REASON_STATE_MASK;
	input = reason >> RTC_ON_REASON_INPUT_SHIFT;

	/* Decode by RTC fields; keep the legacy default of COLD for anything
	 * not positively identified (e.g. REQ_PWR_CYC).
	 */
	if (state == RTC_ON_REASON_STATE_SUSP)
		return E_CHIP_PWR_ON_SUSPEND;
	if (state == RTC_ON_REASON_STATE_PWR_CYC_OR_WARM) {
		if (input & RTC_ON_REASON_INPUT_WDT)
			return E_CHIP_PWR_ON_WDT;
		if (input & RTC_ON_REASON_INPUT_WARM_RST)
			return E_CHIP_PWR_ON_WARM_RST;
	}
	return E_CHIP_PWR_ON_COLDBOOT;
}
osal_module_export(sys_comm_read_chip_pwr_on_reason);

int sys_comm_set_base_addr(void *top, void *rtc)
{
	top_base = (uintptr_t)top;
	rtc_base = (uintptr_t)rtc;
	if (!top_base || !rtc_base) {
		TRACE_SYS(DBG_WARN, "CVITEK SYS base address cleared\n");
		return 0;
	}

	TRACE_SYS(DBG_WARN, "CVITEK CHIP ID = %d\n", sys_comm_read_chip_id());

	return 0;
}

