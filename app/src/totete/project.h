/*
 * TOTETE tools - project.h
 * A game project as the tools see it: config.h, gfx/ (tiles, sprites,
 * rooms, map, script), and what the converter makes of them for the
 * engine (build/assets.h, build/build_cfg.h).
 */
#ifndef TOTETE_PROJECT_H
#define TOTETE_PROJECT_H

#include "util.h"

#define MAX_ROOMS       256
#define MAX_MAP         128
#define MAX_EN          8
#define MAX_FIG         64
#define MAX_BEH         32
#define MAX_FRAMES      256
#define MAX_SFX         64
#define MAX_SFX_STEPS   32
#define MAX_OPTS        96

/* gfx/art/NAME.png: a piece of block art (art.c) */
#define MAX_ART         64
typedef struct {
	char name [64];
	int w, h;                           /* in cells */
	short cell [24 * 32];               /* -1: transparent; else ROM block
	                                       code 0-15 | ink << 4 | paper << 7
	                                       | BRIGHT << 10 */
	Buf enc;                            /* the BLK stream, W first */
	int refs;                           /* "art NAME" lines (rooms, script) */
	int idx;                            /* shared: its index in art_off */
} Art;

typedef struct {
	char name [64];
	int hdr [2];                        /* backdrop (1.. among bg rooms), HDR1 */
	Buf objs;                           /* compact encoding, no end mark */
	unsigned char tiles [256];          /* the tiles it draws */
	int used, out;                      /* drawn by the game, index in rooms_data */
	int line;
} Room;

typedef struct {
	char name [32];
	int id;                             /* the engine's E_NAME */
	int tiles;                          /* 1: FIGURE is a tile, INK an attribute (toggle) */
	int harmless;                       /* touching it doesn't hit the player */
	int carries;                        /* the player can stand on it */
	int flip;                           /* list.txt flip: X2 < X1 (box: Y2 < Y1) starts there */
	char shape [16];                    /* how editors draw its parameters:
	                                       path span box fall cells (list.txt) */
	char label [5][48];                 /* X1 Y1 X2 Y2 SPEED, when they mean
	                                       something else ("" = the usual) */
	int used;
} Behaviour;

typedef struct {
	char name [64];
	int first;                          /* frame in sprites.png */
	int face;                           /* 1: mirrored copies for facing left */
	int used, out;                      /* out: its first frame for the engine */
} Figure;

typedef struct {
	int beh;                            /* index in beh [] */
	int v [5];                          /* X1 Y1 X2 Y2 SPEED */
	int frame, mode;                    /* figure frame (or tile), ink (or attr) */
	char fig [64];
	int line;
} Enemy;

typedef struct {
	char name [64];                     /* its name (the script may use it) */
	char design [64];                   /* the room of rooms.txt it draws
	                                       ("uses DESIGN"; else its name) */
	int room;                           /* that room's index in rooms.txt */
	int gx, gy, has_pos;                /* "at X Y": where editors show it */
	char exn [4][64];                   /* exits by name, "-" none */
	int ex [4];                         /* exits: map index, 255 none */
	int flags;                          /* 1 fly */
	Enemy en [MAX_EN];
	int nen;
	int line;
} MapRoom;

typedef struct {
	int frames, period, slide, flags;   /* flags: 1 noise, 2 rest */
	int vol, vslide;                    /* CPC: volume 0-15, added each frame */
} SfxStep;

typedef struct {
	char name [32];                     /* upper case: SFX_NAME */
	int prio;
	SfxStep step [MAX_SFX_STEPS];
	int nsteps;
	int line;
} Sfx;

enum { OPT_NUMBER, OPT_BOOL, OPT_CHOICE, OPT_KEY, OPT_STRING, OPT_INK, OPT_COLOUR, OPT_ATTR };

typedef struct {
	char section [64], name [64];
	int type, min, max, none, has_default;
	char def [128], values [512], label [128], help [256], cond [64];
	int line;
} CfgOpt;

typedef struct {
	char dir [1024], gfx [1024], build [1024], engine [1024];
	Config cfg;
	int max_enemies, player_mode;
	int cpc;                            /* config.h TARGET_CPC: an Amstrad CPC game */
	unsigned char pal [16];             /* CPC: the pens' firmware colours */
	unsigned char pat [256][16];        /* CPC: the tiles, 2 bytes x 8 lines */

	unsigned char cells [256][8];
	int tile_used [256];

	/* gfx/tiles.txt: what some tiles do (conv.c tprops_read) */
	unsigned char tprop [256];          /* TP_* bits */
	unsigned char tp_crumble [256][9];  /* crumble TILE: n, the frames */
	unsigned char tp_anim [256][9];     /* anim TILE: n, the frames */
	int tp_line [256];
	unsigned char tile_keep [256];
	int push_tile;                      /* push TILE: the 2x2 block TILE..TILE+3, 0 none */      /* keep: in use whatever the rooms draw */

	Room rooms [MAX_ROOMS];
	int nrooms;
	int nbackdrops;
	int backdrop [MAX_ROOMS];           /* rooms.txt index of backdrop n (from 1) */

	MapRoom map [MAX_MAP];
	int nmap;
	char start [64];
	int start_room, start_x, start_y;

	Behaviour beh [MAX_BEH];
	int nbeh;

	Figure fig [MAX_FIG];
	int nfig;

	/* the script (scc.c), the stories (stc.c) */
	int has_script, has_stories;
	Buf sc_index, sc_data, sc_texts;
	int use_c [256], use_a [256];
	int item_max;
	int en_write;                       /* the script writes EN_T or EN_I */
	int en_i;                           /* the script names EN_I (or writes EN_T) */
	int en_flip;                        /* a baddie starts at its box's X2 or Y2 */                       /* the highest item number the script writes */
	int has_s [8];                      /* by section kind, see scc.c */

	/* sound (sfx.c) and the title song */
	Sfx sfx [MAX_SFX];
	int nsfx;
	char sfx_file [1100];
	Buf song;                           /* Beeptune song bytes (none: n 0);
	                                       CPC: the title .mus, ZX0 packed */
	Buf song_empty, song_ins;           /* CPC: the silent song (packed), the
	                                       instruments (z80asm) */
	int mus_max;                        /* CPC: the biggest .mus, unpacked */

	/* block art (art.c) */
	Art art [MAX_ART];
	int nart, nshared;
	int art_used;                       /* the engine's BLK decoder is in */

	/* engine/config.def (configdef.c) */
	CfgOpt opt [MAX_OPTS];
	int nopts;
} Project;

/* gfx/tiles.txt: the bits a tile's cells get in the engine's collision map */
#define TP_CONV_LEFT    4
#define TP_CONV_RIGHT   8
#define TP_CRUMBLE      16
#define TP_ANIM         32
#define TP_PUSH         64      /* (in Project.tprop only; the cmap bits: see tprops_write) */

/* conv.c */
void tprops_read (Project *p);
void project_open (Project *p, const char *dir, const char *engine);
int obj_encode (Project *p, char **w, int nw, Buf *out, unsigned char *tiles,
                const char *file, int line);
void conv_run (Project *p);

/* art.c */
#define BLK_DECODER     170             /* about the decoder's bytes (and its hooks) */
int art_engine (Project *p);
void art_reset (Project *p);
void art_prescan (Project *p);
int art_load (Project *p, const char *name, const char *file, int line);
void art_encode (const short *cells, int w, int h, Buf *out);
int art_obj (Project *p, char **w, int nw, Buf *out, unsigned char *tiles,
             const char *file, int line, int maxrow);
void art_write (Project *p, FILE *f);

/* scc.c */
void script_compile (Project *p);

/* stc.c */
void stories_compile (Project *p);
int story_index (Project *p, const char *name);

/* mktap.c */
void mktap_run (Project *p);

/* roomzx0.c */
int rooms_compress (Buf *data, int *roff, int nout, unsigned char *dict, int *ndict, int *bufsize);

/* sfx.c */
void sfx_read (Project *p);
int sfx_index (Project *p, const char *name);
int sfx_pitch (const char *s);
void sfx_write (Project *p, FILE *f, int asm_part);
int sfx_render (const Sfx *s, int idle, int slice, int faps, int rate, unsigned char **out);
int wav_write8 (const char *path, const unsigned char *levels, int n, int rate);
int sfx_render_ay (const Sfx *s, int rate, unsigned char **out);
int wav_write_pcm8 (const char *path, const unsigned char *pcm, int n, int rate);

/* cpc.c */
extern const unsigned char cpc_rgb [27][3];
extern const unsigned char cpc_default_pal [16];
void cpc_palette_read (Project *p);
void cpc_tiles_read (Project *p);
void cpc_sprites_conv (Project *p, int (*fig_index) (Project *, const char *));
int cpc_pitch (const char *s);
int cpc_sfx_frames (const Sfx *s, unsigned char *o, int max);
void cpc_sfx_write (Project *p, FILE *f);
void cpc_songs (Project *p);
int cpc_key (int c);
void cpc_sna_write (const char *path, const unsigned char *bin, int n, int addr, int pc);
void cpc_cdt_write (const char *path, const char *name, const unsigned char *bin, int n, int addr, int run);
int cpc_hw_ink (int fw);
int cpc_has_dead (void);
int cpc_nframes (void);
void cpc_frames_write (FILE *f);

/* wyz.c */
void wyz_convert (const char *path, Buf *mus, Buf *ins);

/* configdef.c */
void cfgdef_read (Project *p);
void cfgdef_check (Project *p);
void cfgdef_write (Project *p);

#endif
