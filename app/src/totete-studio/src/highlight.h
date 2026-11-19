/*
 * TOTETE Studio - highlight.h
 * Syntax colours for the text editor: one style letter per character
 * (Fl_Text_Display's style buffer). Three languages:
 *   C     .c .h: C, the preprocessor, and #asm ... #endasm as Z80 (labels,
 *         mnemonics, registers, directives), in the Mojon Twins' style
 *   SCRIPT script.txt: sections, keywords, $flags, %aliases, engine variables
 *   DATA  the other text files (map.txt, rooms.txt, sfx.txt...): # comments,
 *         the first word of a line, numbers, strings
 */
#pragma once
#include <string>
#include <vector>
#include <FL/Fl_Text_Display.H>

enum HlLang { HL_PLAIN, HL_C, HL_SCRIPT, HL_DATA };

enum {                  // style letters, from 'A'
	ST_PLAIN = 'A', ST_COMMENT, ST_KEYWORD, ST_STRING, ST_NUMBER, ST_PREPROC,
	ST_ASM, ST_LABEL, ST_REGISTER, ST_ERROR, ST_FOUND, ST_COUNT_END
};
#define ST_COUNT (ST_COUNT_END - 'A')

HlLang hl_lang_for (const std::string &path);
void hl_style (HlLang lang, const char *text, int len, char *style);   // style: len chars
/* the style table for the current theme and text size */
Fl_Text_Display::Style_Table_Entry *hl_table ();
void hl_table_update ();

/* the language's own words, for completion */
const std::vector<std::string> &hl_keywords (HlLang lang);
