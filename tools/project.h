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
	char name [64];                     /* a room of rooms.txt */
	int room;                           /* its index there */
	char exn [4][64];                   /* exits by name, "-" none */
	int ex [4];                         /* exits: map index, 255 none */
	int flags;                          /* 1 fly */
	Enemy en [MAX_EN];
	int nen;
	int line;
} MapRoom;

typedef struct {
	char dir [1024], gfx [1024], build [1024], engine [1024];
	Config cfg;
	int max_enemies, player_mode;

	unsigned char cells [256][8];
	int tile_used [256];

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

	/* the script (scc.c) */
	int has_script;
	Buf sc_index, sc_data, sc_texts;
	int use_c [256], use_a [256];
	int has_s [8];                      /* by section kind, see scc.c */
} Project;

/* conv.c */
void project_open (Project *p, const char *dir, const char *engine);
int obj_encode (Project *p, char **w, int nw, Buf *out, unsigned char *tiles,
                const char *file, int line);
void conv_run (Project *p);

/* scc.c */
void script_compile (Project *p);

/* mktap.c */
void mktap_run (Project *p);

#endif
