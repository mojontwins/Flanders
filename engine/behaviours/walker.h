/*
 * TOTETE behaviour: walker
 * Goes after the player on foot within X1..X2, SPEED pixels a frame,
 * standing on what is solid and on platforms, stopped by walls, falling
 * off edges (down to other floors; out of the room: back to the start).
 * Y2 not 0: it jumps, Y2 its strength (6: about 2 characters, 7: 3,
 * 8: 4), at a wall in its way or when the player is above it. Starts at
 * (X2, Y1).
 *
 * To use the player collision helpers (cm_row_or, cm_col_solid) it swaps
 * its position with the player: while em_walker runs, (_px, _py) is the
 * walker and (EN_X, EN_Y) the player.
 * EN_MY: rising, the pixels of the next frame (0: not rising); EN_CT: the
 * falling speed; EN_MX: 1 if a wall stopped it this frame.
 */
#ifndef BEH_WALKER_H
#define BEH_WALKER_H

#asm
	.ei_walker
		ld  a, (ix+EN_X2)
		ld  (ix+EN_X), a
		ld  (ix+EN_MY), 0           ; (the engine clears the rest)
		ret

	.em_walker
		call wk_swap
		call wk_body
	.wk_swap
		ld  hl, _px
		ld  a, (ix+EN_X)
		ld  c, (hl)
		ld  (hl), a
		ld  (ix+EN_X), c
		ld  hl, _py
		ld  a, (ix+EN_Y)
		ld  c, (hl)
		ld  (hl), a
		ld  (ix+EN_Y), c
		ret

	.wk_body
		ld  (ix+EN_MX), 0
		; across, towards the player
		ld  a, (ix+EN_X)
		ld  hl, _px
		sub (hl)
		jr  z, wkb_vert
		ld  de, $0201               ; right: column ahead +2, step +1
		ld  c, (ix+EN_X2)
		ld  l, 0
		jr  nc, wkb_go
		neg
		ld  de, $ffff               ; left: column ahead -1, step -1
		ld  c, (ix+EN_X1)
		ld  l, 2
	.wkb_go
		cp  2
		jr  c, wkb_vert
		ld  (ix+EN_FACE), l
		ld  b, (ix+EN_SP)
	.wkb_step
		ld  a, (_px)
		cp  c
		jr  z, wkb_vert             ; at X1 / X2
		and 7
		jr  nz, wkb_move
		ld  a, (_px)
		rrca
		rrca
		rrca
		and 31
		add a, d
		push bc
		push de
		ld  c, a
		call cm_col_solid
		pop de
		pop bc
		jr  nc, wkb_move
		inc (ix+EN_MX)              ; a wall
		jr  wkb_vert
	.wkb_move
		ld  a, (_px)
		add a, e
		ld  (_px), a
		djnz wkb_step

	.wkb_vert
		ld  a, (ix+EN_MY)
		or  a
		jr  z, wkb_down
		; rising: MY pixels up, unless a ceiling
		ld  b, a
	.wkb_up
		ld  a, (_py)
		and 7
		jr  nz, wkb_upgo
		ld  a, (_py)
		rrca
		rrca
		rrca
		and 31
		dec a
		push bc
		call cm_row_or
		pop bc
		dec e
		jr  z, wkb_upend            ; a solid cell above
	.wkb_upgo
		ld  hl, _py
		ld  a, (hl)
		or  a
		jr  z, wkb_upend
		dec (hl)
		djnz wkb_up
		dec (ix+EN_MY)
		ret
	.wkb_upend
		ld  (ix+EN_MY), 0
		ret

	.wkb_down
		call wk_floor
		jr  z, wkb_fall
	.wkb_stand
		ld  (ix+EN_CT), 0
		ld  a, (ix+EN_Y2)
		or  a
		ret z
		ld  c, a
		ld  a, (ix+EN_MX)           ; a wall stopped it
		or  a
		jr  nz, wkb_jump
		ld  a, (ix+EN_Y)            ; the player above, close across
		add a, 16
		ld  hl, _py
		cp  (hl)
		jr  z, wkb_close
		ret nc
	.wkb_close
		ld  a, (ix+EN_X)
		ld  hl, _px
		sub (hl)
		jr  nc, wkb_abs
		neg
	.wkb_abs
		cp  32
		ret nc
	.wkb_jump
		ld  (ix+EN_MY), c
		ret

	.wkb_fall
		ld  a, (ix+EN_CT)
		cp  4
		jr  nc, wkb_fv
		inc (ix+EN_CT)
	.wkb_fv
		ld  b, (ix+EN_CT)
	.wkb_fl
		ld  hl, _py
		ld  a, (hl)
		cp  160
		jr  nc, wkb_out
		inc (hl)
		call wk_floor
		jr  nz, wkb_stand           ; landed
		djnz wkb_fl
		ret
	.wkb_out                        ; out of the room: back to the start
		ld  a, (ix+EN_X2)
		ld  (_px), a
		ld  a, (ix+EN_Y1)
		ld  (_py), a
		ld  (ix+EN_CT), 0
		ret

	; NZ if it stands on something: on a row boundary, and the row under
	; its feet (_py + 16) has a solid or platform cell. Keeps B.
	.wk_floor
		ld  a, (_py)
		and 7
		jr  z, wkf_row
		xor a
		ret
	.wkf_row
		ld  a, (_py)
		rrca
		rrca
		rrca
		and 31
		add a, 2
		push bc
		call cm_row_or
		pop bc
		and 3
		ret
#endasm

#endif
