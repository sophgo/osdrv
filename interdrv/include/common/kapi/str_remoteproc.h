#ifndef __STR_REMOTEPROC_H__
#define __STR_REMOTEPROC_H__

int enable_c906l_clk(void);
int disable_c906l_clk(void);

int stop_c906l(void);
int start_c906l(void);
int is_alive_c906l(void);

int cvitek_get_memory_region(struct platform_device *pdev);

#endif