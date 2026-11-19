/*
 * TOTETE behaviour: random
 * Walks along row Y1 within X1..X2, SPEED pixels a frame, changing its
 * mind at random: left, right or standing, for 8-39 frames.
 */
#ifndef BEH_RANDOM_H
#define BEH_RANDOM_H

#asm
	.ei_random
		ret

	.em_random
		dec (ix+EN_CT)
		jp  p, emr_move
		call rnd_a
		and 31
		add a, 8
		ld  (ix+EN_CT), a
		call rnd_a
		and 3
		ld  c, 0
		jr  z, emr_set
		ld  c, (ix+EN_SP)
		cp  2
		jr  c, emr_set
		ld  a, c
		neg
		ld  c, a
	.emr_set
		ld  (ix+EN_MX), c
	.emr_move
		ld  a, (ix+EN_MX)
		or  a
		ret z
		jp  en_walk_x
#endasm

#endif
