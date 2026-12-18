/*
 * TOTETE engine - enemies.h
 * The baddies of a room (map.txt): a record of EN_SIZE bytes each in en [],
 * which the assembly reads through IX. What each one does is its
 * behaviour, engine/behaviours/NAME.h (list.txt has them all); only those
 * map.txt uses are compiled: build/behaviours.h includes them and makes
 * the tables ei_jump (setting up), em_jump (moving) and en_kind (1 a
 * sprite, 2 it hurts, 4 the player can stand on it).
 *
 * Coordinates are pixels (the figure's top-left corner), except for the
 * tile behaviours (toggle: characters).
 *
 *   enemies_init    gp (the room's baddies)    en [] en_count p_plat
 *   enemies_move    en [], px py               en [] px py p_plat
 *   enemies_hit     en [], px py               hit en_t en_x en_y
 *   enemies_draw    en []                      sprites 1..MAX_ENEMIES
 *
 * The record (set from map.txt: T X1 Y1 X2 Y2 SPEED FRAME MODE):
 *   EN_T      the behaviour (its id in list.txt; 0 none)
 *   EN_X EN_Y where it is
 *   EN_X1 EN_Y1 EN_X2 EN_Y2 EN_SP  as map.txt says (each behaviour reads
 *             them its way)
 *   EN_F      its first frame (sprite_ftab); tiles: the tile
 *   EN_MODE   INK (+64 BRIGHT), +16 if the figure has mirrored frames
 *             (then EN_FACE 2 shows them), +32 it starts at X2, +128 at
 *             Y2 (a box or span drawn up or left: the build puts X1 X2,
 *             Y1 Y2 in order); tiles: the attribute
 *   EN_MX EN_MY EN_CT  the behaviour's own (speeds, a counter)
 *   EN_AN     the walking frame (0 / 1), set every frame
 *   EN_FACE   0 facing right, 2 facing left
 *   EN_ON     1 there, 0 not (hidden, harmless)
 */

#define EN_T            0
#define EN_X            1
#define EN_Y            2
#define EN_X1           3
#define EN_Y1           4
#define EN_X2           5
#define EN_Y2           6
#define EN_MX           7
#define EN_MY           8
#define EN_SP           9
#define EN_F            10
#define EN_MODE         11
#define EN_CT           12
#define EN_AN           13
#define EN_FACE         14
#define EN_ON           15
#define EN_SIZE         16

unsigned char en [MAX_ENEMIES * EN_SIZE];
unsigned char en_i;
unsigned char en_count;
unsigned char *en_hitp;                 /* the one that touched the player */
unsigned char rain_n;                   /* rain: how many have fallen (RAIN) */

/* ====================================================================== */
/* Random numbers: 16 bit xorshift. A = a random byte (uses HL).           */
/* ====================================================================== */

unsigned int rnd_seed = 0x5A3C;

unsigned char rnd (void) {
	#asm
		.rnd_a
			ld  hl, (_rnd_seed)
			ld  a, h
			rra
			ld  a, l
			rra
			xor h
			ld  h, a
			ld  a, l
			rra
			ld  a, h
			rra
			xor l
			ld  l, a
			xor h
			ld  h, a
			ld  (_rnd_seed), hl
			ld  l, a
			ld  h, 0
			ret
	#endasm
}

/* ====================================================================== */
/* For the behaviours                                                      */
/* ====================================================================== */

#asm
	.ei_ret
	.em_ret
		ret

	; A = SPEED, -SPEED or 0 as A >, < or = B
	.en_sgn
		cp  b
		jr  z, ens_zero
		ld  a, (ix+EN_SP)
		ret nc
		neg
		ret
	.ens_zero
		xor a
		ret

	; EN_X = a random column between X1 and X2, on a multiple of 8
	.en_column
		call rnd_a
		ld  b, a
		ld  a, (ix+EN_X2)
		sub (ix+EN_X1)
		jr  z, enc_x1
		ld  c, a
		ld  a, b
	.enc_mod
		cp  c
		jr  c, enc_ok
		sub c
		jr  enc_mod
	.enc_ok
		add a, (ix+EN_X1)
		and $F8
		ld  (ix+EN_X), a
		ret
	.enc_x1
		ld  a, (ix+EN_X1)
		ld  (ix+EN_X), a
		ret

	; EN_X += EN_MX between X1 and X2, turning at them; EN_FACE from the
	; way it goes. Z set if it turned.
	.en_walk_x
		ld  a, (ix+EN_X)
		add a, (ix+EN_MX)
		bit 7, (ix+EN_MX)
		jr  nz, enw_neg
		ld  (ix+EN_FACE), 0
		jr  c, enw_at2              ; past 255
		cp  (ix+EN_X2)
		jr  c, enw_set
	.enw_at2
		ld  a, (ix+EN_X2)
		jr  enw_turn
	.enw_neg
		ld  (ix+EN_FACE), 2
		jr  nc, enw_at1             ; below 0
		cp  (ix+EN_X1)
		jr  z, enw_at1
		jr  nc, enw_set
	.enw_at1
		ld  a, (ix+EN_X1)
	.enw_turn
		ld  (ix+EN_X), a
		ld  a, (ix+EN_MX)
		neg
		ld  (ix+EN_MX), a
		xor a
		ret
	.enw_set
		ld  (ix+EN_X), a
		or  1
		ret

	; the same for EN_Y, EN_MY, Y1 and Y2 (no facing)
	.en_walk_y
		ld  a, (ix+EN_Y)
		add a, (ix+EN_MY)
		bit 7, (ix+EN_MY)
		jr  nz, eny_neg
		jr  c, eny_at2
		cp  (ix+EN_Y2)
		jr  c, eny_set
	.eny_at2
		ld  a, (ix+EN_Y2)
		jr  eny_turn
	.eny_neg
		jr  nc, eny_at1
		cp  (ix+EN_Y1)
		jr  z, eny_at1
		jr  nc, eny_set
	.eny_at1
		ld  a, (ix+EN_Y1)
	.eny_turn
		ld  (ix+EN_Y), a
		ld  a, (ix+EN_MY)
		neg
		ld  (ix+EN_MY), a
		xor a
		ret
	.eny_set
		ld  (ix+EN_Y), a
		or  1
		ret
#endasm

#include "behaviours.h"

/* ====================================================================== */
/* Setting up a room's baddies (gp: count, then 8 bytes each)              */
/* ====================================================================== */

void enemies_init (void) {
	#asm
			xor a
			ld  (_rain_n), a
			ld  hl, _en                 ; clear them all
			ld  de, _en + 1
			ld  bc, MAX_ENEMIES * EN_SIZE - 1
			ld  (hl), 0
			ldir
			ld  a, 255
			ld  (_p_plat), a
			ld  hl, (_gp)
			ld  a, (hl)                 ; how many
			ld  (_en_count), a
			inc hl
			or  a
			ret z
			ld  b, a
			ld  ix, _en
		.ei_loop
			push bc
			ld  a, (hl)                 ; T X1 Y1 X2 Y2 SPEED FRAME MODE
			ld  (ix+EN_T), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_X1), a
			ld  (ix+EN_X), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_Y1), a
			ld  (ix+EN_Y), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_X2), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_Y2), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_SP), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_F), a
			inc hl
			ld  a, (hl)
			ld  (ix+EN_MODE), a
			inc hl
			push hl
	#ifdef EN_FLIP
			call en_start
	#endif
			ld  (ix+EN_ON), 1
			ld  a, (ix+EN_T)            ; its own setting up
			add a, a
			ld  e, a
			ld  d, 0
			ld  hl, ei_jump
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			ld  de, ei_next
			push de
			jp  (hl)
		.ei_next
			pop hl
			ld  de, EN_SIZE
			add ix, de
			pop bc
			djnz ei_loop
	#endasm
}

#ifdef EN_FLIP
/* where the baddie at IX starts: X2 / Y2 instead of X1 / Y1 (MODE +32,
   +128) */
void en_start_c (void) {
	#asm
		.en_start
			bit 5, (ix+EN_MODE)
			jr  z, es_y
			ld  a, (ix+EN_X2)
			ld  (ix+EN_X), a
		.es_y
			bit 7, (ix+EN_MODE)
			ret z
			ld  a, (ix+EN_Y2)
			ld  (ix+EN_Y), a
	#endasm
}
#endif

#ifdef USE_A_E6
/* RESPAWN (script): the baddie at IX back where it started, set up again */
void en_respawn_c (void) {
	#asm
		.en_respawn
			ld  a, (ix+EN_X1)
			ld  (ix+EN_X), a
			ld  a, (ix+EN_Y1)
			ld  (ix+EN_Y), a
	#ifdef EN_FLIP
			call en_start
	#endif
			ld  (ix+EN_ON), 1
			ld  (ix+EN_CT), 0
			ld  a, (ix+EN_T)
			add a, a
			ld  e, a
			ld  d, 0
			ld  hl, ei_jump
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			jp  (hl)
	#endasm
}
#endif

/* ====================================================================== */
/* Moving them, one frame                                                  */
/* ====================================================================== */

void enemies_move (void) {
	#asm
			ld  a, (_en_count)
			or  a
			ret z
			ld  b, a
			ld  ix, _en
			xor a
			ld  (_en_i), a
		.em_loop
			push bc
			ld  a, (_frame_ct)          ; walking animation: 4 frames each
			rrca
			rrca
			and 1
			ld  (ix+EN_AN), a
			ld  a, (ix+EN_T)
			add a, a
			ld  e, a
			ld  d, 0
			ld  hl, em_jump
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			ld  de, em_next
			push de
			jp  (hl)
		.em_next
			ld  de, EN_SIZE
			add ix, de
			ld  hl, _en_i
			inc (hl)
			pop bc
			djnz em_loop
	#ifdef USE_CARRY
			jp  em_plat
	#endif
	#endasm
}

#ifdef USE_CARRY
/* p_plat = the baddie the player stands on (one that carries; 255: none).
   Not while going up (a jump's arc: only once it comes down). Landing on
   one stops a fall or a jump. The behaviour moves the
   player with it (see platform.h). */
void enemies_plat (void) {
	#asm
		.em_plat
			ld  a, 255
			ld  (_p_plat), a
			ld  a, (_pstate)
			cp  P_RISE
			jr  nz, emp_go
			ld  a, (_pjt)               ; jumping: only once the arc goes
			or  a                       ; down (the step it took: 1..127)
			ret z
			dec a
			ld  e, a
			ld  d, 0
			ld  hl, (_ptab)
			add hl, de
			add hl, de
			ld  a, (hl)
			dec a
			cp  127
			ret nc
		.emp_go
			ld  a, (_en_count)
			or  a
			ret z
			ld  b, a
			ld  ix, _en
			ld  c, 0
		.emp_loop
			ld  a, (ix+EN_ON)
			or  a
			jr  z, emp_next
			ld  e, (ix+EN_T)
			ld  d, 0
			ld  hl, en_kind
			add hl, de
			bit 2, (hl)
			jr  z, emp_next
			ld  a, (_px)                ; across: px + 14 > X, px < X + 14
			add a, 14
			cp  (ix+EN_X)
			jr  c, emp_next
			jr  z, emp_next
			ld  a, (ix+EN_X)
			add a, 14
			ld  hl, _px
			cp  (hl)
			jr  c, emp_next
			jr  z, emp_next
			ld  a, (_py)                ; feet: py + 16 - Y in 0..7
			add a, 16
			sub (ix+EN_Y)
			cp  8
			jr  nc, emp_next
			ld  a, c
			ld  (_p_plat), a
			ld  a, (ix+EN_Y)
			sub 16
			ld  (_py), a
			ld  a, (_pstate)
			or  a
			ret z
			xor a                       ; landed on it (falling or jumping)
			ld  (_pstate), a
			ld  (_pvx), a
			ld  (_pfall), a
			ret
		.emp_next
			ld  de, EN_SIZE
			add ix, de
			inc c
			djnz emp_loop
	#endasm
}
#endif

/* ====================================================================== */
/* Touching them: hit = 1, and en_t en_x en_y the one touched (the first   */
/* that hurts)                                                             */
/* ====================================================================== */

void enemies_hit (void) {
	#asm
			ld  a, (_en_count)
			or  a
			ret z
			ld  b, a
			ld  ix, _en
		.eh_loop
			ld  a, (ix+EN_ON)
			or  a
			jr  z, eh_next
			ld  e, (ix+EN_T)
			ld  d, 0
			ld  hl, en_kind
			add hl, de
			bit 1, (hl)
			jr  z, eh_next
			; the player hit box (config.h PLAYER_HIT_X Y W H, from px py)
			; against the baddie one (BADDIE_HIT_X Y W H, from its x y):
			; they touch when 0 < (X + BX + BW) - (px + PX) < PW + BW, and
			; the same down (256 + ...: the numbers may go below 0)
			ld  l, (ix+EN_X)
			ld  h, 0
			ld  de, 256 + (BADDIE_HIT_X) + (BADDIE_HIT_W) - (PLAYER_HIT_X)
			call eh_axis
			ld  a, l
			cp  0 + (PLAYER_HIT_W) + (BADDIE_HIT_W)
			jr  nc, eh_next
			ld  l, (ix+EN_Y)
			ld  h, 0
			ld  de, 256 + (BADDIE_HIT_Y) + (BADDIE_HIT_H) - (PLAYER_HIT_Y)
			ld  a, (_py)
			call eh_axis2
			ld  a, l
			cp  0 + (PLAYER_HIT_H) + (BADDIE_HIT_H)
			jr  nc, eh_next
			ld  a, (ix+EN_T)
			ld  (_en_t), a
			ld  a, (ix+EN_X)
			ld  (_en_x), a
			ld  a, (ix+EN_Y)
			ld  (_en_y), a
			ld  (_en_hitp), ix
	#ifdef SC_EN_I
			ld  a, (_en_count)          ; en_i: which one (EN_I)
			sub b
			ld  (_en_i), a
	#endif
			ld  a, 1
			ld  (_hit), a
			ret
		.eh_next
			ld  de, EN_SIZE
			add ix, de
			djnz eh_loop
			ret
		.eh_axis                        ; HL = X + DE - px - 256; out (to
			ld  a, (_px)                ; eh_next, past the return) unless
		.eh_axis2                       ; 1-255 (A: py for down)
			add hl, de
			ld  e, a
			ld  d, 0
			and a
			sbc hl, de
			jr  c, eh_out
			ld  de, 256
			sbc hl, de                  ; (no carry here)
			jr  c, eh_out
			jr  z, eh_out
			ld  a, h
			or  a
			ret z
		.eh_out
			pop hl
			jr  eh_next
	#endasm
}

/* ====================================================================== */
/* Their sprites (1..): FRAME + the walking frame (+ 2 facing left, if the */
/* figure has mirrored frames)                                             */
/* ====================================================================== */

void enemies_draw (void) {
	#asm
			ld  a, 1
			ld  (_s_n), a
			ld  ix, _en
		.ed_loop
			ld  a, (ix+EN_ON)
			or  a
			jr  z, ed_hide
			ld  e, (ix+EN_T)
			ld  d, 0
			ld  hl, en_kind
			add hl, de
			bit 0, (hl)
			jr  z, ed_hide
			ld  a, (ix+EN_F)
			add a, (ix+EN_AN)
			bit 4, (ix+EN_MODE)
			jr  z, ed_set
			add a, (ix+EN_FACE)
		.ed_set
			ld  (_s_f), a
			ld  a, (ix+EN_X)
			ld  (_s_x), a
			ld  a, (ix+EN_Y)
			ld  (_s_y), a
			push ix
			call _spr_put
			pop ix
			jr  ed_next
		.ed_hide
			push ix
			call _spr_hide
			pop ix
		.ed_next
			ld  de, EN_SIZE
			add ix, de
			ld  hl, _s_n
			inc (hl)
			ld  a, (hl)
			cp  MAX_ENEMIES + 1
			jr  c, ed_loop
	#endasm
}

/* the baddies' sprite colours for this room: $80 + MODE's ink and BRIGHT */
void enemies_colour (void) {
	for (s_n = 1; s_n <= MAX_ENEMIES; ++ s_n) {
		gp = en + (s_n - 1) * EN_SIZE;
		s_c = 0x80 | (gp [EN_MODE] & 0x47);
		spr_colour ();
	}
}
