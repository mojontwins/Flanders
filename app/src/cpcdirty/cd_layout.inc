; cpcdirty - dirty cell renderer for the Amstrad CPC (no superbuffer)
; Copyleft 2026 The Mojon Twins
;
; cd_layout.inc - fixed memory layout (the 12K at 9000-BFFF) and the
; constants every module takes from the game (see cpcdirty.h).
;
;   This is the TOTETE build: a 32 x 22 cell viewport (the original one,
;   for MK1, is 30 x 20).
;   9000 CD_PAT      256 patterns x 16 bytes (2 bytes x 8 lines)
;   A000 CD_ROWBUF   32 cells, one every 32 bytes (the row being composed)
;   A400 CD_BUCKET   22 x 64: dirty columns of each row, $FF sentinel
;   AA00 CD_ROWD     22 per-row dirty counts
;   AB00 CD_ROWINT   22: interrupts after the 3rd one of a frame by which the
;                    beam has drawn row r
;   AC00 CD_ROWSN    22: sprites crossing row r
;   AD00 CD_ROWSPR   22 x 8: low bytes of their CDK_SPRT records
;   AE00 CD_ROWTAB   22 x 4: TMAP + r*32 (word), screen address of row r (word)
;   AE80 ...         variables
;   AF00 CD_TMAP     32 x 22 pattern numbers
;   B1C0 ...         more variables (to B1F7)
;   then, from the game (they depend on the mode): CDK_CACHE, CDK_SPRT,
;   CDK_MLUT (masked modes), CDK_DIRTY, CDK_FREE.

	defc CD_W 			= 32 		; viewport cells across (TOTETE: 32 x 22)
	defc CD_H 			= 22 		; viewport cell rows

	defc CD_PAT 		= $9000
	defc CD_ROWBUF 		= $A000
	defc CD_BUCKET 		= $A400 	; 64 bytes a row: 32 columns + sentinel
	defc CD_ROWD 		= $AA00
	defc CD_ROWINT 		= $AB00
	defc CD_ROWSN 		= $AC00
	defc CD_ROWSPR 		= $AD00
	defc CD_ROWTAB 		= $AE00
	defc CD_CUR_R 		= $AE80
	defc CD_FL_BK 		= $AE82
	defc CD_ROW_D 		= $AE84
	defc CD_ROW_SCR 	= $AE86
	defc CD_SAVESP 		= $AE88
	defc CD_OR_K 		= $AE8A
	defc CD_OR_3COL 	= $AE8B
	defc CD_OR_ENTRY 	= $AE8C
	defc CD_MR_R 		= $AE8E
	defc CD_GEN 		= $AE8F
	defc CD_INTC0 		= $AE90
	defc CD_FULLREC 	= $AE98
	defc CD_CELLREC 	= $AEA4
	defc CD_OR_K2 		= $AEAC
	defc CD_OR_JP 		= $AEAD 	; jp <the mode's row composer>, set by cd_init_*
	defc CD_TMP 		= $AEB0 	; 8 bytes
	defc CD_TMAP 		= $AF00 	; 32 x 22 = 704 bytes, to B1BF

	defc CD_KEY_SP 		= $B1C0 	; frame of each cache (16 words)
	defc CD_KEY_PH 		= $B1E0 	; phase of each cache (16 bytes)
	defc CD_SPR_EMPTY 	= $B1F0 	; word: the frame that means "hidden"
	defc CD_BLANK 		= $B1F2 	; word: what pattern 0 cells are filled with
	defc CD_GEOMP 		= $B1F6 	; word: geometry table (planar mode 0)

	defc CD_RECSZ 		= 16 		; sprite record size (CDK_SPRT)

	; From the game (cpcdirty.h writes them):
	XREF CDK_NSPR 		; sprites (records in the sprite list), 1-16
	XREF CDK_SPR_LIST 	; sprite list: CDK_NSPR x 16 bytes, +0 frame (word),
						; +8 x, +9 y (pixels of the mode, screen relative)
	XREF CDK_VPX 		; viewport position, chars (2 bytes) from the left
	XREF CDK_VPY 		; viewport position, char rows from the top
	XREF CDK_SCRW 		; bytes per screen line: 64 (MK1, CRTC R1 = 32) or 80
	XREF CDK_SCRH 		; screen lines (cd_screen_copy): 192 or 200
	XREF CDK_CACHE 		; sprite caches
	XREF CDK_SPRT 		; sprite records, page aligned
	XREF CDK_DIRTY 		; 32 x 22 generation stamps
	XREF CDK_FREE 		; first free byte above
