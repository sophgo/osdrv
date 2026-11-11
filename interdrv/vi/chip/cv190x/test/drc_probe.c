/* drc_probe.c — drive isp_tile_drc_update with sw_m1/sh_m1 from argv, dump
 * per-tile DRC fields for external diff against Excel gold.
 * Usage: ./drc_probe <sw_m1> <sh_m1>  (each = x-1, x 4-aligned & divides img dim) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vi_tile_ops.h"

int main(int argc, char **argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: %s sw_m1 sh_m1\n", argv[0]);
		return 2;
	}
	u32 sw = atoi(argv[1]), sh = atoi(argv[2]);
	struct tile_hw_param p;
	memset(&p, 0, sizeof(p));
	p.img_width = 1920; p.img_height = 1080;
	p.img_w_guard_band = 128; p.img_h_guard_band = 64;
	p.tile_num = 8; p.tile_height_base = 320;
	tile_hw_param_calc(&p);
	isp_tile_drc_update(&p, sw, sh);

	const char *names[] = {
		"fw","fh","sx","sy","tm_sx","tm_sy","tmw","tmh",
		"ratio_h","ratio_v","rcp_h","rcp_v","up_ofx","up_ofy",
		"poly_h_end","poly_w_end_L","poly_w_end_R","poly_w_str_R",
		"rdma_w_str","rdma_w_end","rdma_h_end",
		"crop_w_str","crop_w_end","ins_w_str","ins_w_end",
		"img_ys","img_ye","simg_ys","simg_ye",
		"vup","vdown","hup",
		"dn_ws","dn_we","dn_hs","dn_he","up_ws","up_we","up_hs","up_he",
		"pxl_nn","pxl_ne","pxl_en","pxl_ee",
		"wdma_off", "wdma_str", "wdma_len",
		"rdma_off", "rdma_str", "rdma_len",
		"poly_hs", "tm", "ins_hs", "ins_he", "crop_hs", "crop_he", "rdma_hs",
		"poly_en", "rdma_en", "crop_en", "insert_en", "sdn_en", "sup_en",
		"bayer_flip", "bayer", "bnum", "hdown"};
	int nn = sizeof(names)/sizeof(names[0]);
	for (int j = 0; j < nn; j++) {
		printf("%s", names[j]);
		for (u32 i = 0; i < 8; i++) {
			struct isp_drc_tile_cfg *c = &p.tile[i].drc;
			s32 v = 0;
			switch (j) {
			case 0: v = c->fimg_size.bits.fimg_w_m1; break;
			case 1: v = c->fimg_size.bits.fimg_h_m1; break;
			case 2: v = c->simg_num.bits.simg_x_num_m1; break;
			case 3: v = c->simg_num.bits.simg_y_num_m1; break;
			case 4: v = c->simg_num.bits.tm_simg_x_num_m1; break;
			case 5: v = c->simg_num.bits.tm_simg_y_num_m1; break;
			case 6: v = c->tile_full_image.bits.tm_fimg_w; break;
			case 7: v = c->tile_full_image.bits.tm_fimg_h; break;
			case 8: v = c->simg_size.bits.ratio_h; break;
			case 9: v = c->simg_size.bits.ratio_v; break;
			case 10: v = c->simg_size_rcp.bits.ratio_h_rcp; break;
			case 11: v = c->simg_size_rcp.bits.ratio_v_rcp; break;
			case 12: v = c->scale_up_offset.bits.scale_up_ofst_x; break;
			case 13: v = c->scale_up_offset.bits.scale_up_ofst_y; break;
			case 14: v = c->poly_crop_w.bits.poly_crop_h_end; break;
			case 15: v = c->poly_crop_w.bits.poly_crop_w_end; break;   /* left tile col */
			case 16: v = c->poly_crop_w.bits.poly_crop_w_end; break;   /* right tile col (same field) */
			case 17: v = c->poly_crop_w.bits.poly_crop_w_start; break;
			case 18: v = c->rdma_poly_crop.bits.rdma_poly_crop_w_start; break;
			case 19: v = c->rdma_poly_crop.bits.rdma_poly_crop_w_end; break;
			case 20: v = c->rdma_poly_crop.bits.rdma_poly_crop_h_end; break;
			case 21: v = c->out_crop_w.bits.crop_w_start; break;
			case 22: v = c->out_crop_w.bits.crop_w_end; break;
			case 23: v = c->src_insert_w.bits.insert_w_start; break;
			case 24: v = c->src_insert_w.bits.insert_w_end; break;
			case 25: v = c->img_y_start_end.bits.fimg_y_start; break;
			case 26: v = c->img_y_start_end.bits.fimg_y_end; break;
			case 27: v = c->simg_y_start_end.bits.simg_y_start; break;
			case 28: v = c->simg_y_start_end.bits.simg_y_end; break;
			case 29: v = c->addr_ofst_v_up.bits.addr_ofst_v_up; break;
			case 30: v = c->addr_ofst_v_down.bits.addr_ofst_v_down; break;
			case 31: v = c->addr_ofst_h_up.bits.addr_ofst_h_up; break;
			case 32: v = c->scale_dn_crop_w.bits.scale_dn_crop_w_start; break;
			case 33: v = c->scale_dn_crop_w.bits.scale_dn_crop_w_end; break;
			case 34: v = c->scale_dn_crop_h.bits.scale_dn_crop_h_start; break;
			case 35: v = c->scale_dn_crop_h.bits.scale_dn_crop_h_end; break;
			case 36: v = c->scale_up_crop_w.bits.scale_up_crop_w_start; break;
			case 37: v = c->scale_up_crop_w.bits.scale_up_crop_w_end; break;
			case 38: v = c->scale_up_crop_h.bits.scale_up_crop_h_start; break;
			case 39: v = c->scale_up_crop_h.bits.scale_up_crop_h_end; break;
			case 40: v = c->simg_pxl_rcp_00.bits.simg_pxl_num_rcp_yn_xn; break;
			case 41: v = c->simg_pxl_rcp_01.bits.simg_pxl_num_rcp_yn_xe; break;
			case 42: v = c->simg_pxl_rcp_10.bits.simg_pxl_num_rcp_ye_xn; break;
			case 43: v = c->simg_pxl_rcp_11.bits.simg_pxl_num_rcp_ye_xe; break;
			case 44: v = c->wdma.offset; break;
			case 45: v = c->wdma.stride; break;
			case 46: v = c->wdma.len; break;
			case 47: v = c->rdma.offset; break;
			case 48: v = c->rdma.stride; break;
			case 49: v = c->rdma.len; break;
			case 50:
				v = c->poly_crop_w.bits.poly_crop_h_start;
				break;
			case 51:
				v = c->tile_mode.bits.tm;
				break;
			case 52:
				v = c->src_insert_h.bits.insert_h_start;
				break;
			case 53:
				v = c->src_insert_h.bits.insert_h_end;
				break;
			case 54:
				v = c->out_crop_h.bits.crop_h_start;
				break;
			case 55:
				v = c->out_crop_h.bits.crop_h_end;
				break;
			case 56:
				v = c->rdma_poly_crop.bits.rdma_poly_crop_h_start;
				break;
			case 57:
				v = c->poly_crop_w.bits.poly_crop_en;
				break;
			case 58:
				v = c->rdma_poly_crop.bits.rdma_poly_crop_en;
				break;
			case 59:
				v = c->crop_en;
				break;
			case 60:
				v = c->insert_en;
				break;
			case 61:
				v = c->scale_dn_crop_en;
				break;
			case 62:
				v = c->scale_up_crop_en;
				break;
			case 63:
				v = c->bayer_flip;
				break;
			/* Excel 默认 B11(reg_img_bayerid)=1: flip 时取 bayerid_nxt=0 */
			case 64:
				v = c->bayer_flip ? 0 : 1;
				break;
			case 65:
				v = c->wdma.len;
				break;
			case 66:
				v = c->addr_ofst_h_down.bits.addr_ofst_h_down;
				break;
			}
			printf(",%d", v);
		}
		printf("\n");
	}
	return 0;
}
