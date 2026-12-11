/*
 * PHANTOMASA - fight.h
 * The last stage: Phantomasa against Phantomas, best of three, in the
 * arena of 1993 (lines 2850-2950). Both are drawn with tiles, 3 x 5 a
 * frame (fighters.h, from JLCG's design/fighters_jlcg.png); Phantomas
 * follows the rules of design/ai.txt (ai.h).
 *
 * O P walk, Q jump, A crouch, SPACE (or M) punches; crouched it is a low
 * punch, in the air a flying kick. A punch hits standing and jumping and
 * misses crouched; a low punch hits standing and crouched and misses a
 * jump; a flying kick hits standing and crouched. Nobody gets past the
 * other: a jump over him bounces back, hard. Hurt, a fighter blinks red;
 * knocked out, he stays down, crouched, in red.
 *
 * Everything moves a tick every 2 frames. Each fighter is a record (F0
 * Phantomasa, F1 Phantomas); the one moving is copied to C and the other
 * to O, and the moves are assembly on those fixed addresses (sccz80's C
 * for this came out four times longer). Columns: Phantomasa's left
 * column is always 4 or more left of his (3 for one tick in a jump over
 * him, which bounces back). She faces right, he left, always.
 *
 * A turn: an intent (f_in: f_keys for her, f_brain for him), then f_step
 * moves C by it, the same rules for both. The whole design, with the
 * timings, the hit rules and the AI: design/FIGHT.md.
 */

#include "fighters.h"
#include "ai.h"

#define FS_STAND  0
#define FS_WALK   1
#define FS_PUNCH  2
#define FS_CROUCH 3
#define FS_CKICK  4
#define FS_JUMP   5
#define FS_HURT   7
#define FS_KO     8
#define F_GROUND  13

/* a fighter's record */
#define FN 14
#define c_x  C [0]                      /* left column                   */
#define c_y  C [1]                      /* top row                       */
#define c_s  C [2]                      /* state FS_*                    */
#define c_t  C [3]                      /* its timer                     */
#define c_e  C [4]                      /* energy (10)                   */
#define c_jt C [5]                      /* the jump: its tick            */
#define c_jd C [6]                      /* across: 1, 255 or 0           */
#define c_ak C [7]                      /* kicking in the air            */
#define c_hd C [8]                      /* this attack has hit           */
#define c_dx C [9]                      /* where it is drawn, and the    */
#define c_dy C [10]                     /* frame (255 none, 254 to draw) */
#define c_df C [11]
#define c_wk C [12]                     /* the walk                      */
#define c_fw C [13]                     /* forward: 1 or 255             */
#define o_y  O [1]
#define o_s  O [2]
#define o_e  O [4]
#define o_ak O [7]

unsigned char F0 [FN], F1 [FN], C [FN], O [FN];
unsigned char fi, f_tick, f_round, f_pw, f_cw, f_old, f_in, f_dir, f_dist, f_dmg;
unsigned char ai_wait, ai_act, ai_t;
unsigned int ek_m;
unsigned char f_jdy [] = { 255, 255, 255, 0, 0, 1, 1, 1 };
unsigned char *f_name0 = "PHANTOMASA";
unsigned char *f_name1 = "PHANTOMAS";
unsigned char *f_grr = "GRR- VEO QUE HAS LLEGADO";
unsigned char *f_digna = "[VENDERE CARA MI DIGNIDAD!";
unsigned char *f_gana0 = "GANA PHANTOMASA";
unsigned char *f_gana1 = "GANA PHANTOMAS";
unsigned char *f_roundw = "ROUND";
unsigned char *f_blank = "                          ";

#define FI_LEFT   1
#define FI_RIGHT  2
#define FI_JUMP   4
#define FI_DOWN   8
#define FI_HIT    16

/* fighter fi into C, the other into O; and back */
void f_load (void) {
	#asm
			ld  a, (_fi)
			or  a
			ld  hl, _F0
			ld  de, _F1
			jr  z, fl_go
			ex  de, hl
		.fl_go
			push de
			ld  de, _C
			ld  bc, FN
			ldir
			pop hl
			ld  de, _O
			ld  bc, FN
			ldir
	#endasm
}

void f_save (void) {
	#asm
			ld  a, (_fi)
			or  a
			ld  hl, _F0
			ld  de, _F1
			jr  z, fs_go
			ex  de, hl
		.fs_go
			push de
			ex  de, hl
			ld  hl, _C
			ld  bc, FN
			ldir
			pop de
			ld  hl, _O
			ld  bc, FN
			ldir
	#endasm
}

/* fixed addresses of the records' fields, for the assembly */
#define CX  _C+0
#define CY  _C+1
#define CS  _C+2
#define CT  _C+3
#define CJT _C+5
#define CJD _C+6
#define CAK _C+7
#define CHD _C+8
#define CDX _C+9
#define CDY _C+10
#define CDF _C+11
#define CWK _C+12
#define CFW _C+13
#define OX  _O+0
#define OY  _O+1
#define OS  _O+2
#define OT  _O+3
#define OE  _O+4
#define OAK _O+7

/* the moves, in assembly:
     fgap     f_dist = his column - hers
     fcan     A = a direction (1, 255): carry if C can't go that way
     fattack  A = 1 punch, 2 low punch, 3 flying kick: does C hit O?
     fframe   A = the frame C shows (+ 8: in red)
     fcells   C drawn (t_tile 1) or rubbed out (t_tile 0) */
void f_asm (void) {
	#asm
		.fgap
			ld  a, (_F1)
			ld  hl, _F0
			sub (hl)
			ld  (_f_dist), a
			ret

		.fcan
			ld  b, a
			ld  a, (CFW)
			cp  b
			jr  nz, fc_aw
			call fgap                   ; towards the other: 4 apart at least
			cp  4
			ret
		.fc_aw
			ld  a, (CX)                 ; away: inside columns 0-29
			add a, b
			cp  30
			ccf
			ret

		.fattack                        ; (once a hit lands, CHD stops this attack)
			ld  (_f_dmg), a
			call fgap
			cp  5
			ret nc                      ; too far: the reach (gap 4 is the closest)
			ld  a, (OS)
			cp  FS_KO
			ret z
			ld  b, a
			ld  a, (_f_dmg)
			dec a
			jr  nz, fa_low
			ld  a, b                    ; a punch misses the crouched
			cp  FS_CROUCH
			ret z
			cp  FS_CKICK
			ret z
			ld  a, 1
			jr  fa_hit
		.fa_low
			ld  a, (OY)                 ; the others miss the jumping
			cp  F_GROUND
			ret nz
			ld  a, 2
		.fa_hit
			ld  b, a
			ld  a, 1
			ld  (CHD), a
			ld  a, (OE)                 ; energy
			sub b
			jr  nc, fa_e
			xor a
		.fa_e
			ld  (OE), a
			ld  b, FS_HURT
			or  a
			jr  nz, fa_s
			ld  b, FS_KO
		.fa_s
			ld  a, b
			ld  (OS), a
			ld  a, 5
			ld  (OT), a
			ld  a, F_GROUND
			ld  (OY), a
			xor a
			ld  (OAK), a
			ld  a, (CFW)                ; knocked back
			ld  b, a
			ld  a, (OX)
			add a, b
			cp  30
			jr  nc, fa_nk
			ld  (OX), a
		.fa_nk
			ld  a, SFX_PUNCH
			call sfx_a
			call _f_save
			call _f_hud
			jp  _f_load

		.fframe
			ld  a, (CS)
			cp  FS_WALK
			jr  nz, ff_1
			ld  a, (CWK)
			and 2
			ret z
			ld  a, 1
			ret
		.ff_1
			cp  FS_JUMP
			jr  nz, ff_2
			ld  a, (CAK)
			or  a
			ld  a, 5
			ret z
			inc a
			ret
		.ff_2
			cp  FS_HURT
			jr  nz, ff_3
			ld  a, (CT)
			and 1
			ret z
			ld  a, 8
			ret
		.ff_3
			cp  FS_KO
			ret nz
			ld  a, 11
			ret

		.fcells
			ld  a, (_fi)                ; HL = fr_tab + (fi * 7 + frame) * 15
			ld  b, a
			add a, a
			add a, a
			add a, a
			sub b
			ld  b, a
			ld  a, (CDF)
			and 7
			add a, b
			ld  l, a
			ld  h, 0
			ld  d, h
			ld  e, l
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, hl
			or  a
			sbc hl, de
			ld  de, _fr_tab
			add hl, de
			ld  c, 0x42                 ; red, or her white, his cyan
			ld  a, (CDF)
			and 8
			jr  nz, fce_a
			ld  c, 0x47
			ld  a, (_fi)
			or  a
			jr  z, fce_a
			ld  c, 0x45
		.fce_a
			ld  a, (CDY)
			ld  (_t_row), a
			ld  d, FR_H
		.fce_r
			ld  a, (CDX)
			ld  (_t_col), a
			ld  e, FR_W
		.fce_c
			ld  a, (_t_tile)
			or  a
			jr  z, fce_b
			ld  a, (hl)
		.fce_b
			push hl
			push de
			push bc
			ld  b, c
			call pr_put
			pop bc
			pop de
			pop hl
			inc hl
			ld  a, (_t_col)
			inc a
			ld  (_t_col), a
			dec e
			jr  nz, fce_c
			ld  a, (_t_row)
			inc a
			ld  (_t_row), a
			dec d
			jr  nz, fce_r
			ret
	#endasm
}

/* both drawn where they moved */
void f_show (void) {
	#asm
			xor a
			ld  (_fi), a
		.fsh_1                          ; moved or changed: rubbed out
			call _f_load
			call fframe
			ld  hl, CDF
			cp  (hl)
			jr  nz, fsh_ch
			ld  a, (CX)
			ld  hl, CDX
			cp  (hl)
			jr  nz, fsh_ch
			ld  a, (CY)
			ld  hl, CDY
			cp  (hl)
			jr  z, fsh_n1
		.fsh_ch
			ld  a, (CDF)
			cp  254
			jr  nc, fsh_nr
			xor a
			ld  (_t_tile), a
			call fcells
		.fsh_nr
			ld  a, 254
			ld  (CDF), a
			call _f_save
		.fsh_n1
			ld  hl, _fi
			inc (hl)
			ld  a, (hl)
			cp  2
			jr  c, fsh_1
			xor a
			ld  (_fi), a
		.fsh_2                          ; and drawn again
			call _f_load
			ld  a, (CDF)
			cp  254
			jr  nz, fsh_n2
			call fframe
			ld  (CDF), a
			ld  a, (CX)
			ld  (CDX), a
			ld  a, (CY)
			ld  (CDY), a
			ld  a, 1
			ld  (_t_tile), a
			call fcells
			call _f_save
		.fsh_n2
			ld  hl, _fi
			inc (hl)
			ld  a, (hl)
			cp  2
			jr  c, fsh_2
	#endasm
}

/* rows 22-23: names, rounds won, energy */
void f_hud (void) {
	t_row = 22; t_col = 0; t_attr = 0x46; sp_s = f_name0; print_str ();
	t_col = 23; t_attr = 0x45; sp_s = f_name1; print_str ();
	t_attr = 0x42;
	for (gi = 0; gi < 2; ++ gi) {
		t_col = 11 + gi; t_tile = gi < f_pw ? 10 : 0; put_raw ();
		t_col = 20 + gi; t_tile = gi < f_cw ? 10 : 0; put_raw ();
	}
	t_row = 23;
	for (gi = 0; gi < 10; ++ gi) {
		t_col = gi; t_attr = 0x46; t_tile = gi < F0 [4] ? 167 : 14; put_raw ();
		t_col = 31 - gi; t_attr = 0x45; t_tile = gi < F1 [4] ? 167 : 14; put_raw ();
	}
	t_col = 12; t_attr = 0x07; sp_s = f_roundw; print_str ();
	++ t_col; t_num = f_round + 1; print_num2 ();
}

/* C: the intent f_in this tick */
void f_step (void) {
	#asm
			ld  a, (CS)
			or  a
			jr  z, fst_free
			cp  FS_WALK
			jr  z, fst_free
			cp  FS_CROUCH
			jr  z, fst_free
			cp  FS_PUNCH
			jp  z, fst_punch
			cp  FS_CKICK
			jp  z, fst_ckick
			cp  FS_JUMP
			jp  z, fst_jump
			cp  FS_HURT
			ret nz
			ld  hl, CT                  ; hurt: until the timer is out
			dec (hl)
			ret nz
			xor a
			ld  (CS), a
			ret
		.fst_free                       ; free: what the intent says
			ld  b, a
			ld  a, (_f_in)
			ld  c, a
			bit 2, c
			jr  z, fst_nj
			ld  a, FS_JUMP              ; a jump (across if left or right)
			ld  (CS), a
			xor a
			ld  (CJT), a
			ld  (CAK), a
			ld  (CHD), a
			ld  a, c
			and FI_RIGHT
			ld  a, 1
			jr  nz, fst_jd
			ld  a, c
			and FI_LEFT
			jr  z, fst_jd
			ld  a, 255
		.fst_jd
			ld  (CJD), a
			ld  a, SFX_JUMP
			jp  sfx_a
		.fst_nj
			bit 4, c
			jr  z, fst_nh
			xor a                       ; a punch: low if crouched
			ld  (CHD), a
			ld  a, b
			cp  FS_CROUCH
			jr  z, fst_lo
			bit 3, c
			jr  nz, fst_lo
			ld  a, FS_PUNCH             ; 4 ticks, it hits on the 2nd (fst_punch)
			ld  (CS), a
			ld  a, 4
			ld  (CT), a
			ret
		.fst_lo
			ld  a, FS_CKICK             ; 6 ticks, it hits on the 3rd (fst_ckick)
			ld  (CS), a
			ld  a, 6
			ld  (CT), a
			ret
		.fst_nh
			bit 3, c
			jr  z, fst_nd
			ld  a, FS_CROUCH
			ld  (CS), a
			ret
		.fst_nd
			ld  a, c
			and 3
			jr  nz, fst_walk
			ld  (CS), a                 ; (FS_STAND)
			ret
		.fst_walk
			ld  a, FS_WALK
			ld  (CS), a
			ld  hl, CWK
			inc (hl)
			ld  a, c
			and FI_RIGHT
			ld  a, 1
			jr  nz, fst_wd
			ld  a, 255
		.fst_wd
			ld  b, a
			ld  a, (_f_tick)            ; a column every other tick
			rra
			ret nc
			ld  a, b
			call fcan
			ret c
			ld  hl, CX
			ld  a, (hl)
			add a, b
			ld  (hl), a
			ret
		.fst_punch
			ld  hl, CT
			dec (hl)
			ld  a, (hl)
			cp  2
			jr  nz, fst_p1
			ld  a, (CHD)
			or  a
			ld  a, 1
			call z, fattack
		.fst_p1
			ld  a, (CT)
			or  a
			ret nz
			ld  (CS), a                 ; (FS_STAND)
			ret
		.fst_ckick
			ld  hl, CT
			dec (hl)
			ld  a, (hl)
			cp  3
			jr  nz, fst_k1
			ld  a, (CHD)
			or  a
			ld  a, 2
			call z, fattack
		.fst_k1
			ld  a, (CT)
			or  a
			ret nz
			ld  a, FS_CROUCH
			ld  (CS), a
			ret
		.fst_jump
			ld  a, (_f_in)              ; the kick, once in a jump
			and FI_HIT
			jr  z, fst_j1
			ld  (CAK), a
		.fst_j1
			ld  a, (CJT)                ; up or down
			ld  e, a
			ld  d, 0
			ld  hl, _f_jdy
			add hl, de
			ld  a, (CY)
			add a, (hl)
			ld  (CY), a
			ld  a, (CJD)                ; across
			or  a
			jr  z, fst_jx
			ld  b, a
			ld  a, (CFW)
			cp  b
			jr  nz, fst_jm
			call fgap
			cp  4
			jr  nc, fst_jm
			ld  a, b                    ; over the other: bounced back
			neg
			ld  (CJD), a
			ld  b, a
			ld  c, 3
		.fst_jb
			push bc
			ld  a, b
			call fcan
			pop bc
			jr  c, fst_jbn
			ld  hl, CX
			ld  a, (hl)
			add a, b
			ld  (hl), a
		.fst_jbn
			dec c
			jr  nz, fst_jb
			ld  a, SFX_OUCH
			call sfx_a
			jr  fst_jx
		.fst_jm
			ld  a, (CJT)
			rra
			jr  nc, fst_jx
			ld  a, b
			call fcan
			jr  c, fst_jx
			ld  hl, CX
			ld  a, (hl)
			add a, b
			ld  (hl), a
		.fst_jx
			ld  a, (CAK)
			or  a
			jr  z, fst_j2
			ld  a, (CHD)
			or  a
			ld  a, 3
			call z, fattack
		.fst_j2
			ld  hl, CJT
			inc (hl)
			ld  a, (hl)
			cp  8
			ret nz
			xor a                       ; landed
			ld  (CS), a
			ld  (CAK), a
			ld  a, F_GROUND
			ld  (CY), a
	#endasm
}

/* her intent: O P Q A SPACE M, Sinclair (6 7 9 8 0), Kempston */
void f_keys (void) {
	#asm
			ld  e, 0
			ld  b, 0
			ld  a, 0xDF                 ; P O
			in  a, (0xFE)
			rra
			jr  c, fk_1
			set 1, e
		.fk_1
			rra
			jr  c, fk_2
			set 0, e
		.fk_2
			ld  a, 0xFB                 ; Q
			in  a, (0xFE)
			rra
			jr  c, fk_3
			set 2, e
		.fk_3
			ld  a, 0xFD                 ; A
			in  a, (0xFE)
			rra
			jr  c, fk_4
			set 3, e
		.fk_4
			ld  a, 0x7F                 ; SPACE, M
			in  a, (0xFE)
			ld  d, a
			rra
			jr  c, fk_5
			ld  b, 1
		.fk_5
			ld  a, d
			and 4
			jr  nz, fk_6
			ld  b, 1
		.fk_6
			ld  a, 0xEF                 ; 0 9 8 7 6
			in  a, (0xFE)
			rra
			jr  c, fk_s1
			ld  b, 1
		.fk_s1
			rra
			jr  c, fk_s2
			set 2, e
		.fk_s2
			rra
			jr  c, fk_s3
			set 3, e
		.fk_s3
			rra
			jr  c, fk_s4
			set 1, e
		.fk_s4
			rra
			jr  c, fk_s5
			set 0, e
		.fk_s5
			ld  a, (_kemp_on)
			or  a
			jr  z, fk_k
			push bc
			ld  bc, 31
			in  a, (c)
			pop bc
			ld  d, a
			and 0xE0
			jr  nz, fk_k
			ld  a, d
			rra
			jr  nc, fk_j1
			set 1, e
		.fk_j1
			rra
			jr  nc, fk_j2
			set 0, e
		.fk_j2
			rra
			jr  nc, fk_j3
			set 3, e
		.fk_j3
			rra
			jr  nc, fk_j4
			set 2, e
		.fk_j4
			rra
			jr  nc, fk_k
			ld  b, 1
		.fk_k
			ld  a, (_f_old)             ; the punch: when pressed
			or  a
			jr  nz, fk_7
			ld  a, b
			or  a
			jr  z, fk_7
			set 4, e
		.fk_7
			ld  a, b
			ld  (_f_old), a
			ld  a, e
			ld  (_f_in), a
	#endasm
}

/* the intents of the actions of design/ai.txt (wait approach retreat
   punch crouch ckick jump jumpin jumpback), and how long they last */
unsigned char ai_in [] = { 0, FI_LEFT, FI_RIGHT, FI_HIT, FI_DOWN, FI_DOWN | FI_HIT, FI_JUMP, FI_JUMP | FI_LEFT, FI_JUMP | FI_RIGHT };
unsigned char ai_len [] = { 2, 3, 3, 0, 5, 0, 0, 0, 0 };

/* his intent (C is Phantomas, O Phantomasa): design/ai.txt. In order:
   jumping in (action 7): the kick from the 2nd tick; busy: nothing; an
   action still on (ai_t): hold it; reaction time (ai_wait): nothing; else
   think: a row of ai_w by distance (close, mid, far) and her state
   (ground, low, air, busy), one action by its weight, ai_wait = this
   round's reaction time */
void f_brain (void) {
	#asm
			xor a
			ld  (_f_in), a
			ld  a, (CS)
			cp  FS_JUMP
			jr  nz, fb_1
			ld  a, (_ai_act)            ; jumping in: the kick
			cp  7
			ret nz
			ld  a, (CJT)
			cp  2
			ret c
			ld  a, FI_HIT
			ld  (_f_in), a
			ret
		.fb_1
			cp  4                       ; busy: nothing
			ret nc
			cp  FS_PUNCH
			ret z
			ld  a, (_ai_t)              ; still walking, crouched...
			or  a
			jr  z, fb_2
			dec a
			ld  (_ai_t), a
			ld  a, (_ai_act)
			ld  e, a
			ld  d, 0
			ld  hl, _ai_in
			add hl, de
			ld  a, (hl)
			and FI_LEFT | FI_RIGHT | FI_DOWN
			ld  (_f_in), a
			ret
		.fb_2
			ld  a, (_ai_wait)           ; thinking
			or  a
			jr  z, fb_3
			dec a
			ld  (_ai_wait), a
			ret
		.fb_3
			ld  a, (_f_round)           ; the next think, after his reaction time
			cp  3
			jr  c, fb_4
			ld  a, 2
		.fb_4
			ld  e, a
			ld  d, 0
			ld  hl, _ai_react
			add hl, de
			ld  a, (hl)
			ld  (_ai_wait), a
			call fgap                   ; C = distance (0 4 8) + her state
			ld  c, 0
			cp  5
			jr  c, fb_5
			ld  c, 4
			cp  9
			jr  c, fb_5
			ld  c, 8
		.fb_5
			ld  a, (OS)
			cp  FS_CROUCH
			jr  z, fb_l
			cp  FS_CKICK
			jr  z, fb_l
			cp  FS_JUMP
			jr  z, fb_a
			cp  FS_PUNCH
			jr  z, fb_b
			cp  FS_HURT
			jr  c, fb_6
		.fb_b
			inc c
		.fb_a
			inc c
		.fb_l
			inc c
		.fb_6
			ld  l, c                    ; HL = ai_w + C * 9
			ld  h, 0
			ld  d, h
			ld  e, l
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, de
			ld  de, _ai_w
			add hl, de
			push hl
			ld  b, 9                    ; the weights add up to C
			xor a
		.fb_7
			add a, (hl)
			inc hl
			djnz fb_7
			pop de
			or  a
			ret z
			ld  c, a
			call rnd_a                  ; A = a random number below C
		.fb_8
			cp  c
			jr  c, fb_9
			sub c
			jr  fb_8
		.fb_9
			ex  de, hl                  ; the action it falls on
			ld  b, 0
		.fb_10
			ld  e, a
			ld  a, b
			cp  8
			jr  z, fb_11
			ld  a, e
			cp  (hl)
			jr  c, fb_11
			sub (hl)
			inc hl
			inc b
			jr  fb_10
		.fb_11
			ld  a, b
			ld  (_ai_act), a
			ld  e, a
			ld  d, 0
			ld  hl, _ai_in
			add hl, de
			ld  a, (hl)
			ld  (_f_in), a
			ld  hl, _ai_len
			add hl, de
			ld  a, (hl)
			ld  (_ai_t), a
			ld  a, b
			cp  1
			ret nz
			call rnd_a                  ; walking: a while
			and 3
			ld  hl, _ai_t
			add a, (hl)
			ld  (hl), a
	#endasm
}

/* sp_s centred on row 10, until a key */
void f_say (void) {
	t_row = 10; t_attr = 0x47; ex_centre ();
	sp_UpdateNow ();
	wait_key ();
	t_row = 10; t_col = 3; t_attr = 0x07; sp_s = f_blank; print_str ();
	sp_UpdateNow ();
}

/* fighter fi: its intent, its move */
void f_turn (void) {
	f_load ();
	if (fi) f_brain (); else f_keys ();
	f_step ();
	f_save ();
}

/* one round: 1 if Phantomasa wins it */
unsigned char f_one (void) {
	story_play (ST_ARENA);
	for (fi = 0; fi < 2; ++ fi) {
		f_load ();
		c_x = fi ? 21 : 8; c_y = F_GROUND; c_s = FS_STAND; c_e = 10; c_ak = 0;
		c_df = 255; c_wk = 0; c_fw = fi ? 255 : 1;
		f_save ();
	}
	ai_wait = 8; ai_t = 0; ai_act = 0; f_old = 1;
	f_hud ();
	f_show ();
	t_row = 10; t_col = 12; t_attr = 0x46; sp_s = f_roundw; print_str ();
	++ t_col; t_num = f_round + 1; print_num2 ();
	sp_UpdateNow ();
	wf_n = 50; wait_frames ();
	t_row = 10; t_col = 3; t_attr = 0x07; sp_s = f_blank; print_str ();
	while (F0 [2] != FS_KO && F1 [2] != FS_KO) {
		++ f_tick;
		fi = 0; f_turn ();
		fi = 1; f_turn ();
		if (mt_held ()) { F1 [2] = FS_KO; f_pw = 1; }
		f_show ();
		sp_UpdateNow ();
		wait_frame (); wait_frame ();
	}
	f_show ();
	sp_UpdateNow ();
	wf_n = 25; wait_frames ();
	if (F1 [2] == FS_KO) { sp_s = f_gana0; f_say (); return 1; }
	sp_s = f_gana1; f_say ();
	return 0;
}

void ex_fight (void) {
	ex_keys ();
	ek_m = sp_LookupKey ('m');
	while (1) {
		story_play (ST_ARENA);
		f_pw = f_cw = 0; f_round = 0;
		F0 [4] = F1 [4] = 10;
		f_hud ();
		sp_s = f_grr; f_say ();
		sp_s = f_digna; f_say ();
		while (f_pw < 2 && f_cw < 2) {
			if (f_one ()) ++ f_pw; else ++ f_cw;
			++ f_round;
		}
		if (f_pw == 2) return;
		if (ex_lose ()) return;
	}
}
