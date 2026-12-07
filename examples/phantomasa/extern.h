/*
 * PHANTOMASA - extern.h
 * The script's EXTERN n runs do_extern_action (n). (The C function isn't
 * called extern: that word is taken in C.)
 *
 *   1      the round card of room %NEXT ("ROUND 1.3." and good luck),
 *          before the WARP to it: the room is drawn after it
 *   2      a life more (bonus stage 2)
 *   3      the count of the balls of bonus stage 1 (lives for points)
 *   4      fase 2: the laser and the mirrors (5 rounds)
 *   5      fase 3: janken
 *   6      the fight with Phantomas (fight.h)
 *   100+k  story k (stories.h: texts between stages, the ending)
 *
 * cards.h and stories.h are made by design/build.py.
 */

#include "cards.h"
#include "stories.h"

#define F_NEXT 0                        /* flag: the room coming (%NEXT)  */
#define F_PUN 2                         /* flag: balls caught (script %PUN) */

unsigned char ex_i, ex_j, ex_k, ex_n, ex_t, ex_a, ex_w, ex_h;
unsigned char *ex_p;
unsigned int ex_v;
unsigned char ex_s [34], ex_s2 [34];
unsigned int ek_o, ek_p, ek_q, ek_a, ek_sp, ek_en;

void ex_keys (void) {
	ek_o = sp_LookupKey ('o'); ek_p = sp_LookupKey ('p');
	ek_q = sp_LookupKey ('q'); ek_a = sp_LookupKey ('a');
	ek_sp = sp_LookupKey (' '); ek_en = sp_LookupKey (13);
}

/* M and T pressed together (the testers' skip): 1, once a press */
unsigned char mt_old;
unsigned char mt_held (void) {
	#asm
			ld  c, 0
			ld  a, 0x7F                 ; M
			in  a, (0xFE)
			and 4
			jr  nz, mt_1
			ld  a, 0xFB                 ; T
			in  a, (0xFE)
			and 16
			jr  nz, mt_1
			inc c
		.mt_1
			ld  hl, _mt_old
			ld  a, (hl)
			ld  (hl), c
			cpl
			and c
			ld  l, a
			ld  h, 0
	#endasm
}

/* the screen blank (rows 0-23) */
void ex_cls (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
}

/* back to the room: blank, the HUD, the room drawn again */
void ex_back (void) {
	ex_cls ();
	hud_draw ();
	room_draw ();
	sp_UpdateNow ();
}

/* ex_s at (t_row, t_col) in t_attr */
void ex_print (void) {
	sp_s = ex_s; print_str ();
}

/* sp_s centred on row t_row */
void ex_centre (void) {
	ex_p = sp_s; ex_n = 0;
	while (*ex_p ++) ++ ex_n;
	t_col = 16 - (ex_n >> 1);
	print_str ();
}

/* the number ex_v (0-65535) at (t_row, t_col), no leading zeros */
void ex_num (void) {
	ex_k = 0;
	ex_s [5] = 0;
	for (ex_i = 5; ex_i > 0; -- ex_i) {
		ex_s [ex_i - 1] = '0' + ex_v % 10;
		ex_v /= 10;
	}
	ex_i = 0;
	while (ex_i < 4 && ex_s [ex_i] == '0') ++ ex_i;
	sp_s = ex_s + ex_i; print_str ();
	t_tile = 0;
	while (ex_i --) { put_raw (); ++ t_col; }       /* clear what was longer */
}

/* ====================================================================== */
/* Stories (stories.h)                                                     */
/* ====================================================================== */

unsigned char *st_p;
unsigned char st_b [8];                 /* MOVE: r0 c0 r1 c1 delay w h attr */
#define ST_R0 _st_b+0
#define ST_C0 _st_b+1
#define ST_R1 _st_b+2
#define ST_C1 _st_b+3
#define ST_D  _st_b+4
#define ST_W  _st_b+5
#define ST_H  _st_b+6
#define ST_A  _st_b+7
unsigned char *st_tiles, *st_attrs, *st_ap;

unsigned char *st_rate [] = {
	"POR LOS PELOS, ]EH?", "POR LOS PELOS, ]EH?", "MEJORALO.", "HA ESTADO BIEN",
	"HA ESTADO BIEN", "ESO HA SIDO EXCELENTE."
};
unsigned char *st_has = "HAS ACABADO CON";
unsigned char *st_vidas = "VIDAS.";
unsigned char *st_thanks = "GRACIAS POR JUGAR|  GRAFICOS Y PROGRAMA: JLCG|         LOKOSOFT";

/* RATING: the lives left, what they deserve, the credits */
void st_rating (void) {
	t_attr = 0x07;
	t_row = 2; t_col = 0; sp_s = st_has; print_str ();
	t_row = 4; t_col = 0; t_num = life; print_num2 ();
	t_row = 6; t_col = 0; sp_s = st_vidas; print_str ();
	t_row = 8; t_col = 0; sp_s = st_rate [life > 5 ? 5 : life]; print_str ();
	t_row = 17; t_col = 8; sp_s = st_thanks; print_str ();
}

/* story n (stories.h), in assembly: the ops are in design/stories.py */
unsigned char st_n, st_k, st_d;
void story_play (unsigned char n) {
	st_n = n;
	#asm
			ld  a, (_st_n)              ; st_p = stories + story_off [n]
			ld  l, a
			ld  h, 0
			add hl, hl
			ld  de, _story_off
			add hl, de
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			ld  hl, _stories
			add hl, de
			ld  (_st_p), hl
		.sp_op
			call stb
			or  a
			jp  z, SPUpdateNow          ; 0 END
			dec a
			jr  nz, sp_n1
			call _ex_cls                ; 1 CLS
			jp  sp_op
		.sp_n1
			dec a
			jr  nz, sp_n2
			ld  a, 2
			jr  sp_text
		.sp_n2
			dec a
			jr  nz, sp_n3
			ld  a, 3
		.sp_text                        ; 2 TEXT, 3 TYPE: r c attr n chars
			push af
			call stb3
			call ststr
			ld  hl, _ex_s
			ld  (_sp_s), hl
			pop af
			cp  3
			jr  z, sp_ty
			call _print_str
			jp  sp_op
		.sp_ty
			call _type_text
			jp  sp_op
		.sp_n3
			dec a
			jr  nz, sp_n4
			call stb                    ; 4 RUNS n: (r c len tile attr) x n
			ld  (_st_k), a
		.sp_run
			call stb3                   ; row, column, length
			ld  (_st_d), a
			call stb
			ld  (_t_tile), a
			call stb
			ld  (_t_attr), a
		.sp_rc
			call _put_raw
			ld  hl, _t_col
			inc (hl)
			ld  hl, _st_d
			dec (hl)
			jr  nz, sp_rc
			ld  hl, _st_k
			dec (hl)
			jr  nz, sp_run
			jp  sp_op
		.sp_n4
			dec a
			jr  nz, sp_n5
			call stb                    ; 5 WAIT n
			ld  (_wf_n), a
			call SPUpdateNow
			call _wait_frames
			jp  sp_op
		.sp_n5
			dec a
			jr  nz, sp_n6
			call SPUpdateNow            ; 6 KEY
			call _wait_key
			jp  sp_op
		.sp_n6
			dec a
			jr  nz, sp_n7
			call stb                    ; 7 SOUND n
			ld  l, a
			call _sfx_play
			jp  sp_op
		.sp_n7
			dec a
			jp  nz, sp_n8
			ld  hl, (_st_p)             ; 8 MOVE r0 c0 r1 c1 delay w h attr tiles
			ld  de, _st_b
			ld  bc, 8
			ldir
			ld  (_st_tiles), hl
			call stwh                   ; their colours after them (attr 0)
			add hl, de
			ld  (_st_attrs), hl
		.sp_mv
			ld  a, 1
			call stfig
			call SPUpdateNow
			ld  a, (ST_D)
			ld  (_wf_n), a
			call _wait_frames
			ld  hl, (ST_R0)             ; L = r0, H = c0
			ld  de, (ST_R1)
			or  a
			sbc hl, de
			jr  z, sp_mvend
			xor a
			call stfig
			ld  hl, ST_C0
			ld  a, (ST_C1)
			call stto
			ld  hl, ST_R0
			ld  a, (ST_R1)
			call stto
			jp  sp_mv
		.sp_mvend
			ld  hl, (_st_attrs)         ; past the tiles (and the colours)
			ld  a, (ST_A)
			or  a
			jr  nz, sp_mve
			call stwh
			add hl, de
		.sp_mve
			ld  (_st_p), hl
			jp  sp_op
		.stwh                           ; DE = w * h
			ld  a, (ST_W)
			ld  b, a
			ld  a, (ST_H)
			ld  e, a
			xor a
		.sp_wh
			add a, e
			djnz sp_wh
			ld  e, a
			ld  d, 0
			ret
		.sp_n8
			dec a
			jr  nz, sp_n9
			call stb                    ; 9 STARS n
			ld  (_st_k), a
		.sp_st
			call rnd_a
			and 31
			ld  (_t_col), a
			call rnd_a
			and 15
			ld  b, a
			call rnd_a
			and 7
			add a, b
			ld  (_t_row), a             ; (0-22)
			call rnd_a
			and 7
			or  0x40
			ld  (_t_attr), a
			ld  a, 14
			ld  (_t_tile), a
			call _put_raw
			ld  hl, _st_k
			dec (hl)
			jr  nz, sp_st
			jp  sp_op
		.sp_n9
			dec a
			jp  nz, sp_n10
			call stb                    ; 10 FLASH r c n s r c n s
			ld  (ST_R0), a
			call stb
			ld  (ST_C0), a
			call ststr
			ld  hl, _ex_s               ; the first one in ex_s2
			ld  de, _ex_s2
			ld  bc, 33
			ldir
			call stb
			ld  (ST_R1), a
			call stb
			ld  (ST_C1), a
			call ststr
			ld  a, 6
			ld  (_st_k), a
			ld  a, 255
			ld  (_st_d), a
		.sp_fw
			call _any_key
			ld  a, l
			or  a
			jr  nz, sp_fw
		.sp_fl
			ld  a, (_st_k)
			or  0x40
			ld  (_t_attr), a
			ld  a, (ST_R0)
			ld  (_t_row), a
			ld  a, (ST_C0)
			ld  (_t_col), a
			ld  hl, _ex_s2
			ld  (_sp_s), hl
			call _print_str
			ld  a, (ST_R1)
			ld  (_t_row), a
			ld  a, (ST_C1)
			ld  (_t_col), a
			ld  hl, _ex_s
			ld  (_sp_s), hl
			call _print_str
			call SPUpdateNow
			ld  a, (_st_d)
			ld  hl, _st_k
			add a, (hl)
			ld  (hl), a
			or  a
			jr  z, sp_fb
			cp  7
			jr  nz, sp_fn
		.sp_fb
			ld  a, (_st_d)
			neg
			ld  (_st_d), a
		.sp_fn
			ld  a, 4
			ld  (_wf_n), a
			call _wait_frames
			call _any_key
			ld  a, l
			or  a
			jp  z, sp_fl
			jp  sp_op
		.sp_n10
			dec a
			jp  nz, sp_n11
			call _st_rating             ; 11 RATING
			jp  sp_op
		.sp_n11
			dec a
			jr  nz, sp_n12
			call stb                    ; 12 HYPER mode: hyperspace stripes
			ld  (_st_n), a              ; (0 line 4200, 1 line 4340)
			xor a
			ld  (_t_row), a
		.sp_hy
			xor a
			ld  (_t_col), a
		.sp_hx
			call rnd_a                  ; a paper 0-5, flashing
			and 7
			cp  6
			jr  nc, sp_hx
			add a, a
			add a, a
			add a, a
			or  0x80
			ld  (_t_attr), a
			ld  a, (_st_n)
			or  a
			ld  a, 155                  ; BLK3 then BLK12, or BLK15 then
			jr  z, sp_h1                ; nothing
			ld  a, 167
		.sp_h1
			ld  (_t_tile), a
			call sthy4
			ld  a, (_st_n)
			or  a
			ld  a, 164
			jr  z, sp_h2
			xor a
			ld  (_t_attr), a
		.sp_h2
			ld  (_t_tile), a
			call sthy4
			ld  a, (_t_col)
			cp  32
			jr  c, sp_hx
			ld  a, (_st_n)
			ld  hl, _t_row
			inc (hl)
			add a, (hl)
			ld  (hl), a
			cp  21
			jr  c, sp_hy
			jp  sp_op
		.sp_n12
			dec a
			jr  nz, sp_n13
			call _hud_draw              ; 13 HUD
			jp  sp_op
		.sp_n13
			call stb3                   ; 14 STRIP r c n attr tiles
			ld  (_st_k), a
			call stb
			ld  (_t_attr), a
		.sp_sl
			call stb
			ld  (_t_tile), a
			call _put_raw
			ld  hl, _t_col
			inc (hl)
			ld  hl, _st_k
			dec (hl)
			jr  nz, sp_sl
			jp  sp_op
		.sthy4                          ; 4 cells of t_tile from t_col
			ld  b, 4
		.sth_l
			push bc
			call _put_raw
			pop bc
			ld  hl, _t_col
			inc (hl)
			djnz sth_l
			ret

		.stb                            ; A = the next byte
			ld  hl, (_st_p)
			ld  a, (hl)
			inc hl
			ld  (_st_p), hl
			ret
		.stb3                           ; t_row, t_col, then A = the next
			call stb
			ld  (_t_row), a
			call stb
			ld  (_t_col), a
			call stb
			ld  (_t_attr), a
			ret
		.ststr                          ; n chars into ex_s, 0 after
			call stb
			ld  c, a
			ld  b, 0
			ld  de, _ex_s
			or  a
			jr  z, sts_0
			ldir
			ld  (_st_p), hl
		.sts_0
			xor a
			ld  (de), a
			ret
		.stto                           ; (HL) a step towards A
			cp  (hl)
			ret z
			jr  c, stt_dn
			inc (hl)
			ret
		.stt_dn
			dec (hl)
			ret
		.stfig                          ; the figure drawn (A 1) or rubbed out (A 0)
			ld  (_st_d), a
			ld  hl, (_st_attrs)
			ld  (_st_ap), hl
			ld  hl, (_st_tiles)
			ld  a, (ST_R0)
			ld  (_t_row), a
			ld  a, (ST_H)
			ld  d, a
		.stf_r
			ld  a, (ST_C0)
			ld  (_t_col), a
			ld  a, (ST_W)
			ld  e, a
		.stf_c
			ld  a, (_t_row)
			cp  24
			jr  nc, stf_n
			ld  a, (_t_col)
			cp  32
			jr  nc, stf_n
			ld  a, (_st_d)
			or  a
			ld  a, 0x07
			ld  b, 0
			jr  z, stf_e
			ld  a, (ST_A)
			ld  b, (hl)
			or  a
			jr  nz, stf_e
			push hl
			ld  hl, (_st_ap)
			ld  a, (hl)
			pop hl
		.stf_e
			ld  (_t_attr), a
			ld  a, b
			ld  (_t_tile), a
			push hl
			push de
			call _put_raw
			pop de
			pop hl
		.stf_n
			inc hl
			push hl
			ld  hl, (_st_ap)
			inc hl
			ld  (_st_ap), hl
			pop hl
			ld  a, (_t_col)
			inc a
			ld  (_t_col), a
			dec e
			jr  nz, stf_c
			ld  a, (_t_row)
			inc a
			ld  (_t_row), a
			dec d
			jr  nz, stf_r
	#endasm
}

/* ====================================================================== */
/* The round card                                                          */
/* ====================================================================== */

unsigned char *ex_round = "ROUND  . .";
unsigned char *ex_luck = "[SUERTE!";

/* "ROUND F.R." (F 15: X, the extra rounds) and good luck, a key */
void ex_card_fr (void) {
	ex_cls ();
	hud_draw ();
	for (ex_j = 0; ex_j < 11; ++ ex_j) ex_s [ex_j] = ex_round [ex_j];
	ex_s [6] = (ex_k == 15) ? 'X' : '0' + ex_k;
	ex_s [8] = '0' + ex_n;
	t_row = 9; t_col = 11; t_attr = 0x04; ex_print ();
	t_row = 11; t_col = 12; t_attr = 0x07; sp_s = ex_luck; print_str ();
	sp_UpdateNow ();
	sfx_play_wait (SFX_GOAL);
	wait_key ();
}

void ex_card (void) {
	ex_t = card_tab [flags [F_NEXT]];
	if (!ex_t) return;
	ex_k = ex_t >> 4; ex_n = ex_t & 15;
	ex_card_fr ();
}

/* a life lost in a C scene: 1 if it was the last (the game is over) */
unsigned char ex_lose (void) {
	sfx_play_wait (SFX_DIE);
	if (-- life == 0) { over = 1; return 1; }
	return 0;
}

/* ====================================================================== */
/* Bonus stage 1: the count                                                */
/* ====================================================================== */

unsigned char *ex_recuento = "RECUENTO DE PUNTOS:";
unsigned char *ex_vidas = "VIDAS:";
unsigned int ex_pts, ex_next, ex_cnt;

void ex_tally (void) {
	ex_cls ();
	t_attr = 0x07;
	t_row = 5; t_col = 0; sp_s = ex_recuento; print_str ();
	t_row = 9; t_col = 0; sp_s = ex_vidas; print_str ();
	t_row = 11; t_col = 0; t_num = life; print_num2 ();
	ex_pts = flags [F_PUN] * 125;
	ex_next = 1000; ex_cnt = 0;
	while (1) {
		ex_v = ex_cnt; t_row = 7; t_col = 0; t_attr = 0x07; ex_num ();
		if (ex_cnt >= ex_next) {
			ex_next += 1000;
			if (life < 99) ++ life;
			t_row = 11; t_col = 0; t_num = life; print_num2 ();
			sp_UpdateNow ();
			sfx_play_wait (SFX_LIFE);
		}
		sp_UpdateNow ();
		sfx_play (SFX_TICK);
		wait_frame ();
		if (ex_cnt >= ex_pts) break;
		ex_cnt += 50;
		if (ex_cnt > ex_pts) ex_cnt = ex_pts;
	}
	wait_key ();
}

/* ====================================================================== */
/* Fase 2: the laser (lines 1300-1720)                                     */
/* ====================================================================== */

/* the rounds: direction across (1 right, 255 left), the source column and
   row, the target column and row */
unsigned char la_tab [] = {
	255, 16, 20, 16, 0,
	1,   0, 20, 30, 10,
	1,   0, 10, 30, 10,
	255, 16, 10, 17, 12,
	1,  17, 10, 15,  9
};
#define LA_MIRROR 0x45                  /* (bright cyan) what bounces    */
#define LA_BACK   0x44                  /* the field (bright green)      */
#define LA_BEAM   0x42                  /* the beam (bright red)         */
#define LA_F      0x57                  /* the target: white on red      */
#define LA_T_CELL 243                   /* JLCG's tiles (design/laser_jlcg.png) */
#define LA_T_MIRR 244
#define LA_T_BEAM 245
unsigned char la_r, la_ma, la_x, la_y, la_xx, la_yy, la_cx, la_cy, la_left, la_mw, la_spc;
unsigned char la_ax, la_aw, la_steps, la_ok;
unsigned int la_time;
unsigned char *la_fin = "ENTER TO FIRE";
unsigned char *la_espejo = "ESPEJOS:";
unsigned char *la_tiempo = "TIEMPO:";
unsigned char *la_out1 = "EL LASER HA SALIDO";
unsigned char *la_out2 = "UNA VIDA MENOS";

void la_hud (void) {
	t_attr = 0x07;
	t_row = 22; t_col = 0; sp_s = la_fin; print_str ();
	t_row = 22; t_col = 16; sp_s = ex_vidas; print_str ();
	t_num = life; print_num2 ();
	t_row = 23; t_col = 16; sp_s = la_espejo; print_str ();
	t_num = la_left; print_num2 ();
	t_row = 23; t_col = 0; sp_s = la_tiempo; print_str ();
	ex_v = la_time; ex_num ();
}

unsigned char la_mx;

/* the laser in assembly (sccz80's C was three times longer):
     lataddr  D row, E column: HL = its cell in cmap (the field's colours)
     lat      D row, E column: A = its colour (0 off the field)
     laput    cell (t_row, t_col) in colour ex_a, with what is there */
void la_asm (void) {
	#asm
		.lataddr
			ld  l, d
			ld  h, 0
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, hl
			add hl, hl
			ld  a, l
			or  e
			ld  l, a
			ld  bc, _cmap
			add hl, bc
			ret
		.lat
			ld  a, d
			cp  22
			jr  nc, lat_0
			ld  a, e
			cp  32
			jr  nc, lat_0
			call lataddr
			ld  a, (hl)
			ret
		.lat_0
			xor a
			ret
		.laput
			ld  a, (_t_row)
			ld  d, a
			ld  a, (_t_col)
			ld  e, a
			call lataddr
			ld  a, (_ex_a)
			ld  (hl), a
			ld  b, a
			ld  a, (_la_y)              ; the source: S
			cp  d
			jr  nz, lp_1
			ld  a, (_la_x)
			cp  e
			ld  a, 51
			jr  z, lp_put
		.lp_1
			ld  a, (_la_yy)             ; the target: F
			cp  d
			jr  nz, lp_2
			ld  a, (_la_xx)
			cp  e
			ld  a, 38
			jr  z, lp_put
		.lp_2
			ld  a, d                    ; the corner box: the arrow
			cp  20
			jr  c, lp_3
			ld  a, e
			cp  2
			jr  nc, lp_3
			or  a
			jr  nz, lp_0
			ld  a, d
			cp  20
			jr  nz, lp_0
			ld  a, (_la_ma)
			dec a
			ld  a, 15                   ; /
			jr  z, lp_put
			ld  a, 60                   ; backslash
			jr  lp_put
		.lp_0
			xor a
			jr  lp_put
		.lp_3
			ld  a, b                    ; the field, a mirror, the beam
			cp  LA_MIRROR
			ld  a, LA_T_MIRR
			jr  z, lp_put
			ld  a, b
			cp  LA_BEAM
			ld  a, LA_T_BEAM
			jr  z, lp_put
			ld  a, LA_T_CELL
		.lp_put
			jp  pr_put
	#endasm
}

/* the field for round la_r */
void la_setup (void) {
	#asm
			ld  a, (_la_r)              ; HL = la_tab + la_r * 5
			ld  e, a
			add a, a
			add a, a
			add a, e
			ld  e, a
			ld  d, 0
			ld  hl, _la_tab
			add hl, de
			ld  de, _la_ma
			ld  a, (hl)
			ld  (de), a
			inc hl
			ld  a, (hl)
			ld  (_la_x), a
			inc hl
			ld  a, (hl)
			ld  (_la_y), a
			inc hl
			ld  a, (hl)
			ld  (_la_xx), a
			inc hl
			ld  a, (hl)
			ld  (_la_yy), a
			call _ex_cls
			ld  a, LA_BACK              ; the green field
			ld  (_ex_a), a
			xor a
			ld  (_t_row), a
		.ls_r
			xor a
			ld  (_t_col), a
		.ls_c
			call laput
			ld  hl, _t_col
			inc (hl)
			ld  a, (hl)
			cp  32
			jr  c, ls_c
			ld  hl, _t_row
			inc (hl)
			ld  a, (hl)
			cp  22
			jr  c, ls_r
			ld  a, 0x72                 ; the corner box
			ld  (_ex_a), a
			ld  a, 20
			ld  (_t_row), a
			call ls_two
			ld  a, 21
			ld  (_t_row), a
			call ls_two
			ld  a, (_la_y)              ; S, F and the start
			ld  (_t_row), a
			ld  a, (_la_x)
			ld  (_t_col), a
			ld  a, 0x0F
			call ls_one
			ld  a, (_la_yy)
			ld  (_t_row), a
			ld  a, (_la_xx)
			ld  (_t_col), a
			ld  a, LA_F
			call ls_one
			ld  a, (_la_y)
			dec a
			ld  (_t_row), a
			ld  a, (_la_x)
			ld  (_t_col), a
			ld  a, LA_BEAM
			call ls_one
			ld  a, 5
			ld  (_la_cx), a
			ld  a, 15
			ld  (_la_cy), a
			ld  a, 5
			ld  (_la_left), a
			ld  hl, 500
			ld  (_la_time), hl
			call _la_hud
			jp  SPUpdateNow
		.ls_two
			xor a
			ld  (_t_col), a
			call laput
			ld  a, 1
			ld  (_t_col), a
			jp  laput
		.ls_one
			ld  (_ex_a), a
			jp  laput
	#endasm
}

/* placing the mirrors (O P Q A, SPACE) until ENTER or the time is up */
void la_place (void) {
	#asm
		.lpl_0
			call _any_key               ; the key of the card let go
			ld  a, l
			or  a
			jr  z, lpl_1
			call _wait_frame
			jr  lpl_0
		.lpl_1
			xor a
			ld  (_ex_k), a
		.lpl_loop
			ld  hl, _ex_k
			inc (hl)
			call lpl_cell               ; the cursor blinks
			ld  a, (_ex_k)
			and 4
			jr  z, lpl_2
			ld  a, (_ex_a)
			and 0x38
			or  0x47
			ld  b, a
			ld  a, 56                   ; X
			call pr_put
		.lpl_2
			call SPUpdateNow
			call _wait_frame
			call _mt_held               ; M + T: done
			ld  a, l
			ld  (_la_ok), a
			or  a
			jp  nz, lpl_cell
			ld  a, 0xBF                 ; ENTER: fire
			in  a, (0xFE)
			rra
			jp  nc, lpl_cell
			ld  a, (_ex_k)
			rra
			jr  c, lpl_3
			call lpl_cell               ; moving, every other frame
			ld  hl, _la_cx
			ld  a, 0xDF                 ; P O
			in  a, (0xFE)
			ld  b, a
			rra
			jr  c, lpl_p
			ld  a, (hl)
			cp  31
			jr  nc, lpl_p
			inc (hl)
		.lpl_p
			bit 1, b
			jr  nz, lpl_o
			ld  a, (hl)
			or  a
			jr  z, lpl_o
			dec (hl)
		.lpl_o
			ld  hl, _la_cy
			ld  a, 0xFB                 ; Q
			in  a, (0xFE)
			rra
			jr  c, lpl_q
			ld  a, (hl)
			or  a
			jr  z, lpl_q
			dec (hl)
		.lpl_q
			ld  a, 0xFD                 ; A
			in  a, (0xFE)
			rra
			jr  c, lpl_3
			ld  a, (hl)
			cp  21
			jr  nc, lpl_3
			inc (hl)
		.lpl_3
			ld  a, 0x7F                 ; SPACE: a mirror, or none (once a press)
			in  a, (0xFE)
			cpl
			and 1
			ld  hl, _la_spc
			ld  b, (hl)
			ld  (hl), a
			jr  z, lpl_4
			ld  a, b
			or  a
			jr  nz, lpl_4
			ld  a, (_la_cy)
			ld  d, a
			ld  a, (_la_cx)
			ld  e, a
			call lat
			ld  hl, _la_left
			cp  LA_MIRROR
			jr  nz, lpl_put
			inc (hl)                    ; taken away
			ld  a, LA_BACK
			jr  lpl_set
		.lpl_put
			cp  LA_BACK                 ; (on the field only)
			jr  nz, lpl_4
			ld  a, (hl)
			or  a
			jr  z, lpl_4                ; none left
			dec (hl)
			ld  a, LA_MIRROR
		.lpl_set
			ld  (_ex_a), a
			call lpl_at
			call laput
			ld  a, SFX_BLIP
			call sfx_a
			call _la_hud
		.lpl_4
			ld  a, (_ex_k)              ; the time
			and 3
			jp  nz, lpl_loop
			ld  hl, (_la_time)
			dec hl
			ld  (_la_time), hl
			ld  (_ex_v), hl
			ld  a, 23
			ld  (_t_row), a
			ld  a, 7
			ld  (_t_col), a
			ld  a, 7
			ld  (_t_attr), a
			call _ex_num
			ld  hl, (_la_time)
			ld  a, h
			or  l
			jp  nz, lpl_loop
		.lpl_cell                       ; the cell under the cursor again
			call lpl_at
			ld  d, a
			ld  a, (_la_cx)
			ld  e, a
			call lat
			ld  (_ex_a), a
			jp  laput
		.lpl_at
			ld  a, (_la_cx)
			ld  (_t_col), a
			ld  a, (_la_cy)
			ld  (_t_row), a
			ret
	#endasm
}

/* the beam: 1 if it gets to the target */
unsigned char la_fire (void) {
	#asm
			ld  a, (_la_x)
			ld  (_la_ax), a
			ld  (_t_col), a
			ld  a, (_la_y)
			dec a
			ld  (_la_aw), a
			ld  (_t_row), a
			ld  a, 255
			ld  (_la_mw), a
			ld  a, (_la_ma)
			ld  (_la_mx), a
			ld  a, LA_BACK
			ld  (_ex_a), a
			call laput
			ld  a, 250
			ld  (_la_steps), a
		.lf_loop
			ld  hl, _la_aw              ; a step
			ld  a, (_la_mw)
			add a, (hl)
			ld  (hl), a
			ld  hl, _la_ax
			ld  a, (_la_mx)
			add a, (hl)
			ld  (hl), a
			ld  a, (_la_aw)             ; a mirror above or below: up and down turn
			dec a
			call lf_row
			jr  z, lf_v
			ld  a, (_la_aw)
			inc a
			call lf_row
			jr  nz, lf_h
		.lf_v
			ld  a, (_la_mw)
			neg
			ld  (_la_mw), a
		.lf_h
			ld  a, (_la_aw)             ; left or right: across turns
			ld  d, a
			ld  a, (_la_ax)
			dec a
			ld  e, a
			call lat
			cp  LA_MIRROR
			jr  z, lf_hh
			inc e
			inc e
			call lat
			cp  LA_MIRROR
			jr  nz, lf_d
		.lf_hh
			ld  a, (_la_mx)
			neg
			ld  (_la_mx), a
		.lf_d
			ld  a, (_la_aw)
			ld  (_t_row), a
			ld  a, (_la_ax)
			ld  (_t_col), a
			ld  a, LA_BEAM
			ld  (_ex_a), a
			call laput
			call SPUpdateNow
			ld  a, SFX_BEAM
			call sfx_a
			ld  a, 3
			ld  (_wf_n), a
			call _wait_frames
			ld  a, (_la_ax)             ; at the target?
			inc a
			ld  hl, _la_xx
			cp  (hl)
			jr  c, lf_no
			ld  a, (hl)
			inc a
			ld  hl, _la_ax
			cp  (hl)
			jr  c, lf_no
			ld  a, (_la_aw)
			inc a
			ld  hl, _la_yy
			cp  (hl)
			jr  c, lf_no
			ld  a, (hl)
			inc a
			ld  hl, _la_aw
			cp  (hl)
			jr  c, lf_no
			ld  hl, 1
			ret
		.lf_no
			ld  a, (_la_ax)             ; out at the edge?
			or  a
			jr  z, lf_out
			cp  31
			jr  nc, lf_out
			ld  a, (_la_aw)
			or  a
			jr  z, lf_out
			cp  21
			jr  nc, lf_out
			ld  hl, _la_steps
			dec (hl)
			jp  nz, lf_loop
		.lf_out
			ld  hl, 0
			ret
		.lf_row                         ; Z if (A, la_ax) is a mirror
			ld  d, a
			ld  a, (_la_ax)
			ld  e, a
			call lat
			cp  LA_MIRROR
			ret
	#endasm
}

void ex_laser (void) {
	ex_keys ();
	la_r = 0;
	while (la_r < 5) {
		ex_k = 2; ex_n = la_r + 1; ex_card_fr ();
		la_setup ();
		la_ok = 0;
		la_place ();
		if (la_ok || la_fire ()) { sfx_play_wait (SFX_GOAL); ++ la_r; continue; }
		t_attr = 0x47;
		t_row = 10; sp_s = la_out1; ex_centre ();
		t_row = 12; sp_s = la_out2; ex_centre ();
		sp_UpdateNow ();
		if (ex_lose ()) return;
		wait_key ();
	}
}

/* ====================================================================== */
/* Fase 3: janken (lines 1800-2292)                                        */
/* ====================================================================== */

/* jk_tiles (stories.h): the tiles of the three choices, rows 12-16,
   columns 6-19; the choices are columns 6-10, 11-14 and 15-19 */
unsigned char jk_c0 [] = { 6, 11, 15, 20 };
unsigned char *jk_name [] = { "PIEDRA ", "TIJERAS", "PAPEL  " };
unsigned char *jk_t1 = "VEO QUE LLEGASTE";
unsigned char *jk_t2 = "PERO SOLO PASARAS";
unsigned char *jk_t3 = "SI ME GANAS";
unsigned char *jk_t4 = "AL JANKEN";
unsigned char *jk_u1 = "UTILIZA Q & A";
unsigned char *jk_u2 = "PARA ELEGIR.";
unsigned char *jk_u3 = "SPACE PARA";
unsigned char *jk_u4 = "SELECCIONAR";
unsigned char *jk_ya = "YA.";
unsigned char *jk_eliges = "ELIGES ";
unsigned char *jk_yo = "Y YO SACO";
unsigned char *jk_emp = "HEMOS EMPATADO";
unsigned char *jk_tanto = "TANTO PARA TI";
unsigned char *jk_tu = "TU GANAS";
unsigned char *jk_gano = "YO GANO";
unsigned char *jk_w1 = "ME HAS GANADO";
unsigned char *jk_w2 = "TRES VECES.";
unsigned char *jk_w3 = "PASAS";
unsigned char *jk_l1 = "TE GANE.";
unsigned char *jk_l2 = "[UNA VIDA MENOS!";
unsigned char *jk_llevas = "LLEVAS:";
unsigned char *jk_llevo = "LLEVO:";
unsigned char jk_sel, jk_cpu, jk_pun, jk_tan;

/* choice ex_i in ink ex_a */
void jk_light (void) {
	for (t_row = 12; t_row < 17; ++ t_row)
		for (t_col = jk_c0 [ex_i]; t_col < jk_c0 [ex_i + 1]; ++ t_col) {
			t_tile = jk_tiles [(t_row - 12) * 14 + t_col - 6];
			t_attr = ex_a; put_raw ();
		}
}

void jk_lights (void) {
	for (ex_i = 0; ex_i < 3; ++ ex_i) { ex_a = (ex_i == jk_sel) ? 0x06 : 0x01; jk_light (); }
	sp_UpdateNow ();
}

/* the monitor blank */
void jk_clear (void) {
	t_attr = 0x07; t_tile = 0;
	for (t_row = 2; t_row < 8; ++ t_row)
		for (t_col = 7; t_col < 24; ++ t_col) put_raw ();
}

/* sp_s typed in the monitor, row t_row */
void jk_say (void) {
	t_col = 7; t_attr = 0x07; type_text ();
}

void jk_score (void) {
	t_attr = 0x07;
	t_row = 23; t_col = 0; sp_s = jk_llevas; print_str (); t_num = jk_pun; print_num2 ();
	t_col = 16; sp_s = jk_llevo; print_str (); t_num = jk_tan; print_num2 ();
}

void ex_janken (void) {
	ex_keys ();
	while (1) {
		ex_k = 3; ex_n = 1; ex_card_fr ();
		story_play (ST_JANKEN);
		t_row = 2; sp_s = jk_t1; jk_say (); t_row = 3; sp_s = jk_t2; jk_say ();
		t_row = 4; sp_s = jk_t3; jk_say (); t_row = 5; sp_s = jk_t4; jk_say ();
		wait_key (); jk_clear ();
		t_row = 2; sp_s = jk_u1; jk_say (); t_row = 3; sp_s = jk_u2; jk_say ();
		t_row = 4; sp_s = jk_u3; jk_say (); t_row = 5; sp_s = jk_u4; jk_say ();
		wait_key ();
		jk_pun = jk_tan = 0;
		while (1) {
			jk_clear ();
			t_row = 2; sp_s = jk_ya; jk_say ();
			jk_score ();
			jk_sel = 0; jk_lights ();
			while (any_key ()) wait_frame ();
			ex_k = 255;
			while (1) {
				if (ex_k != jk_sel) {
					ex_k = jk_sel; jk_lights ();
					t_row = 3; t_col = 7; t_attr = 0x07; sp_s = jk_eliges; print_str ();
					sp_s = jk_name [jk_sel]; print_str ();
					sp_UpdateNow ();
				}
				wait_frame ();
				rnd ();
				if (sp_KeyPressed (ek_sp)) break;
				if (mt_held ()) { jk_pun = 2; jk_sel = jk_cpu = 0; break; }
				if (sp_KeyPressed (ek_q) && jk_sel < 2) { ++ jk_sel; sfx_play (SFX_BLIP); while (sp_KeyPressed (ek_q)) wait_frame (); }
				if (sp_KeyPressed (ek_a) && jk_sel > 0) { -- jk_sel; sfx_play (SFX_BLIP); while (sp_KeyPressed (ek_a)) wait_frame (); }
			}
			if (jk_pun < 2 || jk_sel) jk_cpu = rnd () % 3;
			t_row = 4; sp_s = jk_yo; jk_say ();
			t_row = 5; sp_s = jk_name [jk_cpu]; jk_say ();
			if (jk_cpu == jk_sel) {
				t_row = 6; sp_s = jk_emp; jk_say (); t_row = 7; sp_s = jk_tanto; jk_say (); ++ jk_pun;
			} else if (jk_cpu == (jk_sel == 2 ? 0 : jk_sel + 1)) {
				t_row = 6; sp_s = jk_tu; jk_say (); ++ jk_pun;
			} else {
				t_row = 6; sp_s = jk_gano; jk_say (); ++ jk_tan;
			}
			jk_sel = 3; jk_lights ();
			jk_score ();
			sp_UpdateNow ();
			sfx_play_wait (SFX_GOAL);
			wait_key ();
			jk_clear ();
			if (jk_pun == 3) {
				t_row = 2; sp_s = jk_w1; jk_say (); t_row = 3; sp_s = jk_w2; jk_say ();
				t_row = 4; sp_s = jk_w3; jk_say ();
				wait_key ();
				return;
			}
			if (jk_tan == 3) {
				t_row = 2; sp_s = jk_l1; jk_say (); t_row = 3; sp_s = jk_l2; jk_say ();
				if (ex_lose ()) return;
				wait_key ();
				break;
			}
		}
	}
}

/* ====================================================================== */

#include "fight.h"

void do_extern_action (unsigned char n) {
	if (over) return;                   /* (a scene lost the last life) */
	if (n >= 100) { story_play (n - 100); hud_draw (); return; }
	if (n == 1) ex_card ();
	else if (n == 2) {
		if (life < 99) ++ life;
		hud_life ();
		sfx_play (SFX_LIFE);
	} else if (n == 3) ex_tally ();
	else if (n == 4) ex_laser ();
	else if (n == 5) ex_janken ();
	else if (n == 6) ex_fight ();
}
