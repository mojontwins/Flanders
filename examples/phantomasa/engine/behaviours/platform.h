/*
 * TOTETE behaviour: platform (harmless, carries)
 * Moves as linear does; the player can stand on it and it carries them.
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
		ld  a, (ix+EN_X)
		sub b
		ld  hl, _px
		add a, (hl)
		cp  241
		jr  c, emp_xok
		ld  a, (hl)                 ; not past the edges
	.emp_xok
		ld  (hl), a
		ld  a, (ix+EN_Y)
		sub 16
		ld  (_py), a
		ret
#endasm

#endif
