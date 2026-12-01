#include "osal.h"
#include "vi_misc.h"
#include "vi_common.h"

#if defined(CONFIG_KERNEL_RTT)
#include "module/osal_gpio.h"
#elif defined(CONFIG_KERNEL_RHINO)
#include "module/osal_addr.h"
#include <drv/gpio.h>
#else
#include <linux/of_gpio.h>
#endif

static int gpio_base_idx[VI_MISC_GPIO_PORT_MAX] = {480, 448, 416, 384, 352};
static int gpio_invalid_idx[VI_MISC_GPIO_PORT_MAX] = {512, 480, 448, 416, 384};

static int _vi_misc_gpio_validate(int port, int pin)
{
	int gpio_idx = 0;

	if (port >= VI_MISC_GPIO_PORT_MAX || port < 0) {
		vi_pr(VI_ERR, "Invalid port(%d)\n", port);
		return -1;
	}

	gpio_idx = gpio_base_idx[port] + pin;
	if (gpio_idx >= gpio_invalid_idx[port]) {
		vi_pr(VI_ERR, "Invalid port(%d) pin(%d)\n", port, pin);
		return -1;
	}

	return gpio_idx;
}

#if defined(CONFIG_KERNEL_RTT)

int vi_misc_gpio_request(void **handle, int port, int pin, char *label)
{
	(void)label;

	if (_vi_misc_gpio_validate(port, pin) < 0)
		return -1;

	return osal_gpio_init(handle, port);
}

int vi_misc_gpio_dir(void **handle, int port, int pin, int dir, int value)
{
	return osal_gpio_dir(handle, 1 << pin, dir);
}

int vi_misc_gpio_set_value(void **handle, int port, int pin, int value)
{
	return osal_gpio_write(handle, 1 << pin, value);
}

int vi_misc_gpio_free(void **handle, int port, int pin)
{
	(void)port;
	(void)pin;

	osal_gpio_deinit(handle);

	return 0;
}

#elif defined(CONFIG_KERNEL_RHINO)

int vi_misc_gpio_request(void **handle, int port, int pin, char *label)
{
	int ret = 0;
	int gpio_idx = 0;
	csi_gpio_t *gpio_handle = NULL;

	if ((*handle)) {
		vi_pr(VI_DBG, "gpio have been request\n");
		return 0;
	}

	gpio_idx = _vi_misc_gpio_validate(port, pin);
	if (gpio_idx < 0)
		return -1;

	if (label == NULL) {
		vi_pr(VI_ERR, "Invalid label\n");
		return -1;
	}

	gpio_handle = (csi_gpio_t *)osal_kzalloc(sizeof(csi_gpio_t), OSAL_GFP_KERNEL);
	if (!gpio_handle) {
		vi_pr(VI_ERR, "Failed to alloc gpio handle\n");
		return -1;
	}

	ret = csi_gpio_init(gpio_handle, port);
	if (ret) {
		vi_pr(VI_ERR, "request for port(%d, %d) gpio_%d failed:%d\n", port, pin, gpio_idx, ret);
		osal_kfree(gpio_handle);
		return ret;
	}

	*handle = gpio_handle;

	return ret;
}

int vi_misc_gpio_dir(void **handle, int port, int pin, int dir, int value)
{
	int ret = 0;

	if (!(*handle)) {
		vi_pr(VI_ERR, "gpio need init before use\n");
		return 0;
	}

	ret = csi_gpio_dir(*handle, 1 << pin, dir);
	if (ret) {
		vi_pr(VI_ERR, "set port(%d, %d) dir failed:%d\n", port, pin, ret);
		return ret;
	}

	csi_gpio_write(*handle, 1 << pin, value);

	return ret;
}

int vi_misc_gpio_set_value(void **handle, int port, int pin, int value)
{
	if (!(*handle)) {
		vi_pr(VI_ERR, "gpio need init before use\n");
		return 0;
	}

	csi_gpio_write(*handle, 1 << pin, value);

	return 0;
}

int vi_misc_gpio_free(void **handle, int port, int pin)
{
	if (!(*handle)) {
		vi_pr(VI_ERR, "gpio need init before use\n");
		return 0;
	}

	csi_gpio_uninit(*handle);
	osal_kfree(*handle);
	*handle = NULL;

	return 0;
}

#else /* Linux */

int vi_misc_gpio_request(void **handle, int port, int pin, char *label)
{
	int ret = 0;
	int gpio_idx = 0;

	gpio_idx = _vi_misc_gpio_validate(port, pin);
	if (gpio_idx < 0)
		return -1;

	if (label == NULL) {
		vi_pr(VI_ERR, "Invalid label\n");
		return -1;
	}

	ret = gpio_request(gpio_idx, label);
	if (ret) {
		vi_pr(VI_ERR, "request for port(%d, %d) gpio_%d failed:%d\n", port, pin, gpio_idx, ret);
		return ret;
	}

	return ret;
}

int vi_misc_gpio_dir(void **handle, int port, int pin, int dir, int value)
{
	int gpio_idx = 0;

	gpio_idx = _vi_misc_gpio_validate(port, pin);
	if (gpio_idx < 0)
		return -1;

	if (dir)
		return gpio_direction_output(gpio_idx, value);
	else
		return gpio_direction_input(gpio_idx);
}

int vi_misc_gpio_set_value(void **handle, int port, int pin, int value)
{
	int gpio_idx = 0;

	gpio_idx = _vi_misc_gpio_validate(port, pin);
	if (gpio_idx < 0)
		return -1;

	gpio_set_value(gpio_idx, value);

	return 0;
}

int vi_misc_gpio_free(void **handle, int port, int pin)
{
	int gpio_idx = 0;

	gpio_idx = _vi_misc_gpio_validate(port, pin);
	if (gpio_idx < 0)
		return -1;

	gpio_free(gpio_idx);

	return 0;
}

#endif
