/*
 * Compatibility stub for coda988's cvi_vc_getopt.h.
 * The original provided user-space getopt functionality, which is not
 * needed in kernel module mode. We provide empty/no-op equivalents.
 */
#ifndef __CVI_VC_GET_OPTION_H__
#define __CVI_VC_GET_OPTION_H__

#include "vdi_osal.h"

/* In kernel mode, getopt is not used. Provide stub definitions. */
struct option {
	const char *name;
	int has_arg;
	int *flag;
	int val;
};

static inline int getopt_long(int argc, char **argv, const char *options,
		const struct option *long_options, int *opt_index)
{
	return -1;
}

static inline char *cvi_strtok_r(char *s, const char *delim, char **save_ptr)
{
	return NULL;
}

static inline char *cvi_strtok(char *str, const char *delim)
{
	return NULL;
}

static inline void getopt_init(void)
{
}

/* atoi is provided by stdlib.h on AliOS, only define it on Linux kernel mode.
 * On AliOS, stdlib.h declares: int atoi(const char *__nptr); */
#ifndef PLATFORM_ALIOS
static inline int atoi(const char *str)
{
	return 0;
}
#endif

static inline int cvi_isdigit(int c)
{
	return (c >= '0' && c <= '9');
}

#endif /* __CVI_VC_GET_OPTION_H__ */
