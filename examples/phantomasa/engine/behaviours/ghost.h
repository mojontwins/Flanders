/*
 * TOTETE behaviour: ghost
 * Shows up at a random column within X1..X2 on row Y1, facing the player,
 * for SPEED x 8 frames, then vanishes for as long.
 */
#ifndef BEH_GHOST_H
#define BEH_GHOST_H

#asm
	.ei_ghost
		ld  (ix+EN_ON), 0
		ld  (ix+EN_CT), 20
		ret

	.em_ghost
		dec (ix+EN_CT)
		ret nz
		ld  a, (ix+EN_SP)
		add a, a
		add a, a
		add a, a
		jr  nz, emg_ct
		inc a
	.emg_ct
		ld  (ix+EN_CT), a
		ld  a, (ix+EN_ON)
		xor 1
		ld  (ix+EN_ON), a
		ret z
		call en_column
		ld  a, (_px)
		cp  (ix+EN_X)
		ld  a, 2
		jr  c, emg_face
		xor a
	.emg_face
		ld  (ix+EN_FACE), a
		ret
#endasm

#endif
