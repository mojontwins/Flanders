/*
 * TOTETE tools - main.c
 *   totete build PROJECT     conv, compile with z88dk, size check, tape
 *   totete conv PROJECT      only build/ headers
 *   totete tap PROJECT       only build/game.tap from build/game.bin
 *   totete sfxwav PROJECT    build/sfx_NAME.wav: each effect as it sounds
 * Options (before the command):
 *   -e DIR    the engine (default: the game's own engine/, else
 *             $TOTETE_ENGINE, else ../engine next to this program)
 * zcc must be in the PATH with its environment set (ZCCCFG...).
 */
#include "totete.h"
#include <stdlib.h>
#include <string.h>

static void usage (void) {
	fprintf (stderr, "usage: totete [-e ENGINE_DIR] build|conv|tap|sfxwav PROJECT_DIR\n");
	exit (2);
}

int main (int argc, char **argv) {
	char fallback [1024], *s;
	const char *engine = 0, *verb;
	int a = 1, ok;
	Project *p;

	snprintf (fallback, sizeof fallback, "%s", argv [0]);
	s = strrchr (fallback, '/');
	if (!s) s = strrchr (fallback, '\\');
	if (s) { s [0] = 0; strcat (fallback, "/../engine"); }
	else strcpy (fallback, "../engine");
	if (a + 1 < argc && !strcmp (argv [a], "-e")) { engine = argv [a + 1]; a += 2; }
	if (argc - a != 2) usage ();
	verb = argv [a];
	if (strcmp (verb, "build") && strcmp (verb, "conv") && strcmp (verb, "tap") && strcmp (verb, "sfxwav")) usage ();

	p = tt_open (argv [a + 1], engine, fallback);
	if (!p) { tt_log (TT_ERROR, tt_error); return 1; }
	if (!strcmp (verb, "build")) ok = tt_build (p);
	else if (!strcmp (verb, "conv")) ok = tt_conv (p);
	else if (!strcmp (verb, "tap")) ok = tt_tap (p);
	else ok = tt_sfx_wavs (p);
	if (!ok) { tt_log (TT_ERROR, tt_error); return 1; }
	tt_close (p);
	return 0;
}
