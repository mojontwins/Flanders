/*
 * TOTETE behaviour: item
 * Stands at (X1,Y1), its two frames taking turns: a thing to take, a goal,
 * someone to reach. It is not harmless: touching it runs PLAYER HIT with
 * EN_T = 14, and the script says what happens (OVERRIDE HIT, then take it,
 * win...). X2: a flag of the script; while that flag isn't 0 the item is
 * gone (set the flag when it is taken: it goes at once and doesn't come
 * back). X2 255: always there.
 */
#ifndef BEH_ITEM_H
#define BEH_ITEM_H

#ifndef MAX_FLAGS
	#define MAX_FLAGS 32                /* as script.h */
#endif

#asm
	; ON = 0 while flag X2 is not 0
	.ei_item
	.em_item
#ifdef USE_SCRIPT
		ld  a, (ix+EN_X2)
		cp  MAX_FLAGS
		ret nc
		ld  e, a
		ld  d, 0
		ld  hl, _flags
		add hl, de
		ld  a, (hl)
		or  a
		ret z
		ld  (ix+EN_ON), 0
#endif
		ret
#endasm

#endif
