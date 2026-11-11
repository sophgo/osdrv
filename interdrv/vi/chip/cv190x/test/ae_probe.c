/* ae_probe.c — dump AE per-tile regs for nm_ox/oy/numx_m1/numy_m1 from argv. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vi_tile_ops.h"

int main(int argc, char **argv)
{
	if (argc != 5) {
		fprintf(stderr, "usage: %s ox oy numx_m1 numy_m1\n", argv[0]);
		return 2;
	}
	u32 ox = atoi(argv[1]), oy = atoi(argv[2]);
	u32 nx = atoi(argv[3]), ny = atoi(argv[4]);
	struct tile_hw_param p;
	memset(&p, 0, sizeof(p));
	p.img_width = 1920; p.img_height = 1080;
	p.img_w_guard_band = 128; p.img_h_guard_band = 64;
	p.tile_num = 8; p.tile_height_base = 320;
	tile_hw_param_calc(&p);
	isp_tile_ae_calc(&p, ox, oy, nx, ny);

	const char *names[] = {"imgw", "imgh", "tile_mode", "offsetx", "offsety",
			       "numx_m1", "numy_m1", "blk_w", "blk_h",
			       "blk_dma_offset", "wgt_dma_offset"};
	int nn = sizeof(names) / sizeof(names[0]);
	for (int j = 0; j < nn; j++) {
		printf("%s", names[j]);
		for (u32 i = 0; i < 8; i++) {
			struct isp_ae_tile_cfg *c = &p.tile[i].ae;
			u32 v = 0;
			switch (j) {
			case 0: v = c->imgw; break;
			case 1: v = c->imgh; break;
			case 2: v = c->tile_mode.raw; break;
			case 3: v = c->offsetx.raw; break;
			case 4: v = c->offsety.raw; break;
			case 5: v = c->numx_m1.raw; break;
			case 6: v = c->numy_m1.raw; break;
			case 7: v = c->blk_w.raw; break;
			case 8: v = c->blk_h.raw; break;
			case 9:
				v = c->blk_dma.offset;
				break;
			case 10:
				v = c->wgt_dma.offset;
				break;
			}
			printf(",%u", v);
		}
		printf("\n");
	}
	return 0;
}
