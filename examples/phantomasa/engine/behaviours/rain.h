/*
 * TOTETE behaviour: rain
 * Something falls from row Y1 to Y2 (pixels) at SPEED pixels a frame, in
 * a column picked at random between X1 and X2 (a multiple of 8); then it
 * goes, waits a little and falls again somewhere else. RAIN (a script
 * value) counts how many have started to fall in the room. Harmful as any
 * baddie: in PLAYER HIT, OVERRIDE HIT + RESPAWN make it something to
 * catch (a bonus stage).
 */
#ifndef BEH_RAIN_H
#define BEH_RAIN_H

#asm
	.ei_rain                            ; (RESPAWN comes here too)
		ld  (ix+EN_ON), 0
		ld  (ix+EN_CT), 6
		ret

	.em_rain
		ld  a, (ix+EN_ON)
		or  a
		jr  z, emr_wait
		ld  a, (ix+EN_Y)
		add a, (ix+EN_SP)
		jr  c, emr_end
		cp  (ix+EN_Y2)
		jr  nc, emr_end
		ld  (ix+EN_Y), a
		ret
	.emr_end
		jp  ei_rain
	.emr_wait
		dec (ix+EN_CT)
		ret nz
		ld  a, (ix+EN_X2)               ; X1 + a random 0..X2-X1, by 8
		sub (ix+EN_X1)
		jr  nc, emr_range
		xor a
	.emr_range
		inc a
		ld  c, a
		call rnd_a
	.emr_mod
		cp  c
		jr  c, emr_x
		sub c
		jr  emr_mod
	.emr_x
		add a, (ix+EN_X1)
		and $F8
		ld  (ix+EN_X), a
		ld  a, (ix+EN_Y1)
		ld  (ix+EN_Y), a
		ld  (ix+EN_ON), 1
		ld  hl, _rain_n
		inc (hl)
		ret
#endasm

#endif
