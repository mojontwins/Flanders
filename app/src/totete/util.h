/*
 * TOTETE tools - util.h
 * Errors, growing byte buffers, reading a text file line by line, words.
 * C99 and the standard library only.
 */
#ifndef TOTETE_UTIL_H
#define TOTETE_UTIL_H

#include <stdio.h>
#include <setjmp.h>

/* Messages. die () stops with "file:line: message" (line 0: no line):
   with tt_on_error set it longjmps there (the message in tt_error), so a
   program using the tools as a library goes on; else it prints and exits.
   Everything printed goes through tt_log (kind TT_INFO, TT_WARN or
   TT_ERROR), which prints to stdout / stderr unless replaced. */
enum { TT_INFO, TT_WARN, TT_ERROR };
extern void (*tt_log) (int kind, const char *msg);
extern jmp_buf *tt_on_error;
extern char tt_error [1024];
void die (const char *file, int line, const char *fmt, ...);
void warn (const char *file, int line, const char *fmt, ...);
void info (const char *fmt, ...);

/* a growing array of bytes */
typedef struct {
	unsigned char *b;
	int n, cap;
} Buf;
void buf_add (Buf *bf, int v);
void buf_addn (Buf *bf, const unsigned char *p, int n);

/* a text file: its lines, without the newline (CR LF or LF) */
typedef struct {
	char **l;
	int n;
	const char *name;
} Lines;
int lines_read (Lines *ls, const char *path);   /* 0: no such file */

/* the words of a line (spaces and tabs between; "#" starts a comment);
   up to max; a quoted "..." is one word, quotes kept */
int split (char *line, char **w, int max);

/* path = a / b */
void path_join (char *out, const char *a, const char *b);

/* a number 0..max, or -1 */
int num (const char *s, int max);

/* a config.h value: #define NAME value; dflt if absent */
typedef struct {
	char name [64];
	char value [128];
} Define;
typedef struct {
	Define d [256];
	int n;
} Config;
void config_read (Config *c, const char *path);
int config_int (Config *c, const char *name, int dflt);
const char *config_str (Config *c, const char *name, const char *dflt);

#endif
