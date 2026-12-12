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
#include <windows.h>
#define MKDIR(d) _mkdir (d)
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

/* a line of a program's output */
static void out_line (char *line) {
	size_t l = strlen (line);
	while (l && (line [l - 1] == '\n' || line [l - 1] == '\r')) line [-- l] = 0;
	tt_log (TT_INFO, line);
}

/* runs cmd in the folder cwd, its output (and errors) through tt_log; its
   exit code (-1: it couldn't run). Windows: no console window shows. */
static int run (const char *cmd, const char *cwd) {
#ifdef _WIN32
	SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE };
	HANDLE rd, wr;
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	char line [1024], buf [512], full [8000];
	DWORD n, code = (DWORD) -1;
	int k = 0;
	if (!CreatePipe (&rd, &wr, &sa, 0)) return -1;
	SetHandleInformation (rd, HANDLE_FLAG_INHERIT, 0);
	memset (&si, 0, sizeof si);
	si.cb = sizeof si;
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = si.hStdError = wr;
	si.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
	snprintf (full, sizeof full, "cmd /c %s", cmd);
	if (!CreateProcessA (0, full, 0, 0, TRUE, CREATE_NO_WINDOW, 0, cwd, &si, &pi)) {
		CloseHandle (rd); CloseHandle (wr);
		return -1;
	}
	CloseHandle (wr);
	while (ReadFile (rd, buf, sizeof buf, &n, 0) && n) {
		DWORD i;
		for (i = 0; i < n; i ++) {
			if (buf [i] == '\n' || k == (int) sizeof line - 1) { line [k] = 0; out_line (line); k = 0; }
			else line [k ++] = buf [i];
		}
	}
	if (k) { line [k] = 0; out_line (line); }
	CloseHandle (rd);
	WaitForSingleObject (pi.hProcess, INFINITE);
	GetExitCodeProcess (pi.hProcess, &code);
	CloseHandle (pi.hProcess); CloseHandle (pi.hThread);
	return (int) code;
#else
	char full [8000], line [1024];
	FILE *pp;
	snprintf (full, sizeof full, "cd \"%s\" && %s 2>&1", cwd, cmd);
	pp = popen (full, "r");
	if (!pp) return -1;
	while (fgets (line, sizeof line, pp)) out_line (line);
	return pclose (pp);
#endif
}

/* A z88dk anywhere: TOTETE_Z88DK names its folder (bin/, lib/, include/).
   Its lib/config/zx.cfg names the folder it was made in (C:\z88dk10-orig
   in the minimal package); a copy with this folder instead (and cp or
   copy for this system) goes to build/zcc/, and ZCCCFG points there. */
static void z88dk_prepare (Project *p) {
	const char *ze = getenv ("TOTETE_Z88DK");
	char z [1024], cfg [1100], out [1100], dir [1100], line [2048], root [1024] = "";
	Lines ls;
	FILE *f;
	int i;
	if (!ze || !*ze) return;
	/* this system's separators all through: on Windows a / in a path
	   given to "copy" is taken for an option */
	snprintf (z, sizeof z, "%s", ze);
	for (i = 0; z [i]; i ++) {
#ifdef _WIN32
		if (z [i] == '/') z [i] = '\\';
#else
		if (z [i] == '\\') z [i] = '/';
#endif
	}
	snprintf (cfg, sizeof cfg, "%s/lib/config/%s", z, p->cpc ? "cpc.cfg" : "zx.cfg");
	if (!lines_read (&ls, cfg)) die (cfg, 0, "missing: is TOTETE_Z88DK (or the z88dk setting) right?");
	/* the folder it names: CRT0's, without lib/spec_crt0 */
	for (i = 0; i < ls.n; i ++) {
		char *l = ls.l [i];
		if (!strncmp (l, "CRT0", 4)) {
			char *v = l + 4, *e;
			while (*v == ' ' || *v == '\t') v ++;
			snprintf (root, sizeof root, "%s", v);
			e = strstr (root, "lib");
			if (e && e > root) e [-1] = 0;
		}
	}
	path_join (dir, p->build, "zcc");
	MKDIR (dir);
	path_join (out, dir, p->cpc ? "cpc.cfg" : "zx.cfg");
	f = fopen (out, "w");
	if (!f) die (out, 0, "can't write it");
	for (i = 0; i < ls.n; i ++) {
		char *l = ls.l [i], *o = line;
		size_t rl = strlen (root);
		if (!strncmp (l, "COPYCMD", 7)) {
#ifdef _WIN32
			fprintf (f, "COPYCMD\t\tcopy\n");
#else
			fprintf (f, "COPYCMD\t\tcp\n");
#endif
			continue;
		}
		while (*l && o < line + sizeof line - 1100) {
			if (rl && !strncmp (l, root, rl)) {
				o += snprintf (o, 1024, "%s", z);
				l += rl;
				/* the rest of that path: this system's separators */
				while (*l && *l != ' ' && *l != '\t') {
#ifdef _WIN32
					*o ++ = *l == '/' ? '\\' : *l;
#else
					*o ++ = *l == '\\' ? '/' : *l;
#endif
					l ++;
				}
			} else *o ++ = *l ++;
		}
		*o = 0;
		fprintf (f, "%s\n", line);
	}
	fclose (f);
	{
		char env [2200], bin [1100], *path = getenv ("PATH");
		static char e1 [1200], e2 [1200], e3 [8192];
#ifdef _WIN32
		{ char *c; for (c = dir; *c; c ++) if (*c == '/') *c = '\\'; }
		snprintf (env, sizeof env, "%s\\", dir);
#else
		snprintf (env, sizeof env, "%s/", dir);
#endif
		snprintf (e1, sizeof e1, "ZCCCFG=%s", env);
#ifdef _WIN32
		snprintf (e2, sizeof e2, "Z80_OZFILES=%s\\lib\\", z);
		snprintf (bin, sizeof bin, "%s\\bin", z);
#else
		snprintf (e2, sizeof e2, "Z80_OZFILES=%s/lib/", z);
		snprintf (bin, sizeof bin, "%s/bin", z);
#endif
#ifdef _WIN32
		snprintf (e3, sizeof e3, "PATH=%s;%s", bin, path ? path : "");
#else
		snprintf (e3, sizeof e3, "PATH=%s:%s", bin, path ? path : "");
#endif
		if (!path || !strstr (path, bin)) putenv (e3);
		putenv (e1);
		putenv (e2);
	}
}

/* CPC: where the song buffer starts (build_cfg.h): the program must end
   below it (its stack is up at BBC0-BFFF, with cpcdirty) */
static long cpc_limit (Project *p) {
	char path [1100];
	Lines ls;
	int i;
	path_join (path, p->build, "build_cfg.h");
	if (lines_read (&ls, path))
		for (i = 0; i < ls.n; i ++)
			if (!strncmp (ls.l [i], "#define WYZ_SONG_BUFFER ", 24)) return atol (ls.l [i] + 24);
	return 0x8800;
}

/* build/snd_pad.h: SOUND_PAD (engine.c) */
static void snd_pad (Project *p, long pad) {
	char path [1100];
	FILE *f;
	path_join (path, p->build, "snd_pad.h");
	f = fopen (path, "w");
	if (!f) die (path, 0, "can't write it");
	fprintf (f, "#define SOUND_PAD %ld\n", pad);
	fclose (f);
}

/* a symbol's address in build/game.map (-1: not there) */
static long map_symbol (Project *p, const char *name) {
	char path [1100];
	Lines ls;
	int i;
	size_t k = strlen (name);
	path_join (path, p->build, "game.map");
	if (!lines_read (&ls, path)) return -1;
	for (i = 0; i < ls.n; i ++)
		if (!strncmp (ls.l [i], name, k) && (ls.l [i][k] == ' ' || ls.l [i][k] == '\t')) {
			char *e = strchr (ls.l [i], '=');
			if (e) return strtol (e + 1, 0, 16);
		}
	return -1;
}

static void do_compile (Project *p) {
	char cmd [6000], path [1100];
	long n, end, limit;
	int r;
	z88dk_prepare (p);
	path_join (path, p->build, "game.bin");
	remove (path);
	if (p->cpc) {
		snprintf (cmd, sizeof cmd,
			"zcc +cpc -vn -m -unsigned -zorg=1024 -I\"%s\" -I\"%s/cpc\" -I\"%s\" -I. "
			"-l\"%s/cpc/cpcdirty\" -o game.bin \"%s/engine.c\"",
			p->dir, p->engine, p->engine, p->engine, p->engine);
#ifdef _WIN32
		{ char *c; for (c = cmd; *c; c ++) if (*c == '/') *c = '\\'; }
#endif
		r = run (cmd, p->build);
		if (r == -1) die (0, 0, "can't run zcc (is z88dk set up?)");
		if (r) die (0, 0, "the compiler failed");
		n = file_size (path);
		if (n < 0) die (path, 0, "the compiler made nothing");
		end = 1024 + n;
		limit = cpc_limit (p);
		tt_bytes_left = limit - end;
		info ("totete: game.bin ends at %lX (it must stay under %lX, the song buffer: %ld bytes left)", end, limit, limit - end);
		if (end >= limit) die (0, 0, "too big: %ld bytes over", end - limit);
		return;
	}
	snprintf (cmd, sizeof cmd,
		"zcc +zx -vn -m -unsigned -zorg=24200 -I\"%s\" -I\"%s/splib\" -I\"%s\" -I. "
		"-l\"%s/splib/splib2tc\" -o game.bin \"%s/engine.c\"",
		p->dir, p->engine, p->engine, p->engine, p->engine);
#ifdef _WIN32
	/* backslashes only: the tools behind zcc run Windows commands */
	{ char *c; for (c = cmd; *c; c ++) if (*c == '/') *c = '\\'; }
#endif
	limit = 0xF000 - (1 + p->max_enemies) * 150 - 135 - 256;
	snd_pad (p, 0);
	r = run (cmd, p->build);
	if (r == -1) die (0, 0, "can't run zcc (is z88dk set up?)");
	if (r) die (0, 0, "the compiler failed");
	n = file_size (path);
	if (n < 0) die (path, 0, "the compiler made nothing");
	end = 24200 + n;
	{       /* the sound players' timing loops in contended memory (below
		   0x8000) play out of tune: built again, with padding before them */
		long s = map_symbol (p, "_SND_START"), pad;
		if (s > 0 && s < 0x8000) {
			pad = 0x8000 - s;
			if (end + pad >= limit) pad = limit - end - 1;
			if (pad > 0) {
				snd_pad (p, pad);
				remove (path);
				r = run (cmd, p->build);
				if (r) die (0, 0, "the compiler failed");
				n = file_size (path);
				end = 24200 + n;
				info ("totete: %ld bytes of padding, to put the sound players at %lX (out of contended memory)", pad, s + pad);
			}
			if (s + pad < 0x8000) warn (0, 0, "the sound players are in contended memory (%lX): the title song may sound out of tune", s + pad);
		}
	}
	tt_bytes_left = limit - end;
	info ("totete: game.bin ends at %lX (it must stay under %lX: %ld bytes left)", end, limit, limit - end);
	if (end >= limit) die (0, 0, "too big: %ld bytes over", end - limit);
}

int tt_compile (Project *p) {
	return guarded (do_compile, p);
}

/* CPC: build/game.sna and build/game.cdt from build/game.bin */
static void cpc_out (Project *p) {
	char path [1100], name [64];
	unsigned char *bin;
	long n;
	FILE *f;
	path_join (path, p->build, "game.bin");
	n = file_size (path);
	f = n > 0 ? fopen (path, "rb") : 0;
	if (!f) die (path, 0, "missing: compile first");
	bin = malloc (n);
	if (fread (bin, 1, n, f) != (size_t) n) { fclose (f); die (path, 0, "can't read it"); }
	fclose (f);
	path_join (path, p->build, "game.sna");
	cpc_sna_write (path, bin, (int) n, 1024, 1024);
	snprintf (name, sizeof name, "%s", config_str (&p->cfg, "GAME_NAME", "\"GAME\""));
	{
		/* the name without its quotes */
		char *a = name, *b;
		if (*a == '"') a ++;
		b = strchr (a, '"');
		if (b) *b = 0;
		memmove (name, a, strlen (a) + 1);
	}
	path_join (path, p->build, "game.cdt");
	cpc_cdt_write (path, name, bin, (int) n, 1024, 1024);
	free (bin);
	info ("totete: build/game.sna, build/game.cdt (RUN\"), %ld bytes of code", n);
}

int tt_tap (Project *p) {
	return guarded (p->cpc ? cpc_out : mktap_run, p);
}

int tt_build (Project *p) {
	return tt_conv (p) && tt_compile (p) && tt_tap (p);
}

static void do_wavs (Project *p) {
	char path [1100], name [80];
	int i, idle = 50;
	sfx_read (p);
	for (i = 0; i < p->nsfx && p->cpc; i ++) {
		unsigned char *pcm;
		int n = sfx_render_ay (&p->sfx [i], 44100, &pcm);
		snprintf (name, sizeof name, "sfx_%s.wav", p->sfx [i].name);
		path_join (path, p->build, name);
		if (!wav_write_pcm8 (path, pcm, n, 44100)) die (path, 0, "can't write it");
		free (pcm);
	}
	if (p->cpc) { info ("totete: %d effects as build/sfx_*.wav", p->nsfx); return; }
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
