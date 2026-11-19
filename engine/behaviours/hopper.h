/*
 * TOTETE behaviour: hopper
 * Walks X1..X2 on row Y1, SPEED pixels a frame, hopping: Y2 pixels high
 * at most (24 if Y2 is 24 or more, else half that).
 */
#ifndef BEH_HOPPER_H
#define BEH_HOPPER_H

#asm
	.hop_tab
		defb 0, 6, 11, 15, 18, 20, 22, 23, 24, 23, 22, 20, 18, 15, 11, 6

	.ei_hopper
		ld  a, (ix+EN_SP)
		ld  (ix+EN_MX), a
		ret

	.em_hopper
		call en_walk_x
		ld  a, (ix+EN_CT)
		inc a
		and 15
		ld  (ix+EN_CT), a
		ld  e, a
		ld  d, 0
		ld  hl, hop_tab
		add hl, de
		ld  c, (hl)
		ld  a, (ix+EN_Y2)
		cp  24
		jr  nc, emh_full
		srl c
	.emh_full
		ld  a, (ix+EN_Y1)
		sub c
		ld  (ix+EN_Y), a
		ret
#endasm

#endif
