/*
 * TOTETE behaviour: bouncer
 * Bounces diagonally inside the box (X1,Y1)-(X2,Y2), SPEED pixels a frame.
 */
#ifndef BEH_BOUNCER_H
#define BEH_BOUNCER_H

#asm
	.ei_bouncer
		ld  a, (ix+EN_SP)
		ld  (ix+EN_MX), a
		ld  (ix+EN_MY), a
		ret

	.em_bouncer
		call en_walk_x
		jp  en_walk_y
#endasm

#endif
