/*
 * TOTETE behaviour: faller
 * Falls from the sky at a random column within X1..X2 (from Y1 to Y2),
 * then walks there at random (as random does, SPEED pixels a frame).
 */
#ifndef BEH_FALLER_H
#define BEH_FALLER_H

#include "behaviours/random.h"

#asm
	.ei_faller
		jp  en_column

	; MY = the falling speed, 255 once down
	.em_faller
		ld  a, (ix+EN_MY)
		cp  255
		jp  z, em_random
		inc a
		cp  7
		jr  c, emf_v
		ld  a, 6
	.emf_v
		ld  (ix+EN_MY), a
		add a, (ix+EN_Y)
		cp  (ix+EN_Y2)
		jr  c, emf_sety
		ld  a, (ix+EN_Y2)
		ld  (ix+EN_MY), 255
		ld  (ix+EN_CT), 0
	.emf_sety
		ld  (ix+EN_Y), a
		ret
#endasm

#endif
