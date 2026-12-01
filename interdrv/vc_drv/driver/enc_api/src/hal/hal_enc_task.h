/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */


#ifndef __HAL_ENC_TASK__
#define __HAL_ENC_TASK__
#include "vc_cfg.h"
#include "vc_rc_cfg.h"
#include "vc_packet.h"

/*
 * Generic syntax data container
 * Holds variable-length syntax information
 */
struct Syntax {
	unsigned int number;  /* Number of syntax elements or size */
	void *data;           /* Pointer to syntax data buffer */
};

/*
 * HAL encoder task structure
 * Represents a single picture encoding task at HAL level
 * Contains configuration, output stream, and control information
 */
struct hal_enc_task_s {
	/* Task status and validation */
	unsigned int valid;                         /* Task valid flag (1=valid, 0=invalid) */

	/* Rate control and parameter configuration */
	struct enc_rc_task_s *rc_task;              /* Rate control task data channel */
	struct Syntax syntax;                       /* Current task protocol syntax information */
	struct Syntax hal_ret;                      /* HAL return/feedback syntax information */

	/* Output stream and buffer management */
	struct vc_packet_s *output;                 /* Encoded output stream buffer pointer */
	int header_length;                          /* Encoded header length (bytes) */
	int sei_length;                             /* Supplemental Enhancement Information (SEI) length (bytes) */
	int hw_length;                              /* Hardware output data length (bytes) */
	unsigned int length;                        /* Total encoded picture length (bytes) */

	/* Picture configuration and input data */
	struct enc_one_pic_cfg_s *frame;            /* Current picture configuration and input */
};

#endif /* __HAL_ENC_TASK__ */
