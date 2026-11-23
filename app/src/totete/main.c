/*
 * TOTETE tools - main.c
 *   totete build PROJECT     conv, compile with z88dk, size check, tape
 *   totete conv PROJECT      only build/ headers
 *   totete tap PROJECT       only build/game.tap from build/game.bin
 *   totete sfxwav PROJECT    build/sfx_NAME.wav: each effect as it sounds
 *   totete wyz SONG.wyz      SONG.mus and SONG.mus.asm, as WYZ Tracker 2.0
 *                            exports them for the CPC player (to check)
 * Options (before the command):
 *   -e DIR    the engine (default: the game's own engine/, else
 *             $TOTETE_ENGINE, else the engine/ of the TOTETE folder this
 *             program is in: env/bin/linux/ in the package)
 * z88dk: $TOTETE_Z88DK (its folder), else env/z88dk of that TOTETE
 * folder, else zcc in the PATH with its environment set (ZCCCFG...).
 */
#include "totete.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static int is_file (const char *p) { struct stat st; return stat (p, &st) == 0 && S_ISREG (st.st_mode); }
static int is_dir (const char *p) { struct stat st; return stat (p, &st) == 0 && S_ISDIR (st.st_mode); }

/* the TOTETE folder: the first one up from the program with engine/engine.c */
static int find_totete (const char *argv0, char *out, size_t n) {
	char d [1024], t [1100];
	int i;
	snprintf (d, sizeof d, "%s", argv0);
#ifdef _WIN32
	{ char x [1024]; if (GetModuleFileNameA (0, x, sizeof x)) snprintf (d, sizeof d, "%s", x); }
#else
	{ char x [4096]; ssize_t k = readlink ("/proc/self/exe", x, sizeof x - 1);
	  if (k > 0) { x [k] = 0; snprintf (d, sizeof d, "%s", x); }
	  else if (realpath (argv0, x)) snprintf (d, sizeof d, "%s", x); }
#endif
	for (i = 0; i < 6; i ++) {
		char *s = strrchr (d, '/'), *b = strrchr (d, '\\');
		if (b > s) s = b;
		if (!s) { if (i) break; strcpy (d, "."); }
		else *s = 0;
		snprintf (t, sizeof t, "%s/engine/engine.c", d);
		if (is_file (t)) { snprintf (out, n, "%s", d); return 1; }
		if (!s) break;
	}
	return 0;
}

static void usage (void) {
	fprintf (stderr, "usage: totete [-e ENGINE_DIR] build|conv|tap|sfxwav PROJECT_DIR\n       totete wyz SONG.wyz\n");
	exit (2);
}

int main (int argc, char **argv) {
	char fallback [1024], *s;
	const char *engine = 0, *verb;
	int a = 1, ok;
	Project *p;

	(void) s;
	strcpy (fallback, "engine");
	{
		char tot [1024], z [1100];
		static char env [1200];
		if (find_totete (argv [0], tot, sizeof tot)) {
			snprintf (fallback, sizeof fallback, "%s/engine", tot);
			snprintf (z, sizeof z, "%s/env/z88dk", tot);
			if (!getenv ("TOTETE_Z88DK") && !getenv ("ZCCCFG") && is_dir (z)) {
				snprintf (env, sizeof env, "TOTETE_Z88DK=%s", z);
				putenv (env);
			}
		}
	}
	if (a + 1 < argc && !strcmp (argv [a], "-e")) { engine = argv [a + 1]; a += 2; }
	if (argc - a == 2 && !strcmp (argv [a], "wyz")) {
		Buf mus = {0}, ins = {0};
		char out [1100];
		FILE *f;
		jmp_buf jb;
		tt_on_error = &jb;
		if (setjmp (jb)) { tt_log (TT_ERROR, tt_error); return 1; }
		wyz_convert (argv [a + 1], &mus, &ins);
		snprintf (out, sizeof out, "%s", argv [a + 1]);
		s = strrchr (out, '.');
		if (s && (!strcmp (s, ".wyz") || !strcmp (s, ".WYZ"))) *s = 0;
		strcat (out, ".mus");
		f = fopen (out, "wb");
		if (!f) { fprintf (stderr, "totete: can't write %s\n", out); return 1; }
		fwrite (mus.b, 1, mus.n, f);
		fclose (f);
		printf ("totete: %s (%d bytes)\n", out, mus.n);
		strcat (out, ".asm");
		f = fopen (out, "wb");
		if (!f) { fprintf (stderr, "totete: can't write %s\n", out); return 1; }
		fwrite (ins.b, 1, ins.n, f);
		fclose (f);
		printf ("totete: %s\n", out);
		return 0;
	}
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
