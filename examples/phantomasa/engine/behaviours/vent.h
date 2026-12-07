/*
 * TOTETE behaviour: vent
 * A puff (of gas, steam, smoke) out of a chimney or a pipe: it shows at
 * (X1,Y1), rises SPEED pixels a frame (swaying a pixel) up to Y2, goes,
 * waits X2 frames and comes out again. Y2 above Y1. Its two frames take
 * turns as it rises.
 */
#ifndef BEH_VENT_H
#define BEH_VENT_H

#asm
	.ei_vent
		ret

	; ON 0 while it waits (CT frames)
	.em_vent
		ld  a, (ix+EN_ON)
		or  a
		jr  z, emv_wait
		ld  a, (ix+EN_Y)
		sub (ix+EN_SP)
		jr  c, emv_top
		cp  (ix+EN_Y2)
		jr  c, emv_top
		jr  z, emv_top
		ld  (ix+EN_Y), a
		rrca                        ; swaying: X1 + (Y >> 3 & 1)
		rrca
		rrca
		and 1
		add a, (ix+EN_X1)
		ld  (ix+EN_X), a
		ret
	.emv_top
		ld  (ix+EN_ON), 0
		ld  a, (ix+EN_X2)
		or  a
		jr  nz, emv_w
		inc a
	.emv_w
		ld  (ix+EN_CT), a
		ret
	.emv_wait
		dec (ix+EN_CT)
		ret nz
		ld  (ix+EN_ON), 1
		ld  a, (ix+EN_Y1)
		ld  (ix+EN_Y), a
		ld  a, (ix+EN_X1)
		ld  (ix+EN_X), a
		ret
#endasm

#endif
