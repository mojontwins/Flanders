/*
 * TOTETE tools - main.c
 *   totete build PROJECT     conv, compile with z88dk, size check, tape
 *   totete conv PROJECT      only build/assets.h and build/build_cfg.h
 *   totete tap PROJECT       only build/game.tap from build/game.bin
 * Options (before the command):
 *   -e DIR    the engine (default: ../engine next to this program, or
 *             $TOTETE_ENGINE)
 * zcc must be in the PATH with its environment set (ZCCCFG...).
 */
#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(d) _mkdir (d)
#else
#define MKDIR(d) mkdir (d, 0777)
#endif

/* an absolute path (the compiler runs inside build/) */
static void absolute (char *path, size_t n) {
	char tmp [4096];
#ifdef _WIN32
	if (_fullpath (tmp, path, sizeof tmp)) snprintf (path, n, "%s", tmp);
#else
	if (realpath (path, tmp)) snprintf (path, n, "%s", tmp);
#endif
}

static void usage (void) {
	fprintf (stderr, "usage: totete [-e ENGINE_DIR] build|conv|tap PROJECT_DIR\n");
	exit (2);
}

static long file_size (const char *path) {
	FILE *f = fopen (path, "rb");
	long n;
	if (!f) return -1;
	fseek (f, 0, SEEK_END);
	n = ftell (f);
	fclose (f);
	return n;
}

int main (int argc, char **argv) {
	char engine [1024], pdir [1024], cmd [4096], path [1100];
	const char *verb, *dir;
	int a = 1;
	Project *p;

	if (getenv ("TOTETE_ENGINE")) snprintf (engine, sizeof engine, "%s", getenv ("TOTETE_ENGINE"));
	else {
		/* ../engine next to the program */
		char *s;
		snprintf (engine, sizeof engine, "%s", argv [0]);
		s = strrchr (engine, '/');
		if (!s) s = strrchr (engine, '\\');
		if (s) { s [0] = 0; strcat (engine, "/../engine"); }
		else strcpy (engine, "../engine");
	}
	if (a + 1 < argc && !strcmp (argv [a], "-e")) { snprintf (engine, sizeof engine, "%s", argv [a + 1]); a += 2; }
	if (argc - a != 2) usage ();
	verb = argv [a];
	snprintf (pdir, sizeof pdir, "%s", argv [a + 1]);
	absolute (pdir, sizeof pdir);
	absolute (engine, sizeof engine);
	dir = pdir;

	p = calloc (1, sizeof (Project));
	if (!p) die (0, 0, "out of memory");
	project_open (p, dir, engine);
	MKDIR (p->build);

	if (!strcmp (verb, "conv") || !strcmp (verb, "build")) conv_run (p);
	if (!strcmp (verb, "build")) {
		long n, end, limit;
		path_join (path, p->build, "game.bin");
		remove (path);
		snprintf (cmd, sizeof cmd,
			"cd \"%s\" && zcc +zx -vn -m -unsigned -zorg=24200 -I\"%s\" -I\"%s/splib\" -I\"%s\" -I. "
			"-l\"%s/splib/splib2tc\" -o game.bin \"%s/engine.c\"",
			p->build, p->dir, p->engine, p->engine, p->engine, p->engine);
		if (system (cmd)) die (0, 0, "the compiler failed");
		n = file_size (path);
		if (n < 0) die (path, 0, "the compiler made nothing");
		end = 24200 + n;
		limit = 0xF000 - (1 + p->max_enemies) * 150 - 135 - 256;
		printf ("totete: game.bin ends at %lX (it must stay under %lX: %ld bytes left)\n", end, limit, limit - end);
		if (end >= limit) die (0, 0, "too big");
	}
	if (!strcmp (verb, "tap") || !strcmp (verb, "build")) mktap_run (p);
	if (strcmp (verb, "conv") && strcmp (verb, "build") && strcmp (verb, "tap")) usage ();
	return 0;
}
