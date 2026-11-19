/*
 * TOTETE behaviour: toggle (tiles)
 * Not a sprite: the cells (X1,Y1)-(X2,Y2) (characters) switch every
 * SPEED x 8 frames between the tile FRAME in colour MODE (deadly) and
 * nothing.
 */
#ifndef BEH_TOGGLE_H
#define BEH_TOGGLE_H

#asm
	.ei_toggle
		ld  (ix+EN_ON), 0
		ld  (ix+EN_CT), 1           ; switches on at once
		ret

	.em_toggle
		dec (ix+EN_CT)
		ret nz
		ld  a, (ix+EN_SP)
		add a, a
		add a, a
		add a, a
		jr  nz, emt_ct
		inc a
	.emt_ct
		ld  (ix+EN_CT), a
		ld  a, (ix+EN_ON)
		xor 1
		ld  (ix+EN_ON), a
		ld  a, (ix+EN_MODE)         ; on: the tile, deadly (FLASH)
		or  128
		ld  (_t_attr), a
		ld  a, (ix+EN_F)
		ld  (_t_tile), a
		ld  a, (ix+EN_ON)
		or  a
		jr  nz, emt_draw
		ld  a, (ix+EN_MODE)         ; off: a blank cell, harmless
		and $3F
		ld  (_t_attr), a
		xor a
		ld  (_t_tile), a
	.emt_draw
		ld  a, (ix+EN_Y1)
		ld  (_t_row), a
	.emt_row
		ld  a, (ix+EN_X1)
		ld  (_t_col), a
	.emt_col
		push ix
		call _put_tile
		pop ix
		ld  hl, _t_col
		ld  a, (hl)
		inc (hl)
		cp  (ix+EN_X2)
		jr  c, emt_col
		ld  hl, _t_row
		ld  a, (hl)
		inc (hl)
		cp  (ix+EN_Y2)
		jr  c, emt_row
		ld  hl, _sfx_n
		ld  (hl), 9
		ret
#endasm

#endif
