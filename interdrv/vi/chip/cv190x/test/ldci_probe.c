/* ldci_probe.c — drive isp_tile_ldci_update with params from argv, dump per-tile
 * fields as CSV-ish rows for external diff against Excel gold.
 *
 * Usage: ./ldci_probe <bnh> <bnv> <hist> <align> <rx> <ry> <rw> <rh>
 * Output: one line "field,t0,t1,...,t7" per field (roi_w may be negative). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vi_tile_ops.h"

int main(int argc, char **argv)
{
	if (argc != 9) {
		fprintf(stderr, "usage: %s bnh bnv hist align rx ry rw rh\n", argv[0]);
		return 2;
	}
	u32 bnh = atoi(argv[1]), bnv = atoi(argv[2]), hist = atoi(argv[3]);
	u32 align = atoi(argv[4]), rx = atoi(argv[5]), ry = atoi(argv[6]);
	u32 rw = atoi(argv[7]), rh = atoi(argv[8]);

	struct tile_hw_param p;
	memset(&p, 0, sizeof(p));
	p.img_width = 1920; p.img_height = 1080;
	p.img_w_guard_band = 128; p.img_h_guard_band = 64;
	p.tile_num = 8; p.tile_height_base = 320;
	tile_hw_param_calc(&p);
	isp_tile_top_calc(&p);
	isp_tile_ldci_update(&p, bnh, bnv, hist, align, rx, ry, rw, rh);

	printf("blk_w,%u\nblk_h,%u\n", p.global.ldci_blk_w, p.global.ldci_blk_h);
	const char *names[] = {"bnh","bnh_bm","bnh_full","crop_wstr","roi_off",
		"roi_x","roi_y","roi_w","roi_h","hist","1stpix","lmap","rdma",
		"saxy","upnp","bnv","bnv_bm","bnv_full","top_lgb","top_rgb",
		"top_upgb","top_dngb"};
	int nn = sizeof(names)/sizeof(names[0]);
	for (int j = 0; j < nn; j++) {
		printf("%s", names[j]);
		for (u32 i = 0; i < 8; i++) {
			struct isp_ldci_tile_cfg *c = &p.tile[i].ldci;
			struct isp_top_tile_cfg *t = &p.tile[i].top;
			s32 v = 0;
			switch (j) {
			case 0: v = c->blk_num.bits.ldci_blk_num_h; break;
			case 1: v = c->blk_num.bits.ldci_blk_num_h_blkmean; break;
			case 2: v = c->blk_num.bits.ldci_blk_num_h_fullimage; break;
			case 3: v = c->crop_w.bits.ldci_crop_w_str; break;
			case 4: v = c->roi_ctl.bits.dci_roi_en_one_tile_off; break;
			case 5: v = c->roi_axis_0.bits.dci_roi_start_x; break;
			case 6: v = c->roi_axis_0.bits.dci_roi_start_y; break;
			case 7:
				v = (s32)c->roi_axis_1.bits.dci_roi_width;
				if (v & 0x1000)
					v -= 0x2000;	/* 13-bit signed */
				break;
			case 8: v = c->roi_axis_1.bits.dci_roi_height; break;
			case 9: v = c->roi_ctl.bits.dci_histsample_step; break;
			case 10: v = c->first_pix_step; break;
			case 11: v = c->lmap_wdma.offset; break;
			case 12: v = c->rdma.offset; break;
			case 13: v = c->down_restrict.bits.ldci_starting_axis_y; break;
			case 14: v = c->down_restrict.bits.ldci_up_no_padding_blk; break;
			case 15: v = c->blk_num.bits.ldci_blk_num_v; break;
			case 16: v = c->blk_num_v_blkmean; break;
			case 17: v = (s32)bnv; break;	/* v_fullimage = input */
			case 18: v = t->yuv_ldci_lr.bits.ldci_left_guard_band; break;
			case 19: v = t->yuv_ldci_lr.bits.ldci_right_guard_band; break;
			case 20: v = t->yuv_gb.bits.ldci_up_guard_band; break;
			case 21: v = t->yuv_gb.bits.ldci_down_guard_band; break;
			}
			printf(",%d", v);
		}
		printf("\n");
	}
	return 0;
}
