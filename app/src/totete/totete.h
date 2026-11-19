/*
 * TOTETE tools - totete.h
 * The tools as a library, for the command line (main.c) and TOTETE
 * Studio. Every call returns 1 if it worked, 0 if not (the message in
 * tt_error, "file:line: what"). Messages on the way go through tt_log
 * (util.h).
 */
#ifndef TOTETE_H
#define TOTETE_H

#include "project.h"

/* a game folder. The engine: `engine` if given; else the game's own
   engine/ folder (a full copy, made by New project); else $TOTETE_ENGINE;
   else `fallback`. NULL on error. */
Project *tt_open (const char *dir, const char *engine, const char *fallback);
void tt_close (Project *p);

int tt_conv (Project *p);           /* gfx/, sound/, config.h -> build/ headers        */
int tt_compile (Project *p);        /* zcc -> build/game.bin, and the size check  */
int tt_tap (Project *p);            /* build/game.bin -> build/game.tap           */
int tt_build (Project *p);          /* the three                                   */
int tt_sfx_wavs (Project *p);       /* build/sfx_NAME.wav: each effect as played  */

extern long tt_bytes_left;          /* after tt_compile                           */

#endif
