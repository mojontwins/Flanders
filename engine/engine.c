/*
 * TOTETE engine (Time, Objects, Triggers, Enemies, Traps, Exit)
 * A small flip-screen game engine for the ZX Spectrum 48K, grown from
 * pheng2 (the Phantomas compilation's engine, itself pheng by the Mojon
 * Twins, 2013). z88dk classic (sccz80) + splib2tc (tile mode, coloured
 * masked sprites).
 *
 * A game is a folder: config.h, gfx/ (tiles, sprites, rooms, map,
 * script), title.h, ending.h, hud.h, user.h. The tools (tools/totete)
 * make build/build_cfg.h and build/assets.h from it, then compile this
 * file with the game's folder in the include path.
 *
 * Code style: mojon-c-style (tabs; preprocessor and #asm indented as
 * code). No locals, no parameters: globals. Hot paths in assembly.
 *
 * The Amstrad CPC (TARGET_CPC, made by the tools from config.h) has its
 * own low level, cpc/cpc.h (cpcdirty, the WYZ player); the rest is the
 * same. Its memory map is there.
 *
 * Memory map (48K)
 *   24200 - ...     this binary: code, splib2, data, the display list
 *   ...   - AD_FREE stack (grows down)
 *   AD_FREE-$EFFF   splib2 block memory (NUMBLOCKS * 15)
 *   $F000 - $F100   IM2 vector table
 *   $F1F1 - $F1FF   generic ISR
 *   $F200 - $FFFF   splib2 horizontal rotation tables
 */

#include "build_cfg.h"
#ifndef TARGET_CPC
	#include <spritepack.h>
#endif
#include "config.h"
#include "config_def.h"                 /* the defaults: engine/config.def */

#define MIN_FAPS_PER_FRAME 2            /* 25 fps: two interrupts a frame */

/* collision map cells (put_tile in printer.h) */
#define C_SOLID         1
#define C_DEADLY        2
#define C_PLATFORM      3

#include "assets.h"
#include "stories.h"                    /* gfx/stories.txt (or nothing)   */

/* a room of map.txt: rooms_data index, exits L R U D, flags, baddies */
#define R_ROOM          0
#define R_EXITS         1
#define R_FLAGS         5
#define R_ENEMIES       6
#define RF_FLY          1

#ifndef TARGET_CPC
/* ====================================================================== */
/* splib2 housekeeping                                                     */
/* ====================================================================== */

void *my_malloc (uint bytes) { return sp_BlockAlloc (0); }
void *u_malloc = my_malloc;
void *u_free = sp_FreeBlock;

unsigned char isrc;                     /* interrupts since the last frame */

/* ISR hook: splib2 needs two spare bytes before it */
extern void isr (void);
#asm
		defw 0
	._isr
		ld  hl, _isrc
		inc (hl)
		jp  sfx_tick                ; the sound effect goes on (sfx_player.h)
#endasm

/* the sprites' clipping rectangle (IY for SPMoveSprAbs): the play area */
extern unsigned char clip [];
#asm
	._clip
		defb 0, 22, 0, 32
#endasm
#endif

/* ====================================================================== */
/* Globals instead of locals and parameters                                */
/*   drawing (printer.h) ... t_* sp_s s_* lp ro_*                          */
/*   player (player.h) ..... p* cm_* exit_dir dead                         */
/*   enemies.h ............. en [] en_* rnd_seed                           */
/*   script.h .............. sc_*                                          */
/*   game level ............ gi gj gk gw gp                                */
/* ====================================================================== */

unsigned char gi, gj, gk;
unsigned int  gw;
unsigned char *gp;

unsigned char t_row, t_col, t_attr, t_tile, t_num;
unsigned char *lp;
unsigned char *sp_s;
unsigned char s_n, s_f, s_x, s_y, s_c;

unsigned char cmap [768];               /* the room's collision map       */

unsigned char life;                     /* lives, or energy               */
unsigned char room;                     /* the room of map.txt (NPANT)    */
unsigned char room_n;                   /* its room in rooms_data         */
unsigned char *room_p;                  /* its entry in the map           */
unsigned char room_fly, room_hdr1;
unsigned char ex_l, ex_r, ex_u, ex_d;   /* exits: rooms, 255 none         */
unsigned char exit_dir;                 /* 1 L 2 R 3 U 4 D, 0 none        */
unsigned char dead, won, over, hit, touch, flicker;
unsigned char frame_ct;

/* the baddie touched last (EN_T, EN_X, EN_Y in the script) */
unsigned char en_t, en_x, en_y;

/* the player (player.h) */
unsigned char px, py, pstate, pfacing, pframe, pfr;
unsigned char pjt, pfi, pvx, pkpress, pfall;
unsigned char *ptab;
unsigned char p_plat;                   /* the platform it stands on      */
/* where it came into the room: it comes back there after dying */
unsigned char o_px, o_py, o_pstate, o_pfacing, o_pjt, o_pfi, o_pvx;
unsigned char *o_ptab;

#ifdef TARGET_CPC
	void __FASTCALL__ wyz_play_music (unsigned char m);
	void wyz_init (void);
	#include "cpc.h"
#endif

/* ====================================================================== */
/* Low level                                                               */
/* ====================================================================== */

unsigned char __FASTCALL__ inport (unsigned int port) {
	#asm
			ld  b, h
			ld  c, l
			in  a, (c)
			ld  l, a
			ld  h, 0
	#endasm
}

#ifndef TARGET_CPC
/* ====================================================================== */
/* Sound: sfx_player.h (at the end of this file, out of contended memory)  */
/* plays the effects of sound/sfx.txt (SFX_* in assets.h) in the time each */
/* frame leaves over. sfx_play (SFX_JUMP) from C; from assembly,           */
/* ld a, SFX_JUMP + call sfx_a (keeps BC DE HL IX IY).                     */
/* ====================================================================== */

void __FASTCALL__ sfx_play (unsigned char n);
void sfx_stop (void);
void sfx_play_wait (unsigned char n);
extern void sfx_idle_wait (void);
extern void sfx_halt (void);

#endif

void sfx_lib (void) {
	#asm
		.sfx_a
			push bc
			push de
			push hl
			ld  l, a
			ld  h, 0
			call _sfx_play
			pop hl
			pop de
			pop bc
			ret
	#endasm
}

#ifndef TARGET_CPC
/* 25 fps: until two interrupts since the last frame, the sound playing */
void wait_frame (void) {
	sfx_idle_wait ();
	isrc = 0;
}

/* wf_n interrupts (50ths of a second), the sound playing */
unsigned char wf_n;
void wait_frames (void) {
	while (wf_n --) sfx_halt ();
	isrc = 0;
}

/* keys (config.h KEY_*), Sinclair 6 7 9 8 0 and Kempston as config.h says:
   k_left k_right, k_hi (KEY_JUMP), k_lo (KEY_JUMP2), k_fire (and
   k_fire_new on the frame it is pressed) */
unsigned char k_left, k_right, k_hi, k_lo, k_fire, k_fire_new, k_fire_old;
unsigned int kc_left, kc_right, kc_jump, kc_jump2, kc_fire;
unsigned char kemp_on;

#if KEMPSTON
/* is there a Kempston interface? Without one, port 31 reads the floating
   bus: whatever the ULA is fetching (screen bytes, attributes), which can
   look like a joystick pushed (top 3 bits clear) and moves the player on
   its own. A Kempston at rest reads 0. So read the port for a few frames
   (the beam goes through border and screen several times): any read with
   one of the top 3 bits set, and there is no Kempston. */
void kemp_find (void) {
	kemp_on = 1;
	for (gw = 0; gw < 1500; ++ gw)
		if (inport (31) & 0xE0) { kemp_on = 0; return; }
}
#endif

void keys_init (void) {
	#if KEMPSTON
		kemp_find ();
	#endif
	kc_left = sp_LookupKey (KEY_LEFT);
	kc_right = sp_LookupKey (KEY_RIGHT);
	kc_jump = sp_LookupKey (KEY_JUMP);
	#if KEY_JUMP2
		kc_jump2 = sp_LookupKey (KEY_JUMP2);
	#endif
	kc_fire = sp_LookupKey (KEY_FIRE);
}

void read_keys (void) {
	k_left = sp_KeyPressed (kc_left) ? 1 : 0;
	k_right = sp_KeyPressed (kc_right) ? 1 : 0;
	k_hi = sp_KeyPressed (kc_jump) ? 1 : 0;
	#if KEY_JUMP2
		k_lo = sp_KeyPressed (kc_jump2) ? 1 : 0;
	#else
		k_lo = 0;
	#endif
	k_fire = sp_KeyPressed (kc_fire) ? 1 : 0;
	#if SINCLAIR
		gi = ~inport (0xEFFE);                  /* 0 9 8 7 6 */
		if (gi & 0x10) k_left = 1;
		if (gi & 0x08) k_right = 1;
		if (gi & 0x02) k_hi = 1;
		#if PLAYER_MODE == 1 || (PLAYER_MODE == 3 && JUMP_KEYS == 2)
			if (gi & 0x04) k_lo = 1;
		#endif
		if (gi & 0x01) k_fire = 1;
	#endif
	#if KEMPSTON
		gi = kemp_on ? inport (31) : 0xFF;      /* only if one was found */
		if (!(gi & 0xE0)) {
			if (gi & 0x01) k_right = 1;
			if (gi & 0x02) k_left = 1;
			if (gi & 0x08) k_hi = 1;
			#if PLAYER_MODE == 1 || (PLAYER_MODE == 3 && JUMP_KEYS == 2)
				if (gi & 0x04) k_lo = 1;
			#endif
			if (gi & 0x10) k_fire = 1;
		}
	#endif
	if (k_left && k_right) k_left = k_right = 0;
	k_fire_new = k_fire && !k_fire_old;
	k_fire_old = k_fire;
}

unsigned char any_key (void) {
	return ((inport (0x00FE) & 0x1F) != 0x1F);
}

/* wait for a key (after the keys are released) */
void wait_key (void) {
	while (any_key ()) sfx_halt ();
	while (!any_key ()) sfx_halt ();
}
#endif

/* ====================================================================== */
/* The engine                                                              */
/* ====================================================================== */

void hud_life (void);
#include "printer.h"
#include "tprops.h"
#include "player.h"
#include "enemies.h"
#include "script.h"
#ifndef TARGET_CPC
	#ifdef HAS_TITLE_SONG               /* bt_loop (title_song) for title.h; */
		#define BT_ENTRY_ONLY           /* the player itself at the end */
		#include "beeptune.h"
		#undef BT_ENTRY_ONLY
	#endif
/* the title song until a key (or just the key, without one) */
void title_music (void) {
	#ifdef HAS_TITLE_SONG
		bt_loop (title_song);
	#else
		wait_key ();
	#endif
}
#endif

/* the screen (rows 0-23) blank in colour t_attr */
void cls_all (void) {
	cls_area ();
	for (t_row = 22; t_row < 24; ++ t_row)
		for (t_col = 0; t_col < 32; ++ t_col) {
			#asm
					xor a
					call pr_raw
			#endasm
		}
}

/* the string sp_s typed from (t_row, t_col), a tick a letter; past column
   31 it goes on at column 0 of the next row (strings come padded to
   their lines) */
void type_text (void) {
	while (*sp_s) {
		t_tile = *sp_s ++ - 32; put_raw ();
		if (++ t_col == 32) { t_col = 0; ++ t_row; }
		sp_UpdateNow ();
		#ifdef SFX_TICK
			sfx_play (SFX_TICK);
		#endif
		wf_n = 2; wait_frames ();
	}
}

#ifdef USE_STORIES
	#include "story.h"                  /* story_play (n): gfx/stories.txt */
#endif

#if MSPRITES
	#include "msprite.h"                /* metasprites for the game's code */
#endif

/* the game's own files */
#include "hud.h"
#include "user.h"
#ifdef USE_A_E5
	#include "extern.h"                 /* EXTERN n: do_extern_action (n) */
#endif
#ifdef STORY_TITLE                      /* a story instead of title.h      */
void title (void) {
	story_play (STORY_TITLE);
	wait_key ();
	rnd_seed = 0x5A3C + frame_ct;
}
#else
	#include "title.h"
#endif
#if defined (STORY_WON) && defined (STORY_OVER)
#else
	#include "ending.h"                 /* (the ones no story does)        */
#endif

/* ====================================================================== */
/* A game                                                                  */
/* ====================================================================== */

/* the room `room` of the map: its entry, exits, flags, baddies; draws it,
   runs ENTERING ANY and ENTERING SCREEN n */
void room_enter (void) {
	#ifdef USE_A_E7
		st_dirty = 0;
	#endif
	gp = (unsigned char *) map_off [room];
	room_p = gp;
	room_n = room_p [R_ROOM];
	ex_l = room_p [R_EXITS];
	ex_r = room_p [R_EXITS + 1];
	ex_u = room_p [R_EXITS + 2];
	ex_d = room_p [R_EXITS + 3];
	room_fly = room_p [R_FLAGS] & RF_FLY;
	spr_hide_all ();
	sp_UpdateNow ();
	room_draw ();
	gp = room_p + R_ENEMIES;
	enemies_init ();
	enemies_colour ();
	/* where the player came in */
	o_px = px; o_py = py; o_pstate = pstate; o_pfacing = pfacing;
	o_pjt = pjt; o_pfi = pfi; o_pvx = pvx; o_ptab = ptab;
	exit_dir = 0;
	script_entering ();
}

void player_restore (void) {
	px = o_px; py = o_py; pstate = o_pstate; pfacing = o_pfacing;
	pjt = o_pjt; pfi = o_pfi; pvx = o_pvx; ptab = o_ptab;
	if (pstate == P_RISE) { pstate = P_FALL; pfi = 0; }
	pfall = 0;
}

/* the player's sprite: flickers while flicker counts */
void player_draw (void) {
	s_n = 0;
	if (flicker && (frame_ct & 2)) spr_hide ();
	else {
		s_f = pfr; s_x = px; s_y = py; spr_put ();
	}
}

/* the player is hurt (a baddie, a deadly cell), as DAMAGE_MODE says:
   1 lives: dead (ON_HIT 1: back where it came into the room) or (ON_HIT
   2) a life less and flickering where it is; 2 energy: drained */
void damage (void) {
	if (flicker) return;
	#if DAMAGE_MODE == 2
		if (life > ENERGY_DRAIN) life -= ENERGY_DRAIN; else { life = 0; over = 1; }
		hud_life ();
		sfx_play (SFX_HIT);
	#elif ON_HIT == 2
		sfx_play (SFX_HIT);
		if (-- life == 0) over = 1;
		hud_life ();
		flicker = FLICKER_FRAMES;
	#else
		dead = 1;
	#endif
}

/* a baddie touched the player (enemies_hit set hit, en_t, en_x, en_y):
   PLAYER HIT runs; unless it did OVERRIDE HIT, the damage */
void on_hit (void) {
	if (flicker) return;
	#ifdef HAS_S_HIT
		sc_override = 0;
		sc_sec = 3; script_run ();
		if (sc_override) return;
	#endif
	damage ();
}

/* lost a life (or a lot of energy) where you stand: back where you came
   into the room; 1 if it was the last */
unsigned char die (void) {
	sfx_play (SFX_DIE);
	#ifdef HAS_DEAD_FRAME
		s_n = 0; s_f = 5 + pfacing; s_x = px; s_y = py; spr_put ();
		sp_UpdateNow ();
	#endif
	for (gi = 0; gi < 8; ++ gi) {
		sp_Border (gi & 7);
		wf_n = 3; wait_frames ();
	}
	sp_Border (BORDER_COLOUR);
	#if DAMAGE_MODE == 2
		gi = ENERGY_DRAIN << 3;
		if (life > gi) life -= gi; else return 1;
	#else
		if (-- life == 0) return 1;
	#endif
	hud_life ();
	player_restore ();
	flicker = FLICKER_FRAMES;
	dead = 0;
	gp = room_p + R_ENEMIES;            /* the baddies start again too */
	enemies_init ();
	room_draw ();                       /* the toggles back as drawn */
	script_entering ();                 /* and what the script drew */
	return 0;
}

/* 1 = won, 0 = game over */
unsigned char play (void) {
	#if DAMAGE_MODE == 2
		life = ENERGY;
	#else
		life = LIVES;
	#endif
	room = START_ROOM;
	px = START_X; py = START_Y;
	pstate = P_FALL; pfi = 0; pvx = 0; pfacing = 0; pframe = 0; pkpress = 1; pfall = 0;
	pjt = 0; ptab = JUMP_TAB_DEFAULT;
	flicker = 0; won = over = 0;
	script_init ();

	t_attr = 0x07; cls_all ();
	hud_draw ();
	#if ITEMS
		items_show ();
	#endif
	s_n = 0; s_c = 0x80 | PLAYER_INK; spr_colour ();
	#ifdef HAS_S_GAME
		sc_sec = 0; script_run ();
		if (sc_warp) {
			sc_warp = 0;
			room = sc_warp_n; px = sc_warp_x; py = sc_warp_y;
		}
	#endif

	while (1) {
		room_enter ();
		dead = 0;
		while (1) {
			wait_frame ();
			++ frame_ct;
			if (flicker) -- flicker;
			read_keys ();
			enemies_move ();
			#ifdef HAS_S_FRAME
				sc_sec = 4; script_run ();
			#endif
			user_frame ();
			player_move ();
			tiles_tick ();
			if (!exit_dir && !dead) {
				touch = hit = 0;
				player_touch ();
				enemies_hit ();
				if (hit) on_hit ();
				else if (touch) damage ();
			}
			if (k_fire_new) script_fire ();
			enemies_draw ();
			player_draw ();
			sp_UpdateNow ();

			if (won || over) {              /* (a story may follow: no sprites) */
				spr_hide_all ();
				return won;
			}
			#ifdef USE_A_E7
				if (st_dirty) {             /* a STORY in the room: the room back */
					st_dirty = 0;
					if (!sc_warp) {
						t_attr = 0x07; cls_all ();
						hud_draw ();
						#if ITEMS
							items_show ();
						#endif
						room_draw ();
					}
				}
			#endif
			if (sc_warp) {
				sc_warp = 0;
				room = sc_warp_n; px = sc_warp_x; py = sc_warp_y;
				pstate = P_FALL; pfi = 0; pvx = 0; pfall = 0;
				break;
			}
			if (dead) {
				if (die ()) return 0;
				continue;
			}
			if (exit_dir) {
				if (exit_dir == 1) { room = ex_l; px = 240; }
				else if (exit_dir == 2) { room = ex_r; px = 0; }
				else if (exit_dir == 3) { room = ex_u; py = 160; }
				else { room = ex_d; py = 0; }
				break;
			}
		}
	}
}

/* ====================================================================== */
/* Main                                                                    */
/* ====================================================================== */

void main (void) {
#ifdef TARGET_CPC
	#asm
			di
			ld  sp, $C000
	#endasm
	cpc_init ();
	wyz_init ();
	wyz_play_music (1);                         /* the silent song: effects */
	sp_Border (BORDER_COLOUR);
	keys_init ();
#else
	#asm
			di
	#endasm
	sp_AddMemory (0, NUMBLOCKS, 14, AD_FREE);   /* before sp_RegisterHook! */
	sp_InitIM2 (0xf1f1);
	sp_CreateGenericISR (0xf1f1);
	sp_RegisterHook (255, isr);
	gp = tiles;                                 /* (only the tiles in use) */
	for (gi = 0; gi < NTILES_USED; ++ gi) {
		sp_TileArray (tiles_idx [gi], gp);
		gp += 8;
	}
	sp_Initialize (INK_WHITE | PAPER_BLACK, 0);
	sp_Border (BORDER_COLOUR);
	for (s_n = 0; s_n < NSPR; ++ s_n) spr_create ();
	keys_init ();
	#asm
			ei
	#endasm
#endif

	while (1) {
		title ();
		if (play ()) {
			#ifdef STORY_WON
				story_play (STORY_WON); wait_key ();
			#else
				ending_won ();
			#endif
		} else {
			#ifdef STORY_OVER
				story_play (STORY_OVER); wait_key ();
			#else
				ending_over ();
			#endif
		}
	}
}

#ifdef TARGET_CPC
	#include "wyz.h"
#else
/* last: the sound players' timing loops as high in memory as they get,
   out of contended memory (0x4000-0x7FFF), where the ULA slows the CPU by
   a varying amount and the notes come out out of tune and noisy. In a
   small game the code may still end below 0x8000: then the tools build it
   again with SOUND_PAD bytes of padding here (build/snd_pad.h) */
	#include "snd_pad.h"                /* SOUND_PAD: the tools set it */
	#if SOUND_PAD
		#asm
			defs SOUND_PAD              ; (the code below at 0x8000)
		#endasm
	#endif
	#asm
		._snd_start
	#endasm
	#ifdef HAS_TITLE_SONG
		#define BT_BODY_ONLY            /* the title song's player */
		#include "beeptune.h"
	#endif
	#include "sfx_player.h"
#endif
