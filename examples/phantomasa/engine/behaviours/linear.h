/*
 * TOTETE behaviour: linear
 * Back and forth between (X1,Y1) and (X2,Y2), SPEED pixels a frame on each
 * axis that moves.
 */
#ifndef BEH_LINEAR_H
#define BEH_LINEAR_H

#asm
	; the direction from 1 to 2 on each axis, then X1 <= X2 and Y1 <= Y2
	.ei_linear
		ld  a, (ix+EN_X2)
		ld  b, (ix+EN_X1)
		call en_sgn
		ld  (ix+EN_MX), a
		ld  a, (ix+EN_Y2)
		ld  b, (ix+EN_Y1)
		call en_sgn
		ld  (ix+EN_MY), a
		ld  a, (ix+EN_X1)
		ld  b, (ix+EN_X2)
		cp  b
		jr  c, eil_xok
		ld  (ix+EN_X1), b
		ld  (ix+EN_X2), a
	.eil_xok
		ld  a, (ix+EN_Y1)
		ld  b, (ix+EN_Y2)
		cp  b
		ret c
		ld  (ix+EN_Y1), b
		ld  (ix+EN_Y2), a
		ret

	.em_linear
		ld  a, (ix+EN_MX)
		or  a
		call nz, en_walk_x
		ld  a, (ix+EN_MY)
		or  a
		ret z
		jp  en_walk_y
#endasm

#endif
