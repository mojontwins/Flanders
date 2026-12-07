/*
 * TOTETE behaviour: flood (tiles)
 * Not a sprite: the rows of (X1,Y1)-(X2,Y2) (characters) fill one by one,
 * every SPEED x 4 frames, with the tile FRAME in colour MODE, deadly: snot
 * coming down from Y1 to Y2, or lava rising (Y1 below Y2). It starts as
 * the room does, and stops at Y2.
 */
#ifndef BEH_FLOOD_H
#define BEH_FLOOD_H

#asm
	.ei_flood
		ld  (ix+EN_ON), 0
		ld  a, (ix+EN_Y1)
		ld  (ix+EN_Y), a                ; the next row
		ld  (ix+EN_MX), 0               ; 1: done
		jr  emf_wait

	.em_flood
		ld  a, (ix+EN_MX)
		or  a
		ret nz
		dec (ix+EN_CT)
		ret nz
		ld  a, (ix+EN_MODE)
		or  128
		ld  (_t_attr), a
		ld  a, (ix+EN_F)
		ld  (_t_tile), a
		ld  a, (ix+EN_Y)
		ld  (_t_row), a
		ld  a, (ix+EN_X1)
		ld  (_t_col), a
	.emf_col
		push ix
		call _put_tile
		pop ix
		ld  hl, _t_col
		ld  a, (hl)
		inc (hl)
		cp  (ix+EN_X2)
		jr  c, emf_col
	#ifdef SFX_FLOOD
		ld  a, SFX_FLOOD
		call sfx_a
	#endif
		ld  a, (ix+EN_Y)                ; done?
		cp  (ix+EN_Y2)
		jr  nz, emf_more
		ld  (ix+EN_MX), 1
		ret
	.emf_more
		jr  c, emf_down
		dec (ix+EN_Y)                   ; rising
		jr  emf_wait
	.emf_down
		inc (ix+EN_Y)
	.emf_wait
		ld  a, (ix+EN_SP)
		add a, a
		add a, a
		jr  nz, emf_ct
		inc a
	.emf_ct
		ld  (ix+EN_CT), a
		ret
#endasm

#endif
