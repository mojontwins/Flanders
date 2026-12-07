/*
 * PHANTOMASA - user.h
 * user_frame () runs every frame, after the baddies move and ON EVERY
 * FRAME, before the player moves:
 *   ENTER   pauses (ENTER again goes on), as in 1993
 *   M + T   the testers' skip: the player goes to the round's goal (a rain
 *           room: all its drops fall at once). In the C scenes, M + T wins
 *           the round being played (extern.h, fight.h)
 * skip_tab (cards.h, made by design/build.py): x, y of each room's goal.
 */

void user_frame (void) {
	#asm
			ld  a, 0xBF                 ; ENTER: a pause
			in  a, (0xFE)
			rra
			jr  c, uf_np
		.uf_p1
			call _any_key               ; let go...
			ld  a, l
			or  a
			jr  nz, uf_p1
		.uf_p2
			ld  a, 0xBF                 ; ...until ENTER again
			in  a, (0xFE)
			rra
			jr  c, uf_p2
		.uf_p3
			call _any_key
			ld  a, l
			or  a
			jr  nz, uf_p3
		.uf_np
			call _mt_held
			ld  a, l
			or  a
			ret z
			ld  a, (_room)              ; HL = skip_tab + room * 2
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _skip_tab
			add hl, de
			ld  a, (hl)
			or  a
			ret z                       ; (a scene)
			cp  255
			jr  nz, uf_goal
			ld  a, 99                   ; a rain room: all the drops fell
			ld  (_rain_n), a
			ret
		.uf_goal
			ld  (_px), a
			inc hl
			ld  a, (hl)
			ld  (_py), a
	#endasm
}
