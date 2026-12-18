/*
 * TOTETE engine - script.h
 * The interpreter of gfx/script.txt (compiled by tools/scc.c: the
 * bytecode is described there). Only the conditions and actions the
 * script uses are compiled (USE_C_xx, USE_A_xx in assets.h).
 *
 *   script_init       flags [] = 0
 *   script_run        runs the section sc_sec (if the script has it)
 *   script_entering   ENTERING ANY, then ENTERING SCREEN room
 *   script_fire       PRESS FIRE AT ANY, then PRESS FIRE AT room
 *
 * Section ids: 0 entering game, 1 entering any, 2 fire at any, 3 player
 * hit, 4 on every frame, 5 + 2n entering screen n, 6 + 2n fire at n.
 *
 * What the script asks the engine to do: sc_warp (WARP TO: sc_warp_n, x,
 * y, done after the frame), sc_override (OVERRIDE HIT), won, over.
 *
 * The inventory (ITEMS slots, config.h): items [], 0 = EMPTY. items_show
 * draws it (each change, and with the HUD): item n with the 4 tiles from
 * ITEM_CHAR + (n - 1) x 4, at ITEMS_X, ITEMS_Y, a slot every ITEMS_STEP
 * columns; ITEMS_X 255: the game's hud_items () draws it instead.
 */

unsigned char sc_sec, sc_override, sc_warp, sc_warp_n, sc_warp_x, sc_warp_y;

#if ITEMS
unsigned char items [8];

#if ITEMS_X == 255
void hud_items (void);                  /* the game's hud.h */
void items_show (void) { hud_items (); }
#else
void items_show (void) {
	#asm
			ld  a, ITEM_ATTR
			ld  (_t_attr), a
			ld  hl, _items
			ld  bc, ITEMS * 256 + ITEMS_X   ; B slots, C the column
		.is_slot
			push bc
			push hl
			ld  a, c
			ld  (_t_col), a
			ld  a, ITEMS_Y
			ld  (_t_row), a
			ld  a, (hl)
			ld  d, a                    ; D: from tile to tile (EMPTY: 0)
			or  a
			jr  z, is_tiles
			dec a
			add a, a
			add a, a
			add a, ITEM_CHAR
			ld  d, 1
		.is_tiles
			ld  e, a                    ; E: the tile
			call is_two
			ld  hl, _t_row
			inc (hl)
			ld  hl, _t_col
			dec (hl)
			dec (hl)
			call is_two
			pop hl
			pop bc
			inc hl
			ld  a, c
			add a, ITEMS_STEP
			ld  c, a
			djnz is_slot
			ret
		; tiles E and E + D at t_col and t_col + 1 (E, t_col go on)
		.is_two
			call is_one
		.is_one
			push de
			ld  a, e
			call pr_raw
			pop de
			ld  a, e
			add a, d
			ld  e, a
			ld  hl, _t_col
			inc (hl)
	#endasm
}
#endif
#endif

#ifdef USE_SCRIPT

#ifndef MAX_FLAGS
	#define MAX_FLAGS 32
#endif

unsigned char flags [MAX_FLAGS];
unsigned char *sc_pc;                   /* where the interpreter reads    */
unsigned int sc_sp;                     /* the stack, for BREAK           */
unsigned char sc_pi;                    /* the variable an action writes  */
#ifdef USE_A_32
unsigned char sc_iobj [7];              /* DRAW ITEM: a room object       */
#endif

void script_init (void) {
	for (gi = 0; gi < MAX_FLAGS; ++ gi) flags [gi] = 0;
	#if ITEMS
		for (gi = 0; gi < 8; ++ gi) items [gi] = 0;
	#endif
	sc_warp = 0;
}

void script_lib (void) {
	#asm
		; A = the operand at sc_pc (sc_pc goes past it). 0-254 a number; FF
		; and an operand: the variable it numbers. Uses DE HL.
		.sc_val
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			cp  $FF
			ret nz
			call sc_val
			call sc_addr
			ld  a, (hl)
			ret

		; HL = the address of variable A: 0-127 a flag, 80-88 the engine variables
		; NPANT PX PY LIFE EN_T EN_X EN_Y HDR1 RAIN, FE SLOT (its slot: the
		; next operand). Uses DE.
		.sc_addr
	#if ITEMS
			cp  $FE
			jr  z, sca_slot
	#endif
			bit 7, a
			jr  nz, sca_eng
			and MAX_FLAGS - 1
			ld  e, a
			ld  d, 0
			ld  hl, _flags
			add hl, de
			ret
		.sca_eng
			and 15
			add a, a
			ld  e, a
			ld  d, 0
			ld  hl, sc_vars
			add hl, de
			ld  a, (hl)
			inc hl
			ld  h, (hl)
			ld  l, a
			ret
		.sc_vars
			defw _room, _px, _py, _life, _en_t, _en_x, _en_y, _room_hdr1, _rain_n
	#ifdef SC_EN_I
			defw _en_i
	#endif
	#if defined (USE_C_2C) || defined (USE_A_33) || defined (USE_A_34)
		; A = bit A (0-7) set: 1, 2, 4 ... 128. Uses B.
		.sc_mask
			and 7
			ld  b, a
			ld  a, 1
			ret z
		.scm_next
			add a, a
			djnz scm_next
			ret
	#endif
	#if ITEMS
		.sca_slot
			call sc_val
			and 7
			ld  e, a
			ld  d, 0
			ld  hl, _items
			add hl, de
			ret

		; Z if A is in one of the ITEMS slots (HL: that slot), NZ if not.
		; Uses B HL.
		.sc_find
			ld  hl, _items
			ld  b, ITEMS
		.scf_next
			cp  (hl)
			ret z
			inc hl
			djnz scf_next
			ret
	#endif

		; a section at HL: clauses (LEN, conditions, FF, actions, FF) up to 00
		.sc_section
			ld  a, (hl)
			or  a
			ret z
			inc hl
			ld  e, a
			ld  d, 0
			push hl
			add hl, de                  ; HL = the next clause
			ex  (sp), hl
			ld  (_sc_pc), hl
		.scs_cond
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			cp  $FF
			jr  z, scs_act
			call sc_cond
			or  a
			jr  nz, scs_cond
			pop hl                      ; false: the next clause
			jr  sc_section
		.scs_act
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			cp  $FF
			jr  z, scs_done
			call sc_act
			jr  scs_act
		.scs_done
			pop hl
			jr  sc_section

		; C = the first operand, B = the second, flags = cp C, B
		.sc_two
			call sc_val
			ld  c, a
			call sc_val
			ld  b, a
			ld  a, c
			cp  b
			ret

		.sc_true
			ld  a, 1
			ret
		.sc_false
			xor a
			ret

		; ------------------------------------------------ the conditions
		; condition A: A = 1 true, 0 false
		.sc_cond
	#ifdef USE_C_01
			cp  $01                     ; A = B
			jr  nz, scc_n01
			call sc_two
			jp  z, sc_true
			jp  sc_false
		.scc_n01
	#endif
	#ifdef USE_C_02
			cp  $02                     ; A < B
			jr  nz, scc_n02
			call sc_two
			jp  c, sc_true
			jp  sc_false
		.scc_n02
	#endif
	#ifdef USE_C_03
			cp  $03                     ; A >= B
			jr  nz, scc_n03
			call sc_two
			jp  nc, sc_true
			jp  sc_false
		.scc_n03
	#endif
	#ifdef USE_C_04
			cp  $04                     ; A <> B
			jr  nz, scc_n04
			call sc_two
			jp  nz, sc_true
			jp  sc_false
		.scc_n04
	#endif
	#ifdef USE_C_21
			cp  $21                     ; PLAYER IN_X (A, B): A <= px <= B
			jr  nz, scc_n21
			call sc_two
			ld  hl, _px
			jr  scc_in
		.scc_n21
	#endif
	#ifdef USE_C_22
			cp  $22                     ; PLAYER IN_Y (A, B): A <= py <= B
			jr  nz, scc_n22
			call sc_two
			ld  hl, _py
			jr  scc_in
		.scc_n22
	#endif
	#ifdef USE_C_23
			cp  $23                     ; PLAYER AT (X, Y): covers that cell
			jp  nz, scc_n23
			call sc_two
			ld  a, (_px)                ; px >> 3 <= X <= (px + 15) >> 3
			call scc_cells
			jp  c, sc_false
			ld  c, b
			ld  a, (_py)
			call scc_cells
			jp  c, sc_false
			jp  sc_true
		; carry if column / row C is not within A >> 3 .. (A + 15) >> 3
		.scc_cells
			ld  e, a
			rrca
			rrca
			rrca
			and 31
			ld  d, a
			ld  a, c
			cp  d
			ret c
			ld  a, e
			add a, 15
			rrca
			rrca
			rrca
			and 31
			cp  c
			ret
		.scc_n23
	#endif
	#ifdef USE_C_24
			cp  $24                     ; PLAYER FALLING
			jr  nz, scc_n24
			ld  a, (_pstate)
			cp  P_FALL
			jp  z, sc_true
			jp  sc_false
		.scc_n24
	#endif
	#ifdef USE_C_25
			cp  $25                     ; PLAYER NOT_FALLING
			jr  nz, scc_n25
			ld  a, (_pstate)
			cp  P_FALL
			jp  nz, sc_true
			jp  sc_false
		.scc_n25
	#endif
	#ifdef USE_C_26
			cp  $26                     ; PLAYER STILL: no key pressed
			jr  nz, scc_n26
			ld  a, (_k_left)
			ld  hl, _k_right
			or  (hl)
			ld  hl, _k_hi
			or  (hl)
			ld  hl, _k_lo
			or  (hl)
			jp  z, sc_true
			jp  sc_false
		.scc_n26
	#endif
	#ifdef USE_C_27
			cp  $27                     ; BLOCK AT (X, Y): a push block
			jr  nz, scc_n27             ; has its top left corner there
			call sc_two
			ld  a, c
			ld  (_t_col), a
			ld  a, b
			ld  (_t_row), a
			call tp_cmap
			ld  a, (hl)
			and $CC
			cp  $CC
			jp  z, sc_true
			jp  sc_false
		.scc_n27
	#endif
	#ifdef USE_C_28
			cp  $28                     ; PLAYER HAS X
			jr  nz, scc_n28
			call sc_val
			call sc_find
			jp  z, sc_true
			jp  sc_false
		.scc_n28
	#endif
	#ifdef USE_C_29
			cp  $29                     ; PLAYER HASNT X
			jr  nz, scc_n29
			call sc_val
			call sc_find
			jp  nz, sc_true
			jp  sc_false
		.scc_n29
	#endif
	#ifdef USE_C_2A
			cp  $2A                     ; SLOTS FREE: an EMPTY slot
			jr  nz, scc_n2a
			xor a
			call sc_find
			jp  z, sc_true
			jp  sc_false
		.scc_n2a
	#endif
	#ifdef USE_C_2B
			cp  $2B                     ; NOT SLOTS FREE
			jr  nz, scc_n2b
			xor a
			call sc_find
			jp  nz, sc_true
			jp  sc_false
		.scc_n2b
	#endif
	#ifdef USE_C_2C
			cp  $2C                     ; BIT F, N
			jr  nz, scc_n2c
			call sc_val
			ld  c, a
			call sc_val
			call sc_mask
			and c
			jp  nz, sc_true
			jp  sc_false
		.scc_n2c
	#endif
			jp  sc_true                 ; F0 TRUE

	#if defined (USE_C_21) || defined (USE_C_22)
		; C <= (HL) <= B
		.scc_in
			ld  a, (hl)
			cp  c
			jp  c, sc_false
			ld  a, b
			cp  (hl)
			jp  c, sc_false
			jp  sc_true
	#endif

		; --------------------------------------------------- the actions
		; action A
		.sc_act
	#if defined (USE_A_00) || defined (USE_A_01) || defined (USE_A_02)
			cp  3                       ; P = V, P += V, P -= V
			jr  nc, sca_n00
			ld  c, a
			ld  hl, (_sc_pc)            ; the place: FF, the variable
			inc hl
			ld  (_sc_pc), hl
			push bc
			call sc_val
			ld  (_sc_pi), a
			call sc_addr
			pop bc
			push hl
			push bc
			call sc_val
			pop bc
			pop hl
			ld  b, a
			ld  a, c
			or  a
			jr  nz, sca_add
			ld  (hl), b
			jr  sca_wrote
		.sca_add
			dec a
			ld  a, (hl)
			jr  nz, sca_sub
			add a, b
			jr  sca_store
		.sca_sub
			sub b
		.sca_store
			ld  (hl), a
		.sca_wrote
			ld  a, (_sc_pi)             ; LIFE: the HUD too
	#if ITEMS
			cp  $FE                     ; (a SLOT: the inventory)
			jp  z, _items_show
	#endif
	#ifdef SC_EN_WRITE
			cp  $84                     ; EN_T: the baddie EN_I too (OFF,
			jr  z, sca_ent              ; 0: none, hidden and harmless)
			cp  $89                     ; EN_I: EN_T EN_X EN_Y from that one
			jr  z, sca_eni
	#endif
			cp  $83
			ret nz
			jp  _hud_life
	#ifdef SC_EN_WRITE
		.sca_ent
			call sca_enp
			ret nc
			ld  a, (_en_t)
			ld  (hl), a
			ret
		.sca_eni
			call sca_enp
			ret nc
			ld  a, (hl)
			ld  (_en_t), a
			inc hl
			ld  a, (hl)
			ld  (_en_x), a
			inc hl
			ld  a, (hl)
			ld  (_en_y), a
			ret
		; HL = the record of baddie EN_I (its EN_T); NC if there is none
		.sca_enp
			ld  a, (_en_i)
			cp  MAX_ENEMIES
			ret nc
			add a, a
			add a, a
			add a, a
			add a, a
			ld  e, a
			ld  d, 0
			ld  hl, _en
			add hl, de
			scf
			ret
	#endif
		.sca_n00
	#endif
	#ifdef USE_A_20
			cp  $20                     ; DRAW: a roomed object
			jr  nz, sca_n20
			ld  hl, (_sc_pc)
			ld  (_lp), hl
			call _room_object
			ld  hl, (_lp)
			ld  (_sc_pc), hl
			ret
		.sca_n20
	#endif
	#ifdef USE_A_30
			cp  $30                     ; ADD ITEM X: in the first EMPTY slot
			jr  nz, sca_n30
			call sc_val
			ld  c, a
			xor a
			call sc_find
			ret nz                      ; (none: up to the script)
			ld  (hl), c
			jp  _items_show
		.sca_n30
	#endif
	#ifdef USE_A_31
			cp  $31                     ; REMOVE ITEM X: its first slot
			jr  nz, sca_n31
			call sc_val
			call sc_find
			ret nz
			ld  (hl), 0
			jp  _items_show
		.sca_n31
	#endif
	#if defined (USE_A_33) || defined (USE_A_34)
			cp  $33                     ; SET P, N / RESET P, N
			jr  c, sca_n33
			cp  $35
			jr  nc, sca_n33
			ld  c, a
			ld  hl, (_sc_pc)            ; the place: FF, the variable
			inc hl
			ld  (_sc_pc), hl
			push bc
			call sc_val
			ld  (_sc_pi), a
			call sc_addr
			push hl
			call sc_val
			call sc_mask
			pop hl
			pop bc
			ld  b, a
			ld  a, c
			cp  $33
			ld  a, (hl)
			jr  nz, scs_reset
			or  b
			ld  (hl), a
			ret
		.scs_reset
			ld  c, a
			ld  a, b
			cpl
			and c
			ld  (hl), a
			ret
		.sca_n33
	#endif
	#ifdef USE_A_32
			cp  $32                     ; DRAW ITEM X, Y, N, ATTR: a room
			jr  nz, sca_n32             ; object, figure 2 x 2 (EMPTY:
			call sc_val                 ; a rect of tile 0)
			ld  (_sc_iobj), a
			inc a
			ld  (_sc_iobj + 5), a
			call sc_val
			ld  (_sc_iobj + 1), a
			inc a
			ld  (_sc_iobj + 6), a
			call sc_val
			ld  b, 1
			or  a
			jr  z, scd_empty
			dec a
			add a, a
			add a, a
			add a, ITEM_CHAR
			ld  b, $89
		.scd_empty
			ld  (_sc_iobj + 3), a
			ld  a, b
			ld  (_sc_iobj + 2), a
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			ld  (_sc_iobj + 4), a
			ld  hl, _sc_iobj
			ld  (_lp), hl
			jp  _room_object
		.sca_n32
	#endif
	#ifdef USE_A_6D
			cp  $6D                     ; WARP TO N, X, Y
			jr  nz, sca_n6d
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			ld  (_sc_warp_n), a
			call sc_val
			ld  (_sc_warp_x), a
			call sc_val
			ld  (_sc_warp_y), a
			ld  a, 1
			ld  (_sc_warp), a
			ret
		.sca_n6d
	#endif
	#ifdef USE_A_E0
			cp  $E0                     ; SOUND N
			jr  nz, sca_ne0
			call sc_val
			ld  l, a
			ld  h, 0
			jp  _sfx_play
		.sca_ne0
	#endif
	#ifdef USE_A_E1
			cp  $E1                     ; SHOW
			jp  z, SPUpdateNow
	#endif
	#ifdef USE_A_E3
			cp  $E3                     ; TEXT X, Y, ATTR, "..."
			jr  nz, sca_ne3
			ld  hl, (_sc_pc)
			ld  a, (hl)
			ld  (_t_col), a
			inc hl
			ld  a, (hl)
			ld  (_t_row), a
			inc hl
			ld  a, (hl)
			ld  (_t_attr), a
			inc hl
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			inc hl
			ld  (_sc_pc), hl
			ld  hl, _script_texts
			add hl, de
			ld  (_sp_s), hl
			jp  _print_str
		.sca_ne3
	#endif
	#ifdef USE_A_E4
			cp  $E4                     ; PAUSE N
			jr  nz, sca_ne4
			call sc_val
			ld  (_wf_n), a
			jp  _wait_frames
		.sca_ne4
	#endif
	#ifdef USE_A_E5
			cp  $E5                     ; EXTERN N: do_extern_action (N)
			jr  nz, sca_ne5             ; (the game extern.h)
			call sc_val
			ld  l, a
			ld  h, 0
			push hl
			call _do_extern_action
			pop hl
			ret
		.sca_ne5
	#endif
	#ifdef USE_A_E7
			cp  $E7                     ; STORY N (gfx/stories.txt)
			jr  nz, sca_ne7
			ld  hl, (_sc_pc)
			ld  a, (hl)
			inc hl
			ld  (_sc_pc), hl
			ld  l, a
			ld  h, 0
			push hl
			call _story_play
			pop hl
			ld  a, 1
			ld  (_st_dirty), a
			ret
		.sca_ne7
	#endif
	#ifdef USE_A_E6
			cp  $E6                     ; RESPAWN: the baddie that just
			jr  nz, sca_ne6             ; touched the player starts again
			ld  ix, (_en_hitp)
			jp  en_respawn
		.sca_ne6
	#endif
	#ifdef USE_A_F5
			cp  $F5                     ; DIE: a life lost, as if hit
			jr  nz, sca_nf5
			ld  a, 1
			ld  (_dead), a
			ret
		.sca_nf5
	#endif
	#ifdef USE_A_F0
			cp  $F0                     ; WIN GAME
			jr  nz, sca_nf0
			ld  a, 1
			ld  (_won), a
			ret
		.sca_nf0
	#endif
	#ifdef USE_A_F1
			cp  $F1                     ; GAME OVER
			jr  nz, sca_nf1
			ld  a, 1
			ld  (_over), a
			ret
		.sca_nf1
	#endif
	#ifdef USE_A_F2
			cp  $F2                     ; BREAK: out of script_run
			jr  nz, sca_nf2
			ld  hl, (_sc_sp)
			ld  sp, hl
			ret
		.sca_nf2
	#endif
	#ifdef USE_A_F3
			cp  $F3                     ; OVERRIDE HIT
			jr  nz, sca_nf3
			ld  a, 1
			ld  (_sc_override), a
			ret
		.sca_nf3
	#endif
	#ifdef USE_A_F4
			cp  $F4                     ; CALL: a SUB
			ret nz
			ld  hl, (_sc_pc)
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			inc hl
			push hl
			ld  hl, _script_data
			add hl, de
			call sc_section
			pop hl
			ld  (_sc_pc), hl
	#endif
			ret
	#endasm
}

/* runs the section sc_sec, if there is one */
void script_run (void) {
	#asm
			ld  (_sc_sp), sp            ; BREAK comes back here
			ld  a, (_sc_sec)
			ld  c, a
			ld  hl, _script_index
		.sr_find
			ld  a, (hl)
			cp  $FF
			ret z
			inc hl
			ld  e, (hl)
			inc hl
			ld  d, (hl)
			inc hl
			cp  c
			jr  nz, sr_find
			ld  hl, _script_data
			add hl, de
			jp  sc_section
	#endasm
}

void script_entering (void) {
	#ifdef HAS_S_ANY
		sc_sec = 1; script_run ();
	#endif
	#ifdef HAS_S_SCREEN
		sc_sec = 5 + room + room; script_run ();
	#endif
}

void script_fire (void) {
	#ifdef HAS_S_FIRE
		sc_sec = 2; script_run ();
	#endif
	#ifdef HAS_S_FIRE_N
		sc_sec = 6 + room + room; script_run ();
	#endif
}

#else

void script_init (void) { sc_warp = 0; }
void script_run (void) { }
void script_entering (void) { }
void script_fire (void) { }

#endif
