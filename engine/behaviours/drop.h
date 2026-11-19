/*
 * TOTETE behaviour: drop
 * Falls from (X1,Y1) to Y2, faster and faster, splashes (its second frame
 * for 8 frames), waits X2 frames and falls again. Give it a figure without
 * mirrored frames: the second one is the splash.
 */
#ifndef BEH_DROP_H
#define BEH_DROP_H

#asm
	.ei_drop
		ret

	; MX: 0 falling, 1 splashing; ON 0 while it waits
	.em_drop
		ld  (ix+EN_AN), 0
		ld  a, (ix+EN_ON)
		or  a
		jr  z, emd_wait
		ld  a, (ix+EN_MX)
		or  a
		jr  nz, emd_splash
		ld  a, (ix+EN_MY)
		cp  6
		jr  nc, emd_vmax
		inc (ix+EN_MY)
	.emd_vmax
		ld  a, (ix+EN_Y)
		add a, (ix+EN_MY)
		cp  (ix+EN_Y2)
		jr  c, emd_sety
		ld  a, (ix+EN_Y2)
		ld  (ix+EN_MX), 1
		ld  (ix+EN_CT), 8
		push af
		ld  a, SFX_DRIP
		call sfx_a
		pop af
	.emd_sety
		ld  (ix+EN_Y), a
		ret
	.emd_splash
		ld  (ix+EN_AN), 1
		dec (ix+EN_CT)
		ret nz
		ld  (ix+EN_ON), 0
		ld  a, (ix+EN_X2)
		or  a
		jr  nz, emd_w
		inc a
	.emd_w
		ld  (ix+EN_CT), a
		ret
	.emd_wait
		dec (ix+EN_CT)
		ret nz
		ld  (ix+EN_ON), 1
		ld  (ix+EN_MX), 0
		ld  (ix+EN_MY), 0
		ld  a, (ix+EN_Y1)
		ld  (ix+EN_Y), a
		ld  a, (ix+EN_X1)
		ld  (ix+EN_X), a
		ret
#endasm

#endif
