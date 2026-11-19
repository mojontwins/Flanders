/*
 * TOTETE Studio - theme.h
 * Light and dark. theme_apply () sets FLTK's colours; every editor takes
 * its colours from theme () instead of hard-coding them.
 */
#pragma once
#include <FL/Enumerations.H>

struct Theme {
	bool dark;
	Fl_Color text_bg, text_fg, line_bg, sel;
	Fl_Color out_info, out_warn, out_error, out_ok, out_dim;
	Fl_Color syn_comment, syn_keyword, syn_string, syn_number, syn_preproc, syn_asm, syn_label;
	Fl_Color canvas_bg, canvas_grid;
};

const Theme &theme ();
void theme_apply (bool dark);          // and redraws every window
