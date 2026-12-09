/*
 * TOTETE Studio - pixeleditor.cxx
 */
#include "pixeleditor.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "rooms.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <sstream>
#include <algorithm>
#include <cstring>

#define MAX_UNDO 64

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

/* the colours of the editing: tiles as in the file (ink light, paper
   dark), sprites as in a frame with a mask (ink dark, paper light) */
static Fl_Color px_colour (bool sprites, int s, int x, int y, bool auto_paper) {
	if (!sprites) return s == PX_INK ? fl_rgb_color (240, 240, 240) : fl_rgb_color (16, 16, 16);
	if (s == PX_INK) return fl_rgb_color (16, 16, 16);
	if (s == PX_PAPER) return auto_paper ? fl_rgb_color (214, 226, 240) : fl_rgb_color (250, 250, 250);
	return ((x + y) & 1) ? fl_rgb_color (150, 150, 158) : fl_rgb_color (120, 120, 128);
}

/* ====================================================================== */
/* The sheet: the whole picture; click to choose                           */
/* ====================================================================== */

class SheetView : public Fl_Widget {
	PixelEditor *ed;
public:
	int z = 2;
	SheetView (int x, int y, int w, int h, PixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		Sheet &s = ed->sheet;
		if (!s.w) return;
		std::vector<unsigned char> big ((size_t) s.w * z * s.h * z * 3);
		for (int yy = 0; yy < s.h * z; yy ++)
			for (int xx = 0; xx < s.w * z; xx ++)
				memcpy (&big [((size_t) yy * s.w * z + xx) * 3], &s.rgb [((yy / z) * s.w + xx / z) * 3], 3);
		fl_draw_image (big.data (), x (), y (), s.w * z, s.h * z, 3);
		/* the cells */
		int cell = ed->sprites ? 16 : 8;
		fl_color (fl_rgb_color (70, 70, 90));
		for (int cx = cell; cx < s.w; cx += cell) fl_yxline (x () + cx * z, y (), y () + s.h * z - 1);
		for (int cy = cell; cy < s.h; cy += cell) fl_xyline (x (), y () + cy * z, x () + s.w * z - 1);
		/* the selection */
		fl_color (FL_YELLOW);
		fl_line_style (FL_SOLID, 2);
		if (ed->sprites) fl_rect (x () + (ed->sel & 15) * 16 * z, y () + (ed->sel >> 4) * 16 * z, 16 * z, 16 * z);
		else
			for (int i = 0; i < ed->pw * ed->ph; i ++) {
				int t = ed->sel + i;
				fl_rect (x () + (t & 31) * 8 * z, y () + (t >> 5) * 8 * z, 8 * z, 8 * z);
			}
		fl_line_style (0);
		/* tiles that do something (gfx/tiles.txt): a corner mark */
		if (!ed->sprites)
			for (int t = 1; t < 255; t ++) {
				if (!ed->tprops.any (t)) continue;
				int k = ed->tprops.kind [t];
				if (k == TileProps::PUSH) {         /* a frame round its 2x2 */
					fl_color (fl_rgb_color (255, 80, 80));
					fl_rect (x () + (t & 31) * 8 * z, y () + (t >> 5) * 8 * z, 32 * z, 8 * z);
					continue;
				}
				fl_color (k == TileProps::CRUMBLE ? fl_rgb_color (255, 200, 0) : k ? fl_rgb_color (0, 220, 255) : fl_rgb_color (0, 230, 80));
				int X = x () + (t & 31) * 8 * z + 8 * z - 1, Y = y () + (t >> 5) * 8 * z + 1;
				fl_polygon (X - 5, Y, X, Y, X, Y + 5);
			}
	}
	int handle (int e) override {
		if (e == FL_PUSH) {
			int cell = ed->sprites ? 16 : 8, per = ed->sprites ? 16 : 32;
			int cx = (Fl::event_x () - x ()) / (cell * z), cy = (Fl::event_y () - y ()) / (cell * z);
			if (cx >= 0 && cx < per && cy >= 0 && cy * cell < ed->sheet.h) ed->select (cy * per + cx);
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The picture being edited                                                */
/* ====================================================================== */

class PixelCanvas : public Fl_Widget {
	PixelEditor *ed;
	std::vector<uint8_t> start;         // the picture when the button went down
	int ax = -1, ay = -1, lx = -1, ly = -1, colour = PX_INK;
	bool down = false;
public:
	int hx = -1, hy = -1;               // the pixel under the mouse
	PixelCanvas (int x, int y, int w, int h, PixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	int zoom () const { return std::max (1, std::min (40, std::min ((w () - 16) / ed->pic_w (), (h () - 16) / ed->pic_h ()))); }
	int ox () const { return x () + (w () - ed->pic_w () * zoom ()) / 2; }
	int oy () const { return y () + (h () - ed->pic_h () * zoom ()) / 2; }

	void draw () override {
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		int z = zoom (), X = ox (), Y = oy (), W = ed->pic_w (), H = ed->pic_h ();
		std::vector<uint8_t> p = ed->get_pic ();
		bool autop = ed->sprites && !ed->own_mask ();
		for (int y = 0; y < H; y ++)
			for (int x = 0; x < W; x ++) {
				fl_color (px_colour (ed->sprites, p [y * W + x], x, y, autop));
				fl_rectf (X + x * z, Y + y * z, z, z);
			}
		if (z >= 6) {
			fl_color (fl_rgb_color (90, 90, 100));
			for (int x = 1; x < W; x ++) if (x % 8) fl_yxline (X + x * z, Y, Y + H * z - 1);
			for (int y = 1; y < H; y ++) if (y % 8) fl_xyline (X, Y + y * z, X + W * z - 1);
		}
		fl_color (T.out_info);
		for (int x = 8; x < W; x += 8) fl_yxline (X + x * z, Y, Y + H * z - 1);
		for (int y = 8; y < H; y += 8) fl_xyline (X, Y + y * z, X + W * z - 1);
		fl_color (T.canvas_grid);
		fl_rect (X - 1, Y - 1, W * z + 2, H * z + 2);
		/* tiles: the number of each character */
		if (!ed->sprites && z >= 8) {
			fl_font (FL_HELVETICA, 10);
			for (int r = 0; r < ed->ph; r ++)
				for (int c = 0; c < ed->pw; c ++) {
					char b [8];
					snprintf (b, sizeof b, "%d", ed->sel + r * ed->pw + c);
					fl_color (T.out_warn);
					fl_draw (b, X + c * 8 * z + 2, Y + r * 8 * z + 11);
				}
		}
		if (hx >= 0 && hx < W && hy >= 0 && hy < H) {
			fl_color (FL_YELLOW);
			fl_rect (X + hx * z, Y + hy * z, z, z);
		}
	}

	bool cell (int &cx, int &cy) {
		int z = zoom ();
		cx = (Fl::event_x () - ox ()) / z; cy = (Fl::event_y () - oy ()) / z;
		if (Fl::event_x () < ox ()) cx = -1;
		if (Fl::event_y () < oy ()) cy = -1;
		return cx >= 0 && cy >= 0 && cx < ed->pic_w () && cy < ed->pic_h ();
	}

	static void line (std::vector<uint8_t> &p, int W, int H, int x0, int y0, int x1, int y1, int c) {
		int dx = abs (x1 - x0), dy = -abs (y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
		for (;;) {
			if (x0 >= 0 && y0 >= 0 && x0 < W && y0 < H) p [y0 * W + x0] = (uint8_t) c;
			if (x0 == x1 && y0 == y1) break;
			int e2 = 2 * err;
			if (e2 >= dy) { err += dy; x0 += sx; }
			if (e2 <= dx) { err += dx; y0 += sy; }
		}
	}

	void shape (int bx, int by) {
		int W = ed->pic_w (), H = ed->pic_h ();
		std::vector<uint8_t> p = start;
		bx = std::clamp (bx, 0, W - 1); by = std::clamp (by, 0, H - 1);
		if (ed->tool == 1) line (p, W, H, ax, ay, bx, by, colour);
		else {
			int x0 = std::min (ax, bx), x1 = std::max (ax, bx), y0 = std::min (ay, by), y1 = std::max (ay, by);
			for (int y = y0; y <= y1; y ++)
				for (int x = x0; x <= x1; x ++)
					if (ed->tool == 3 || x == x0 || x == x1 || y == y0 || y == y1) p [y * W + x] = (uint8_t) colour;
		}
		ed->put_pic (p, start);
	}

	void flood (int x0, int y0) {
		int W = ed->pic_w (), H = ed->pic_h ();
		std::vector<uint8_t> p = start;
		int from = p [y0 * W + x0];
		if (from == colour) return;
		std::vector<std::pair<int, int>> st { { x0, y0 } };
		while (!st.empty ()) {
			auto [x, y] = st.back ();
			st.pop_back ();
			if (x < 0 || y < 0 || x >= W || y >= H || p [y * W + x] != from) continue;
			p [y * W + x] = (uint8_t) colour;
			st.push_back ({ x + 1, y }); st.push_back ({ x - 1, y }); st.push_back ({ x, y + 1 }); st.push_back ({ x, y - 1 });
		}
		ed->put_pic (p, start);
	}

	int handle (int e) override {
		int cx, cy;
		switch (e) {
		case FL_ENTER: return 1;
		case FL_LEAVE: hx = hy = -1; redraw (); return 1;
		case FL_MOVE:
			cell (cx, cy);
			if (cx != hx || cy != hy) { hx = cx; hy = cy; redraw (); ed->update_labels (); }
			return 1;
		case FL_PUSH: {
			take_focus ();
			if (!cell (cx, cy)) return 1;
			colour = ed->col [Fl::event_button () == FL_RIGHT_MOUSE ? 1 : 0];
			start = ed->get_pic ();
			ed->snapshot ();
			down = true;
			ax = lx = cx; ay = ly = cy;
			int W = ed->pic_w ();
			if (ed->tool == 0) {
				std::vector<uint8_t> p = start;
				p [cy * W + cx] = (uint8_t) colour;
				ed->put_pic (p, start);
			} else if (ed->tool == 4) flood (cx, cy);
			else shape (cx, cy);
			ed->touch ();
			return 1;
		}
		case FL_DRAG: {
			if (!down) return 1;
			cell (cx, cy);
			hx = cx; hy = cy;
			if (ed->tool == 0) {
				if (cx == lx && cy == ly) return 1;
				std::vector<uint8_t> p = ed->get_pic ();
				line (p, ed->pic_w (), ed->pic_h (), lx, ly, cx, cy, colour);
				/* the stroke so far against the picture before it */
				ed->put_pic (p, start);
				lx = cx; ly = cy;
			} else if (ed->tool == 1 || ed->tool == 2 || ed->tool == 3) shape (cx, cy);
			else return 1;
			ed->touch ();
			return 1;
		}
		case FL_RELEASE:
			down = false;
			return 1;
		case FL_FOCUS: case FL_UNFOCUS: return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* How it looks: the pattern repeated; the frames over a background        */
/* ====================================================================== */

class PatternPreview : public Fl_Widget {
	PixelEditor *ed;
public:
	PatternPreview (int x, int y, int w, int h, PixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		const Theme &T = theme ();
		fl_push_clip (x (), y (), w (), h ());
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		Sheet &s = ed->sheet;
		if (!ed->sprites) {
			/* the pattern, as a room draws it: tile + (row % H) * W + (col % W) */
			int z = 2;
			for (int r = 0; r * 8 * z < h (); r ++)
				for (int c = 0; c * 8 * z < w (); c ++) {
					int t = ed->sel + (r % ed->ph) * ed->pw + (c % ed->pw);
					for (int y = 0; y < 8; y ++)
						for (int x = 0; x < 8; x ++) {
							fl_color (s.tile_px (t, x, y) ? fl_rgb_color (230, 230, 230) : fl_rgb_color (0, 0, 0));
							fl_rectf (this->x () + (c * 8 + x) * z, this->y () + (r * 8 + y) * z, z, z);
						}
				}
		} else {
			/* stripes behind: what shows through, what the paper hides */
			for (int yy = 0; yy < h (); yy += 4) {
				fl_color ((yy / 4) & 1 ? fl_rgb_color (0, 0, 200) : fl_rgb_color (0, 160, 200));
				fl_rectf (x (), y () + yy, w (), 4);
			}
			int z = 3, f0 = ed->sel, X = x () + 8;
			bool face = false;
			for (auto &f : ed->figs) if (ed->sel >= f.first && ed->sel <= f.first + 1) { f0 = f.first; face = f.face; }
			for (int m = 0; m < (face ? 2 : 1); m ++)
				for (int k = 0; k < 2 && f0 + k < s.frames (); k ++) {
					Frame fr = s.frame (f0 + k);
					for (int y = 0; y < 16; y ++)
						for (int x = 0; x < 16; x ++) {
							int v = fr.s [y][m ? 15 - x : x];
							if (v == PX_CLEAR) continue;
							fl_color (v == PX_INK ? fl_rgb_color (255, 255, 0) : fl_rgb_color (0, 0, 0));
							fl_rectf (X + x * z, this->y () + 8 + y * z, z, z);
						}
					X += 16 * z + 8;
				}
		}
		fl_pop_clip ();
	}
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

PixelEditor::PixelEditor (int x, int y, int w, int h, const std::string &png) : Editor (x, y, w, h), path (png) {
	sprites = base_name (png).find ("sprite") != std::string::npos;
	if (sprites) { col [0] = PX_INK; col [1] = PX_CLEAR; }
	figures_path = join (png.substr (0, png.size () - base_name (png).size ()), "sprites.txt");
	tprops_path = join (png.substr (0, png.size () - base_name (png).size ()), "tiles.txt");
	build (x, y, w, h);
	end ();
	reload ();
	relabel ();
}

void PixelEditor::build (int x, int y, int w, int h) {
	const int PW = 300;
	sheet_scroll = new Fl_Scroll (x + 6, y + 6, w - 12, 140);
	sheet_scroll->box (FL_FLAT_BOX);
	sheet_view = new SheetView (x + 6, y + 6, 512, 128, this);
	sheet_scroll->end ();
	canvas = new PixelCanvas (x + 6, y + 152, w - PW - 18, h - 158, this);
	int px = x + w - PW - 6, py = y + 152;
	panel = new Fl_Group (px, py, PW, h - 158);
	l_sel = new Fl_Box (px, py, PW, 50);
	l_sel->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP | FL_ALIGN_CLIP); l_sel->labelsize (12);
	py += 52;
	/* tiles: the size; sprites: rows and the mask */
	l_pattern = new Fl_Box (px, py, 130, 24);
	l_pattern->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_pattern->labelsize (12);
	s_w = new Fl_Spinner (px + 150, py, 50, 24, "W");
	s_h = new Fl_Spinner (px + 230, py, 50, 24, "H");
	for (Fl_Spinner *s : { s_w, s_h }) {
		s->range (1, 8);
		s->callback ([] (Fl_Widget *, void *d) { PixelEditor *e = (PixelEditor *) d; e->set_size ((int) e->s_w->value (), (int) e->s_h->value ()); }, this);
	}
	b_addrow = new Fl_Button (px, py, 120, 24);
	b_addrow->labelsize (12);
	b_addrow->callback ([] (Fl_Widget *, void *d) { ((PixelEditor *) d)->add_row (); }, this);
	b_mask = new Fl_Button (px + 126, py, PW - 126, 24);
	b_mask->labelsize (12);
	b_mask->callback ([] (Fl_Widget *, void *d) { ((PixelEditor *) d)->toggle_mask (); }, this);
	py += 30;
	l_tools = new Fl_Box (px, py, PW, 18);
	l_tools->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_tools->labelfont (FL_HELVETICA_BOLD); l_tools->labelsize (12);
	py += 18;
	for (int i = 0; i < 5; i ++) {
		t_btn [i] = new Fl_Button (px + i * 60, py, 58, 24);
		t_btn [i]->type (FL_RADIO_BUTTON);
		t_btn [i]->labelsize (11);
		t_btn [i]->callback ([] (Fl_Widget *w, void *d) { ((PixelEditor *) d)->set_tool ((int) (intptr_t) w->user_data ()); });
		t_btn [i]->user_data ((void *) (intptr_t) i);
	}
	/* the user_data of the tool buttons is their number: find the editor through the parents */
	for (int i = 0; i < 5; i ++)
		t_btn [i]->callback ([] (Fl_Widget *w, void *n) {
			for (Fl_Widget *p = w->parent (); p; p = p->parent ())
				if (PixelEditor *e = dynamic_cast<PixelEditor *> (p)) { e->set_tool ((int) (intptr_t) n); return; }
		}, (void *) (intptr_t) i);
	py += 30;
	l_colours = new Fl_Box (px, py, PW, 18);
	l_colours->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_colours->labelfont (FL_HELVETICA_BOLD); l_colours->labelsize (12);
	py += 18;
	for (int i = 0; i < 3; i ++) {
		c_btn [i] = new Fl_Button (px + i * 76, py, 72, 28);
		c_btn [i]->labelsize (11);
		c_btn [i]->box (FL_BORDER_BOX);
		c_btn [i]->callback ([] (Fl_Widget *w, void *n) {
			for (Fl_Widget *p = w->parent (); p; p = p->parent ())
				if (PixelEditor *e = dynamic_cast<PixelEditor *> (p)) {
					int c = (int) (intptr_t) n;
					e->set_colour (Fl::event_button () == FL_RIGHT_MOUSE ? 1 : 0, e->sprites ? c : (c ? PX_PAPER : PX_INK));
					return;
				}
		}, (void *) (intptr_t) (i == 0 ? PX_INK : i == 1 ? PX_PAPER : PX_CLEAR));
	}
	b_swap = new Fl_Button (px + 230, py, 70, 28, "Swap (X)");
	b_swap->labelsize (11);
	b_swap->callback ([] (Fl_Widget *, void *d) { PixelEditor *e = (PixelEditor *) d; std::swap (e->col [0], e->col [1]); e->update_labels (); }, this);
	py += 34;
	l_ops = new Fl_Box (px, py, PW, 18);
	l_ops->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_ops->labelfont (FL_HELVETICA_BOLD); l_ops->labelsize (12);
	py += 18;
	static const char *glyph [11] = { "Flip H", "Flip V", "@redo", "@<-", "@->", "@8->", "@2->", "Inv", "@1+", "Copy", "Paste" };
	for (int i = 0; i < 11; i ++) {
		o_btn [i] = new Fl_Button (px + (i % 6) * 50, py + (i / 6) * 28, 48, 26, glyph [i]);
		o_btn [i]->labelsize (11);
		o_btn [i]->callback ([] (Fl_Widget *w, void *n) {
			for (Fl_Widget *p = w->parent (); p; p = p->parent ())
				if (PixelEditor *e = dynamic_cast<PixelEditor *> (p)) { e->op ((int) (intptr_t) n); return; }
		}, (void *) (intptr_t) i);
	}
	py += 60;
	preview = new PatternPreview (px, py, PW, 112, this);
	py += 116;
	/* tiles: what the tile does (gfx/tiles.txt) */
	l_does = new Fl_Box (px, py, PW, 18);
	l_does->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_does->labelfont (FL_HELVETICA_BOLD); l_does->labelsize (12);
	py += 18;
	ch_does = new Fl_Choice (px, py, PW, 24);
	ch_does->textsize (12);
	ch_does->callback ([] (Fl_Widget *, void *d) { ((PixelEditor *) d)->set_tprops (); }, this);
	k_face = new Fl_Check_Button (px, py + 28, PW, 24);   /* (where in_frames is: tiles only) */
	k_face->labelsize (12);
	k_face->callback ([] (Fl_Widget *w, void *d) { ((PixelEditor *) d)->set_face (((Fl_Check_Button *) w)->value ()); }, this);
	k_face->hide ();
	py += 28;
	in_frames = new Fl_Input (px + 70, py, PW - 70, 24);
	in_frames->align (FL_ALIGN_LEFT); in_frames->labelsize (12); in_frames->textsize (12);
	in_frames->when (FL_WHEN_CHANGED);
	in_frames->callback ([] (Fl_Widget *, void *d) { ((PixelEditor *) d)->set_tprops (); }, this);
	py += 30;
	l_note = new Fl_Box (px, py, PW, std::max (40, y + h - py - 6));
	l_note->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP | FL_ALIGN_CLIP); l_note->labelsize (11);
	panel->resizable (l_note);
	panel->end ();
	resizable (canvas);
}

void PixelEditor::load_figures () {
	figs.clear ();
	for (const std::string &l : read_lines (figures_path)) {
		auto w = words (l);
		if (w.size () >= 2 && isdigit ((unsigned char) w [0][0])) figs.push_back ({ atoi (w [0].c_str ()), w [1], w.size () > 2 && w [2] == "face" });
	}
}

/* sprites.txt: "face" on the line of the selected frame's figure, or not
   (the rest of the line, and the file, as they were) */
void PixelEditor::set_face (bool on) {
	int f0 = -1;
	for (auto &f : figs) if (sel >= f.first && sel <= f.first + 1) f0 = f.first;
	if (f0 < 0) return;
	std::vector<std::string> ls = read_lines (figures_path);
	bool done = false;
	for (std::string &l : ls) {
		std::string code = l.substr (0, l.find ('#')), rest = l.substr (code.size ());
		auto w = words (code);
		if (w.size () < 2 || !isdigit ((unsigned char) w [0][0]) || atoi (w [0].c_str ()) != f0) continue;
		std::string n = w [0];
		while (n.size () < 2) n += ' ';
		std::string nm = w [1];
		while (nm.size () < 9) nm += ' ';
		std::string out = n + " " + nm + (on ? " face" : "");     /* "6  devil     face" */
		for (size_t j = 2; j < w.size (); j ++) if (w [j] != "face") out += " " + w [j];   /* anything after */
		while (!out.empty () && out.back () == ' ') out.pop_back ();
		if (!rest.empty ()) out += "  " + rest;
		l = out;
		done = true;
		break;
	}
	if (!done) return;
	std::string text;
	for (auto &l : ls) text += l + "\n";
	if (!write_file (figures_path, text)) { fl_alert ("%s", trf ("msg.cant_write", figures_path).c_str ()); return; }
	load_figures ();
	update_labels ();
	redraw ();
	if (g_file_changed) g_file_changed (figures_path);
}

void PixelEditor::layout_sheet () {
	int sh = std::min (sheet.h * 2 + 4, 260);
	sheet_scroll->resize (x () + 6, y () + 6, w () - 12, std::max (sh, 40));
	sheet_view->resize (sheet_scroll->x (), sheet_scroll->y (), sheet.w * 2, sheet.h * 2);
	int top = sheet_scroll->y () + sheet_scroll->h () + 6;
	int PW = panel->w ();
	canvas->resize (x () + 6, top, w () - PW - 18, y () + h () - top - 6);
	/* the panel's children move with it */
	int dy = top - panel->y ();
	if (dy) {
		for (int i = 0; i < panel->children (); i ++) {
			Fl_Widget *c = panel->child (i);
			c->position (c->x (), c->y () + dy);
		}
		panel->resize (panel->x (), top, PW, y () + h () - top - 6);
		l_note->size (l_note->w (), std::max (40, panel->y () + panel->h () - l_note->y ()));
	}
	init_sizes ();
	panel->init_sizes ();
	redraw ();
}

void PixelEditor::reload () {
	if (!sheet.load (path, sprites)) {
		/* none yet: a blank sheet of the right size */
		sheet.w = 256; sheet.h = sprites ? 32 : 64;
		sheet.rgb.assign ((size_t) sheet.w * sheet.h * 3, 0);
	}
	load_figures ();
	if (!sprites) { tprops.load (tprops_path); tprops_dirty = false; }
	undo_s.clear (); redo_s.clear ();
	modified = false;
	if (sprites && sel >= sheet.frames ()) sel = 0;
	layout_sheet ();
	update_labels ();
	if (on_change) on_change (this);
}

bool PixelEditor::save () {
	if (tprops_dirty) {
		if (!tprops.save (tprops_path)) { fl_alert ("%s", trf ("msg.cant_write", tprops_path).c_str ()); return false; }
		tprops_dirty = false;
		if (g_file_changed) g_file_changed (tprops_path);
		if (!modified && on_change) on_change (this);
	}
	if (!modified) return true;
	if (!sheet.save (path)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	if (on_change) on_change (this);
	if (g_file_changed) g_file_changed (path);
	return true;
}

/* ---------------------------------------------------------------------- */

std::vector<uint8_t> PixelEditor::get_pic () const {
	int W = pic_w (), H = pic_h ();
	std::vector<uint8_t> p ((size_t) W * H);
	if (sprites) {
		Frame fr = sheet.frame (sel);
		for (int y = 0; y < 16; y ++) for (int x = 0; x < 16; x ++) p [y * 16 + x] = fr.s [y][x];
	} else
		for (int y = 0; y < H; y ++)
			for (int x = 0; x < W; x ++)
				p [y * W + x] = sheet.tile_px (sel + (y / 8) * pw + x / 8, x & 7, y & 7) ? PX_INK : PX_PAPER;
	return p;
}

bool PixelEditor::own_mask () const { return sprites && sheet.frame (sel).own_mask; }

/* the picture back into the sheet. Sprites with the automatic mask keep it
   while what was painted agrees with it; painting paper where it gives
   none (or see-through where it gives paper) gives the frame its own */
void PixelEditor::put_pic (const std::vector<uint8_t> &p, const std::vector<uint8_t> &before) {
	int W = pic_w (), H = pic_h ();
	if (!sprites) {
		for (int y = 0; y < H; y ++)
			for (int x = 0; x < W; x ++)
				sheet.set_tile_px (sel + (y / 8) * pw + x / 8, x & 7, y & 7, p [y * W + x] == PX_INK);
		return;
	}
	Frame fr;
	fr.own_mask = own_mask ();
	for (int y = 0; y < 16; y ++) for (int x = 0; x < 16; x ++) fr.s [y][x] = p [y * 16 + x];
	if (!fr.own_mask) {
		Frame a = fr;
		for (int y = 0; y < 16; y ++) for (int x = 0; x < 16; x ++) if (a.s [y][x] != PX_INK) a.s [y][x] = PX_CLEAR;
		auto_paper (a);
		bool agrees = true;
		for (int i = 0; i < 256; i ++) {
			int y = i / 16, x = i % 16;
			if (p [i] == before [i] || p [i] == a.s [y][x]) continue;
			if (p [i] == PX_CLEAR && before [i] == PX_INK) continue;     /* ink rubbed out */
			agrees = false;
		}
		if (agrees) fr = a;
		else {
			/* its own mask: the automatic one, and what was painted */
			for (int i = 0; i < 256; i ++) if (p [i] == before [i]) fr.s [i / 16][i % 16] = a.s [i / 16][i % 16];
			fr.own_mask = true;
		}
	}
	if (fr.own_mask) {
		/* the file says "own mask" with red: a frame with no see-through pixel can't */
		bool clear = false;
		for (int i = 0; i < 256; i ++) if (fr.s [i / 16][i % 16] == PX_CLEAR) clear = true;
		if (!clear) { fl_beep (); warning = tr ("pixel.need_clear"); return; }
	}
	sheet.put_frame (sel, fr);
}

void PixelEditor::snapshot () {
	if (undo_s.size () == MAX_UNDO) undo_s.erase (undo_s.begin ());
	std::vector<unsigned char> s = sheet.rgb;
	s.push_back ((unsigned char) (sheet.h / 16));     /* the height too: rows can be added */
	undo_s.push_back (std::move (s));
	redo_s.clear ();
}

static void restore (Sheet &sh, std::vector<unsigned char> s) {
	sh.h = s.back () * 16;
	s.pop_back ();
	sh.rgb = std::move (s);
}

void PixelEditor::undo () {
	if (undo_s.empty ()) return;
	std::vector<unsigned char> cur = sheet.rgb;
	cur.push_back ((unsigned char) (sheet.h / 16));
	redo_s.push_back (std::move (cur));
	int h0 = sheet.h;
	restore (sheet, undo_s.back ());
	undo_s.pop_back ();
	if (sheet.h != h0) layout_sheet ();
	touch ();
}

void PixelEditor::redo () {
	if (redo_s.empty ()) return;
	std::vector<unsigned char> cur = sheet.rgb;
	cur.push_back ((unsigned char) (sheet.h / 16));
	undo_s.push_back (std::move (cur));
	int h0 = sheet.h;
	restore (sheet, redo_s.back ());
	redo_s.pop_back ();
	if (sheet.h != h0) layout_sheet ();
	touch ();
}

void PixelEditor::touch () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
	sheet_view->redraw ();
	canvas->redraw ();
	preview->redraw ();
	update_labels ();
	show_tprops ();
}

/* the selected tile's line of gfx/tiles.txt into the panel */
void PixelEditor::show_tprops () {
	if (sprites) return;
	int t = sel;
	bool can = t > 0 && t < 255;
	ch_does->value (can ? tprops.kind [t] : 0);
	const std::vector<int> &f = tprops.kind [t] == TileProps::CRUMBLE ? tprops.crumble [t] : tprops.anim [t];
	std::string s = can ? TileProps::list_text (f) : "";
	if (s != in_frames->value ()) in_frames->value (s.c_str ());
	if (can) { ch_does->activate (); in_frames->activate (); }
	else { ch_does->deactivate (); in_frames->deactivate (); }
}

/* ... and back */
void PixelEditor::set_tprops () {
	int t = sel;
	if (sprites || t <= 0 || t >= 255) return;
	int k = ch_does->value ();
	std::vector<int> f = TileProps::parse_list (in_frames->value ());
	if (k == TileProps::PUSH) {                 /* one push block a game */
		if (t > 251) { show_tprops (); return; }
		for (int i = 1; i < 255; i ++) if (tprops.kind [i] == TileProps::PUSH) tprops.kind [i] = TileProps::NONE;
	}
	tprops.kind [t] = k;
	if (k == TileProps::CRUMBLE) { tprops.crumble [t] = f; tprops.anim [t].clear (); }
	else { tprops.anim [t] = f; tprops.crumble [t].clear (); }
	tprops_dirty = true;
	sheet_view->redraw ();
	if (on_change) on_change (this);
}

void PixelEditor::select (int i) {
	int max = sprites ? sheet.frames () - 1 : 256 - pw * ph;
	sel = std::clamp (i, 0, std::max (0, max));
	sheet_view->redraw ();
	canvas->redraw ();
	preview->redraw ();
	update_labels ();
	show_tprops ();
}


void PixelEditor::set_size (int w, int h) {
	pw = std::clamp (w, 1, 8); ph = std::clamp (h, 1, 8);
	if (sel + pw * ph > 256) sel = 256 - pw * ph;
	s_w->value (pw); s_h->value (ph);
	select (sel);
}

void PixelEditor::set_tool (int t) {
	tool = t;
	for (int i = 0; i < 5; i ++) t_btn [i]->value (i == t);
}

void PixelEditor::set_colour (int b, int c) { col [b] = c; update_labels (); }

void PixelEditor::op (int which) {
	int W = pic_w (), H = pic_h ();
	std::vector<uint8_t> p = get_pic (), q = p;
	auto at = [&] (int x, int y) { return p [((y + H) % H) * W + (x + W) % W]; };
	switch (which) {
	case 0: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = p [y * W + W - 1 - x]; break;
	case 1: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = p [(H - 1 - y) * W + x]; break;
	case 2:
		if (W != H) { fl_beep (); return; }
		for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = p [(W - 1 - x) * W + y];
		break;
	case 3: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x + 1, y); break;
	case 4: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x - 1, y); break;
	case 5: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x, y + 1); break;
	case 6: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x, y - 1); break;
	case 7:
		for (auto &v : q) {
			if (!sprites) v = v == PX_INK ? PX_PAPER : PX_INK;
			else if (own_mask ()) { if (v != PX_CLEAR) v = v == PX_INK ? PX_PAPER : PX_INK; }
			else v = v == PX_INK ? PX_CLEAR : PX_INK;
		}
		break;
	case 8: for (auto &v : q) v = sprites ? PX_CLEAR : PX_PAPER; break;
	case 9: clip.w = W; clip.h = H; clip.s = p; return;
	case 10:
		if (!clip.w) return;
		for (int y = 0; y < H && y < clip.h; y ++) for (int x = 0; x < W && x < clip.w; x ++) q [y * W + x] = clip.s [y * clip.w + x];
		break;
	}
	if (q == p) return;
	snapshot ();
	if (sprites && !own_mask () && (which <= 6 || which == 8)) {
		/* moved or cleared: the automatic mask follows the ink */
		for (auto &v : q) if (v != PX_INK) v = PX_CLEAR;
		std::vector<uint8_t> b = q;
		put_pic (q, b);
	} else put_pic (q, p);
	touch ();
}

void PixelEditor::add_row () {
	if (!sprites) return;
	snapshot ();
	sheet.add_row ();
	layout_sheet ();
	select (sheet.frames () - 16);
	touch ();
}

/* a frame's own mask <-> the automatic one */
void PixelEditor::toggle_mask () {
	if (!sprites) return;
	Frame fr = sheet.frame (sel);
	snapshot ();
	if (fr.own_mask) {
		for (int y = 0; y < 16; y ++) for (int x = 0; x < 16; x ++) if (fr.s [y][x] != PX_INK) fr.s [y][x] = PX_CLEAR;
		fr.own_mask = false;
	} else {
		bool clear = false;
		for (int y = 0; y < 16; y ++) for (int x = 0; x < 16; x ++) if (fr.s [y][x] == PX_CLEAR) clear = true;
		if (!clear) fr.s [0][0] = PX_CLEAR;
		fr.own_mask = true;
	}
	sheet.put_frame (sel, fr);
	touch ();
}

void PixelEditor::update_labels () {
	static std::string sl, nt;
	char b [200];
	if (sprites) {
		std::string what;
		if (sel < 6) what = tr (("pixel.player" + std::to_string (sel)).c_str ());
		int fi = -1;
		for (size_t i = 0; i < figs.size (); i ++) if (sel >= figs [i].first && sel <= figs [i].first + 1) fi = (int) i;
		if (fi >= 0) what = figs [fi].name + " " + std::to_string (sel - figs [fi].first + 1) + "/2";
		if (fi >= 0) {
			static std::string fl;
			fl = trf ("pixel.face", figs [fi].name);
			k_face->copy_label (fl.c_str ());
			k_face->value (figs [fi].face);
			k_face->show ();
		} else k_face->hide ();
		snprintf (b, sizeof b, "%s %d%s%s", tr ("pixel.frame"), sel, what.empty () ? "" : ": ", what.c_str ());
		sl = b;
		sl += "\n";
		sl += own_mask () ? tr ("pixel.own_mask") : tr ("pixel.auto_mask");
		b_mask->label (own_mask () ? tr ("pixel.to_auto") : tr ("pixel.to_own"));
	} else {
		if (pw * ph == 1) snprintf (b, sizeof b, "%s %d", tr ("pixel.tile"), sel);
		else snprintf (b, sizeof b, tr ("pixel.tiles"), sel, sel + pw * ph - 1, sel, pw, ph);
		sl = b;
		if (sel < 64) { sl += "\n"; sl += tr ("pixel.font"); }
	}
	if (canvas->hx >= 0 && canvas->hy >= 0 && canvas->hx < pic_w () && canvas->hy < pic_h ()) {
		snprintf (b, sizeof b, "   (%d, %d)", canvas->hx, canvas->hy);
		sl += b;
	}
	l_sel->label (sl.c_str ());
	/* the colour buttons: which mouse button has which */
	static const char *ck [3] = { "pixel.ink", "pixel.paper", "pixel.clear" };
	static const int cv [3] = { PX_INK, PX_PAPER, PX_CLEAR };
	static std::string cl [3];
	for (int i = 0; i < 3; i ++) {
		cl [i] = tr (ck [i]);
		if (col [0] == cv [i]) cl [i] += " ◀";
		if (col [1] == cv [i]) cl [i] += " ▶";
		c_btn [i]->label (cl [i].c_str ());
		c_btn [i]->color (px_colour (sprites, cv [i], 0, 0, false));
		c_btn [i]->labelcolor (cv [i] == PX_INK ? (sprites ? FL_WHITE : FL_BLACK) : cv [i] == PX_PAPER ? (sprites ? FL_BLACK : FL_WHITE) : FL_WHITE);
	}
	nt = warning.empty () ? tr (sprites ? "pixel.help_sprites" : "pixel.help_tiles") : warning;
	warning.clear ();
	l_note->label (nt.c_str ());
	redraw ();
}

int PixelEditor::handle (int e) {
	if (e == FL_KEYBOARD && !(Fl::event_state () & FL_ALT)) {
		int k = Fl::event_key ();
		bool ctrl = Fl::event_state () & FL_CTRL, shift = Fl::event_state () & FL_SHIFT;
		if (ctrl) {
			if (k == 'z') { if (shift) redo (); else undo (); return 1; }
			if (k == 'y') { redo (); return 1; }
			if (k == 'c') { op (9); return 1; }
			if (k == 'v') { op (10); return 1; }
			return Editor::handle (e);
		}
		switch (k) {
		case 'p': set_tool (0); return 1;
		case 'l': set_tool (1); return 1;
		case 'r': set_tool (2); return 1;
		case 'f': set_tool (3); return 1;
		case 'b': set_tool (4); return 1;
		case 'x': std::swap (col [0], col [1]); update_labels (); return 1;
		case 'h': op (0); return 1;
		case 'v': op (1); return 1;
		case 't': op (2); return 1;
		case 'i': op (7); return 1;
		case FL_Delete: op (8); return 1;
		case FL_Left: if (shift) select (sel - 1); else op (3); return 1;
		case FL_Right: if (shift) select (sel + 1); else op (4); return 1;
		case FL_Up: if (shift) select (sel - (sprites ? 16 : 32)); else op (5); return 1;
		case FL_Down: if (shift) select (sel + (sprites ? 16 : 32)); else op (6); return 1;
		case FL_Page_Up: select (sel - 1); return 1;
		case FL_Page_Down: select (sel + 1); return 1;
		}
	}
	return Editor::handle (e);
}

void PixelEditor::relabel () {
	static const char *tk [5] = { "pixel.pencil", "pixel.line", "pixel.box", "pixel.fbox", "pixel.fill" };
	for (int i = 0; i < 5; i ++) t_btn [i]->label (tr (tk [i]));
	static const char *ok [11] = { "pixel.op_fliph", "pixel.op_flipv", "pixel.op_rotate", "pixel.op_left", "pixel.op_right",
	                               "pixel.op_up", "pixel.op_down", "pixel.op_invert", "pixel.op_clear", "pixel.op_copy", "pixel.op_paste" };
	for (int i = 0; i < 11; i ++) o_btn [i]->tooltip (tr (ok [i]));
	static const struct { int i; const char *k; } txt [] = { { 0, "pixel.b_fliph" }, { 1, "pixel.b_flipv" }, { 7, "pixel.b_invert" }, { 9, "pixel.b_copy" }, { 10, "pixel.b_paste" } };
	for (auto &t : txt) o_btn [t.i]->label (tr (t.k));
	b_swap->label (tr ("pixel.swap"));
	l_tools->label (tr ("pixel.tools"));
	l_colours->label (tr ("pixel.colours"));
	l_ops->label (tr ("pixel.ops"));
	l_pattern->label (tr ("pixel.pattern"));
	b_addrow->label (tr ("pixel.add_row"));
	s_w->value (pw); s_h->value (ph);
	l_does->label (tr ("pixel.does"));
	in_frames->label (tr ("pixel.frames"));
	in_frames->tooltip (tr ("pixel.frames_tip"));
	{
		int v = ch_does->value ();
		ch_does->clear ();
		for (const char *k : { "pixel.does_none", "pixel.does_left", "pixel.does_right", "pixel.does_crumble", "pixel.does_push" }) {
			std::string s = tr (k);
			std::string esc;
			for (char ch : s) { if (ch == '/' || ch == '&' || ch == '_' || ch == '\\') esc += '\\'; esc += ch; }
			ch_does->add (esc.c_str ());
		}
		ch_does->value (v < 0 ? 0 : v);
	}
	if (sprites) { l_pattern->hide (); s_w->hide (); s_h->hide (); c_btn [2]->show (); b_addrow->show (); b_mask->show ();
		l_does->hide (); ch_does->hide (); in_frames->hide (); }
	else { l_pattern->show (); s_w->show (); s_h->show (); c_btn [2]->hide (); b_addrow->hide (); b_mask->hide ();
		l_does->show (); ch_does->show (); in_frames->show (); show_tprops (); }
	set_tool (tool);
	update_labels ();
}

void PixelEditor::theme_changed () { redraw (); }

void PixelEditor::test_paint (int x, int y, int c) {
	std::vector<uint8_t> p = get_pic (), b = p;
	if (x < 0 || y < 0 || x >= pic_w () || y >= pic_h ()) return;
	snapshot ();
	p [y * pic_w () + x] = (uint8_t) c;
	put_pic (p, b);
	touch ();
}
