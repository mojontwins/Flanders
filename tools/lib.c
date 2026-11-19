/*
 * TOTETE tools - lib.c
 * The tools as a library (totete.h).
 */
#include "totete.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(d) _mkdir (d)
#define popen _popen
#define pclose _pclose
#else
#define MKDIR(d) mkdir (d, 0777)
#endif

long tt_bytes_left;

/* runs f (p) with die () coming back here */
static int guarded (void (*f) (Project *), Project *p) {
	jmp_buf jb, *old = tt_on_error;
	tt_on_error = &jb;
	if (setjmp (jb)) { tt_on_error = old; return 0; }
	f (p);
	tt_on_error = old;
	return 1;
}

static int exists (const char *path) {
	FILE *f = fopen (path, "rb");
	if (f) fclose (f);
	return f != 0;
}

/* an absolute path (the compiler runs inside build/) */
static void absolute (char *path, size_t n) {
	char tmp [4096];
#ifdef _WIN32
	if (_fullpath (tmp, path, sizeof tmp)) snprintf (path, n, "%s", tmp);
#else
	if (realpath (path, tmp)) snprintf (path, n, "%s", tmp);
#endif
}

static char o_dir [1024], o_engine [1024];
static void do_open (Project *p) {
	project_open (p, o_dir, o_engine);
	MKDIR (p->build);
}

Project *tt_open (const char *dir, const char *engine, const char *fallback) {
	Project *p = calloc (1, sizeof (Project));
	char t [1100];
	if (!p) { snprintf (tt_error, sizeof tt_error, "out of memory"); return 0; }
	snprintf (o_dir, sizeof o_dir, "%s", dir);
	absolute (o_dir, sizeof o_dir);
	path_join (t, o_dir, "engine/engine.c");
	if (engine) snprintf (o_engine, sizeof o_engine, "%s", engine);
	else if (exists (t)) path_join (o_engine, o_dir, "engine");
	else if (getenv ("TOTETE_ENGINE")) snprintf (o_engine, sizeof o_engine, "%s", getenv ("TOTETE_ENGINE"));
	else snprintf (o_engine, sizeof o_engine, "%s", fallback ? fallback : "engine");
	absolute (o_engine, sizeof o_engine);
	if (!guarded (do_open, p)) { free (p); return 0; }
	return p;
}

void tt_close (Project *p) {
	free (p);
}

int tt_conv (Project *p) {
	char dir [1024], engine [1024];
	snprintf (dir, sizeof dir, "%s", p->dir);
	snprintf (engine, sizeof engine, "%s", p->engine);
	/* a fresh read of everything: the files may have changed */
	snprintf (o_dir, sizeof o_dir, "%s", dir);
	snprintf (o_engine, sizeof o_engine, "%s", engine);
	if (!guarded (do_open, p)) return 0;
	return guarded (conv_run, p);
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

static void do_compile (Project *p) {
	char cmd [6000], path [1100], line [1024];
	long n, end, limit;
	FILE *pp;
	path_join (path, p->build, "game.bin");
	remove (path);
	snprintf (cmd, sizeof cmd,
		"cd \"%s\" && zcc +zx -vn -m -unsigned -zorg=24200 -I\"%s\" -I\"%s/splib\" -I\"%s\" -I. "
		"-l\"%s/splib/splib2tc\" -o game.bin \"%s/engine.c\" 2>&1",
		p->build, p->dir, p->engine, p->engine, p->engine, p->engine);
	pp = popen (cmd, "r");
	if (!pp) die (0, 0, "can't run zcc");
	while (fgets (line, sizeof line, pp)) {
		size_t l = strlen (line);
		while (l && (line [l - 1] == '\n' || line [l - 1] == '\r')) line [-- l] = 0;
		tt_log (TT_INFO, line);
	}
	if (pclose (pp)) die (0, 0, "the compiler failed");
	n = file_size (path);
	if (n < 0) die (path, 0, "the compiler made nothing");
	end = 24200 + n;
	limit = 0xF000 - (1 + p->max_enemies) * 150 - 135 - 256;
	tt_bytes_left = limit - end;
	info ("totete: game.bin ends at %lX (it must stay under %lX: %ld bytes left)", end, limit, limit - end);
	if (end >= limit) die (0, 0, "too big: %ld bytes over", end - limit);
}

int tt_compile (Project *p) {
	return guarded (do_compile, p);
}

int tt_tap (Project *p) {
	return guarded (mktap_run, p);
}

int tt_build (Project *p) {
	return tt_conv (p) && tt_compile (p) && tt_tap (p);
}

static void do_wavs (Project *p) {
	char path [1100], name [80];
	int i, idle = 50;
	sfx_read (p);
	for (i = 0; i < p->nsfx; i ++) {
		unsigned char *lv;
		int n = sfx_render (&p->sfx [i], idle, config_int (&p->cfg, "SFX_MIN_SLICE", 0), 2, 44100, &lv);
		snprintf (name, sizeof name, "sfx_%s.wav", p->sfx [i].name);
		path_join (path, p->build, name);
		if (!wav_write8 (path, lv, n, 44100)) die (path, 0, "can't write it");
		free (lv);
	}
	info ("totete: %d effects as build/sfx_*.wav (%d%% of each frame idle)", p->nsfx, idle);
}

int tt_sfx_wavs (Project *p) {
	return guarded (do_wavs, p);
}
