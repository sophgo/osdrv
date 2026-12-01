/* SPDX-License-Identifier: GPL-2.0 */
#ifndef CODA9_SBM_H
#define CODA9_SBM_H

int coda9_sbm_lock_hw(int chn, const char *reason);
void coda9_sbm_unlock_hw(int chn, const char *reason);

#endif /* CODA9_SBM_H */
