/*
 * TOTETE behaviour: chaser
 * Walks along row Y1, within X1..X2, towards the player, SPEED pixels a
 * step, a step every other frame. Starts at X2.
 */
#ifndef BEH_CHASER_H
#define BEH_CHASER_H

#asm
	.ei_chaser
		ld  a, (ix+EN_X2)
		ld  (ix+EN_X), a
		ret

	.em_chaser
		ld  a, (_frame_ct)
		and 1
		ret nz
		ld  a, (_px)
		sub (ix+EN_X)
		ret z
		jr  c, emc_left
		cp  2
		ret c
		ld  (ix+EN_FACE), 0
		ld  a, (ix+EN_X)
		add a, (ix+EN_SP)
		jr  c, emc_x2
		cp  (ix+EN_X2)
		jr  c, emc_set
	.emc_x2
		ld  a, (ix+EN_X2)
		jr  emc_set
	.emc_left
		cp  255
		ret nc
		ld  (ix+EN_FACE), 2
		ld  a, (ix+EN_X)
		sub (ix+EN_SP)
		jr  c, emc_x1
		cp  (ix+EN_X1)
		jr  nc, emc_set
	.emc_x1
		ld  a, (ix+EN_X1)
	.emc_set
		ld  (ix+EN_X), a
		ret
#endasm

#endif
