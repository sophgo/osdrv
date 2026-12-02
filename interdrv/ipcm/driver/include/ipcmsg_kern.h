/*
 * In-kernel client API of the cvi_msg channel exported by cvi_ipcm.ko.
 */
#ifndef __IPCMSG_KERN_H__
#define __IPCMSG_KERN_H__

/* add + connect + run the service, returns service id (>= 0) or -1 */
int ipcmsg_kern_open(const char *pszServiceName);

void ipcmsg_kern_close(int s32Id, const char *pszServiceName);

/*
 * Send a request to the small core and wait for the response.
 * Returns 0 if a response arrived (its s32RetVal is in *ps32RetVal and its
 * body, at most u32RespMax bytes, is copied to pResp), -1 otherwise.
 */
int ipcmsg_kern_send_sync(int s32Id, unsigned int u32Module, unsigned int u32CMD,
		const void *pBody, unsigned int u32BodyLen,
		void *pResp, unsigned int u32RespMax, unsigned int *pu32RespLen,
		int *ps32RetVal, int s32TimeoutMs);

#endif
