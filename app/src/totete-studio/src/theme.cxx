/*
 * TOTETE Studio - theme.cxx
 */
#include "theme.h"
#include <FL/Fl.H>
#include <FL/Fl_Window.H>

static Theme T;
const Theme &theme () { return T; }

void theme_apply (bool dark) {
	Fl::scheme ("gtk+");
	T.dark = dark;
	if (dark) {
		Fl::background (50, 52, 56);
		Fl::background2 (32, 33, 36);
		Fl::foreground (222, 222, 222);
		Fl::set_color (FL_SELECTION_COLOR, 66, 110, 170);
		Fl::set_color (FL_INACTIVE_COLOR, 120, 120, 120);
		T.text_bg = fl_rgb_color (30, 31, 34);
		T.text_fg = fl_rgb_color (220, 220, 216);
		T.line_bg = fl_rgb_color (44, 46, 50);
		T.sel = fl_rgb_color (60, 90, 140);
		T.out_info = fl_rgb_color (200, 200, 200);
		T.out_warn = fl_rgb_color (230, 190, 90);
		T.out_error = fl_rgb_color (240, 110, 100);
		T.out_ok = fl_rgb_color (120, 210, 120);
		T.out_dim = fl_rgb_color (130, 130, 130);
		T.syn_comment = fl_rgb_color (120, 140, 120);
		T.syn_keyword = fl_rgb_color (120, 170, 240);
		T.syn_string = fl_rgb_color (220, 170, 110);
		T.syn_number = fl_rgb_color (180, 210, 140);
		T.syn_preproc = fl_rgb_color (200, 140, 220);
		T.syn_asm = fl_rgb_color (110, 200, 200);
		T.syn_label = fl_rgb_color (240, 210, 120);
		T.canvas_bg = fl_rgb_color (24, 24, 26);
		T.canvas_grid = fl_rgb_color (60, 60, 64);
	} else {
		Fl::background (236, 236, 236);
		Fl::background2 (255, 255, 255);
		Fl::foreground (20, 20, 20);
		Fl::set_color (FL_SELECTION_COLOR, 70, 120, 200);
		Fl::set_color (FL_INACTIVE_COLOR, 150, 150, 150);
		T.text_bg = fl_rgb_color (255, 255, 255);
		T.text_fg = fl_rgb_color (24, 24, 24);
		T.line_bg = fl_rgb_color (244, 244, 244);
		T.sel = fl_rgb_color (180, 205, 240);
		T.out_info = fl_rgb_color (40, 40, 40);
		T.out_warn = fl_rgb_color (160, 100, 0);
		T.out_error = fl_rgb_color (190, 30, 30);
		T.out_ok = fl_rgb_color (30, 130, 40);
		T.out_dim = fl_rgb_color (120, 120, 120);
		T.syn_comment = fl_rgb_color (100, 120, 100);
		T.syn_keyword = fl_rgb_color (20, 60, 180);
		T.syn_string = fl_rgb_color (160, 70, 0);
		T.syn_number = fl_rgb_color (20, 120, 60);
		T.syn_preproc = fl_rgb_color (130, 40, 150);
		T.syn_asm = fl_rgb_color (0, 110, 120);
		T.syn_label = fl_rgb_color (150, 100, 0);
		T.canvas_bg = fl_rgb_color (200, 200, 200);
		T.canvas_grid = fl_rgb_color (170, 170, 170);
	}
	Fl::reload_scheme ();
	for (Fl_Window *w = Fl::first_window (); w; w = Fl::next_window (w)) w->redraw ();
}
