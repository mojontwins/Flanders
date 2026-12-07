/*
 * TOTETE behaviour: platform (harmless, carries)
 * Moves as linear does; the player can stand on it and it carries them,
 * a pixel at a time, stopping at walls (and leaving it if it goes on).
 */
#ifndef BEH_PLATFORM_H
#define BEH_PLATFORM_H

#include "behaviours/linear.h"

#asm
	.ei_platform
		jp  ei_linear

	.em_platform
		ld  a, (ix+EN_X)
		push af
		call em_linear
		pop bc
		ld  a, (_p_plat)            ; the player on it moves with it
		ld  hl, _en_i
		cp  (hl)
		ret nz
		ld  a, (ix+EN_Y)
		sub 16
		ld  (_py), a
		ld  a, (ix+EN_X)
		sub b
		ret z
		push ix
		bit 7, a
		jr  nz, emp_l
		ld  b, a
	.emp_r
		push bc
		call step_right
		pop bc
		jr  c, emp_end
		djnz emp_r
		jr  emp_end
	.emp_l
		neg
		ld  b, a
	.emp_ll
		push bc
		call step_left
		pop bc
		jr  c, emp_end
		djnz emp_ll
	.emp_end
		pop ix
		ret
#endasm

#endif
