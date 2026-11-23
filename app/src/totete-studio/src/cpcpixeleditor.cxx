/*
 * TOTETE Studio - cpcpixeleditor.cxx
 */
#include "cpcpixeleditor.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_PNG_Image.H>
#include <sstream>
#include <algorithm>
#include <cstring>
extern "C" {
#include "totete.h"
}

#define MAX_UNDO 64

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

static Fl_Color fw_colour (int c) {
	const unsigned char *q = cpc_rgb [c % 27];
	return fl_rgb_color (q [0], q [1], q [2]);
}

/* gfx/palette.txt: 16 firmware colours (else the tools' default) */
static void palette_read (const std::string &dir, unsigned char *pal) {
	memcpy (pal, cpc_default_pal, 16);
	int k = 0;
	for (const std::string &l : read_lines (join (dir, "gfx/palette.txt")))
		for (auto &w : words (l)) if (k < 16) pal [k ++] = (unsigned char) std::clamp (atoi (w.c_str ()), 0, 26);
}

static bool palette_write (const std::string &dir, const unsigned char *pal) {
	std::string p = join (dir, "gfx/palette.txt"), t;
	for (const std::string &l : read_lines (p)) if (!l.empty () && l [0] == '#') t += l + "\n";
	if (t.empty ()) t = "# The 16 pens: CPC firmware colours (0-26). Pen 0 is see-through in the\n# sprites (any colour on screen).\n";
	for (int i = 0; i < 16; i ++) t += std::to_string (pal [i]) + (i == 7 || i == 15 ? "\n" : " ");
	return write_file (p, t);
}

/* a PNG as pens: the nearest palette colour; sprites: transparent = 0 */
static bool png_pens (const std::string &png, const unsigned char *pal, bool spr, int &w, int &h, std::vector<uint8_t> &out) {
	Fl_PNG_Image img (png.c_str ());
	if (img.fail () || img.w () < 1 || !img.data () || !img.data () [0]) return false;
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
	w = img.w (); h = img.h ();
	out.assign ((size_t) w * h, 0);
	for (int y = 0; y < h; y ++)
		for (int x = 0; x < w; x ++) {
			const unsigned char *p = d + y * ld + x * depth;
			int r, g, b, a = depth == 4 ? p [3] : depth == 2 ? p [1] : 255;
			if (depth >= 3) { r = p [0]; g = p [1]; b = p [2]; } else r = g = b = p [0];
			if (a < 128) { out [y * w + x] = 0; continue; }
			int best = spr ? 1 : 0, bd = 1 << 30;
			for (int i = spr ? 1 : 0; i < 16; i ++) {
				const unsigned char *q = cpc_rgb [pal [i]];
				int dd = (r - q [0]) * (r - q [0]) + (g - q [1]) * (g - q [1]) + (b - q [2]) * (b - q [2]);
				if (dd < bd) { bd = dd; best = i; }
			}
			out [y * w + x] = (uint8_t) best;
		}
	return true;
}

static bool pens_png (const std::string &png, const unsigned char *pal, bool spr, int w, int h, const std::vector<uint8_t> &pens) {
	int d = spr ? 4 : 3;
	std::vector<unsigned char> px ((size_t) w * h * d);
	for (int i = 0; i < w * h; i ++) {
		const unsigned char *q = cpc_rgb [pal [pens [i] & 15]];
		unsigned char *o = &px [(size_t) i * d];
		o [0] = q [0]; o [1] = q [1]; o [2] = q [2];
		if (spr) o [3] = pens [i] ? 255 : 0;
	}
	return fl_write_png (png.c_str (), (const char *) px.data (), w, h, d) == 0;
}

/* ====================================================================== */
/* The sheet                                                               */
/* ====================================================================== */

class CSheetView : public Fl_Widget {
	CpcPixelEditor *ed;
public:
	CSheetView (int x, int y, int w, int h, CpcPixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	/* a mode 0 pixel: 4 x 2 screen pixels */
	void draw () override {
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		int W = ed->sw, H = ed->sh;
		std::vector<unsigned char> big ((size_t) W * 4 * H * 2 * 3);
		for (int yy = 0; yy < H * 2; yy ++)
			for (int xx = 0; xx < W * 4; xx ++) {
				int sx = xx / 4, sy = yy / 2, pen = ed->pens [sy * W + sx];
				unsigned char *o = &big [((size_t) yy * W * 4 + xx) * 3];
				if (ed->sprites && pen == 0) { int c = ((xx / 4 + yy / 4) & 1) ? 70 : 50; o [0] = o [1] = o [2] = c; continue; }
				const unsigned char *q = cpc_rgb [ed->pal [pen]];
				o [0] = q [0]; o [1] = q [1]; o [2] = q [2];
			}
		fl_draw_image (big.data (), x (), y (), W * 4, H * 2, 3);
		int cw = ed->sprites ? 32 : 16, ch = ed->sprites ? 32 : 16;
		fl_color (fl_rgb_color (70, 70, 90));
		for (int cx = cw; cx < W * 4; cx += cw) fl_yxline (x () + cx, y (), y () + H * 2 - 1);
		for (int cy = ch; cy < H * 2; cy += ch) fl_xyline (x (), y () + cy, x () + W * 4 - 1);
		fl_color (FL_YELLOW);
		fl_line_style (FL_SOLID, 2);
		if (ed->sprites) fl_rect (x () + (ed->sel & 15) * 32, y () + (ed->sel >> 4) * 32, 32, 32);
		else
			for (int i = 0; i < ed->pw * ed->ph; i ++) {
				int t = ed->sel + i;
				fl_rect (x () + (t & 31) * 16, y () + (t >> 5) * 16, 16, 16);
			}
		fl_line_style (0);
	}
	int handle (int e) override {
		if (e == FL_PUSH) {
			int cw = ed->sprites ? 32 : 16, per = ed->sprites ? 16 : 32;
			int cx = (Fl::event_x () - x ()) / cw, cy = (Fl::event_y () - y ()) / cw;
			if (cx >= 0 && cx < per && cy >= 0 && cy * (ed->sprites ? 16 : 8) < ed->sh) ed->select (cy * per + cx);
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The picture                                                             */
/* ====================================================================== */

class CPixelCanvas : public Fl_Widget {
	CpcPixelEditor *ed;
	std::vector<uint8_t> start;
	int ax = -1, ay = -1, lx = -1, ly = -1, colour = 1;
	bool down = false;
public:
	int hx = -1, hy = -1;
	CPixelCanvas (int x, int y, int w, int h, CpcPixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	/* a pixel is zx wide, z tall (zx = 2z) */
	int zoom () const { return std::max (1, std::min (30, std::min ((w () - 16) / (ed->pic_w () * 2), (h () - 16) / ed->pic_h ()))); }
	int ox () const { return x () + (w () - ed->pic_w () * zoom () * 2) / 2; }
	int oy () const { return y () + (h () - ed->pic_h () * zoom ()) / 2; }
	void draw () override {
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		int z = zoom (), zx = z * 2, X = ox (), Y = oy (), W = ed->pic_w (), H = ed->pic_h ();
		std::vector<uint8_t> p = ed->get_pic ();
		for (int y = 0; y < H; y ++)
			for (int x = 0; x < W; x ++) {
				int pen = p [y * W + x];
				if (ed->sprites && pen == 0) fl_color (((x + y) & 1) ? fl_rgb_color (150, 150, 158) : fl_rgb_color (120, 120, 128));
				else fl_color (ed->pen_colour (pen));
				fl_rectf (X + x * zx, Y + y * z, zx, z);
			}
		if (z >= 5) {
			fl_color (fl_rgb_color (90, 90, 100));
			for (int x = 1; x < W; x ++) if (x % 4) fl_yxline (X + x * zx, Y, Y + H * z - 1);
			for (int y = 1; y < H; y ++) if (y % 8) fl_xyline (X, Y + y * z, X + W * zx - 1);
		}
		fl_color (T.out_info);
		if (!ed->sprites) {
			for (int x = 4; x < W; x += 4) fl_yxline (X + x * zx, Y, Y + H * z - 1);
			for (int y = 8; y < H; y += 8) fl_xyline (X, Y + y * z, X + W * zx - 1);
		}
		fl_color (T.canvas_grid);
		fl_rect (X - 1, Y - 1, W * zx + 2, H * z + 2);
		if (!ed->sprites && z >= 8) {
			fl_font (FL_HELVETICA, 10);
			fl_color (T.out_warn);
			for (int r = 0; r < ed->ph; r ++)
				for (int c = 0; c < ed->pw; c ++) {
					char b [8];
					snprintf (b, sizeof b, "%d", ed->sel + r * ed->pw + c);
					fl_draw (b, X + c * 4 * zx + 2, Y + r * 8 * z + 11);
				}
		}
		if (hx >= 0 && hx < W && hy >= 0 && hy < H) {
			fl_color (FL_YELLOW);
			fl_rect (X + hx * zx, Y + hy * z, zx, z);
		}
	}
	bool cell (int &cx, int &cy) {
		int z = zoom ();
		cx = Fl::event_x () < ox () ? -1 : (Fl::event_x () - ox ()) / (z * 2);
		cy = Fl::event_y () < oy () ? -1 : (Fl::event_y () - oy ()) / z;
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
		ed->put_pic (p);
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
		ed->put_pic (p);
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
			if (ed->tool == 0) { std::vector<uint8_t> p = start; p [cy * ed->pic_w () + cx] = (uint8_t) colour; ed->put_pic (p); }
			else if (ed->tool == 4) flood (cx, cy);
			else shape (cx, cy);
			ed->touch ();
			return 1;
		}
		case FL_DRAG:
			if (!down) return 1;
			cell (cx, cy);
			hx = cx; hy = cy;
			if (ed->tool == 0) {
				if (cx == lx && cy == ly) return 1;
				std::vector<uint8_t> p = ed->get_pic ();
				line (p, ed->pic_w (), ed->pic_h (), lx, ly, cx, cy, colour);
				ed->put_pic (p);
				lx = cx; ly = cy;
			} else if (ed->tool >= 1 && ed->tool <= 3) shape (cx, cy);
			else return 1;
			ed->touch ();
			return 1;
		case FL_RELEASE: down = false; return 1;
		case FL_FOCUS: case FL_UNFOCUS: return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The preview: the pattern repeated; the figure over stripes              */
/* ====================================================================== */

class CPreview : public Fl_Widget {
	CpcPixelEditor *ed;
public:
	CPreview (int x, int y, int w, int h, CpcPixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		const Theme &T = theme ();
		fl_push_clip (x (), y (), w (), h ());
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		if (!ed->sprites) {
			for (int r = 0; r * 16 < h (); r ++)
				for (int c = 0; c * 16 < w (); c ++) {
					int t = ed->sel + (r % ed->ph) * ed->pw + (c % ed->pw);
					for (int yy = 0; yy < 8; yy ++)
						for (int xx = 0; xx < 4; xx ++) {
							fl_color (ed->pen_colour (ed->pen_at ((t & 31) * 4 + xx, (t >> 5) * 8 + yy)));
							fl_rectf (x () + c * 16 + xx * 4, y () + r * 16 + yy * 2, 4, 2);
						}
				}
		} else {
			for (int yy = 0; yy < h (); yy += 4) {
				fl_color ((yy / 4) & 1 ? fl_rgb_color (0, 0, 200) : fl_rgb_color (0, 160, 200));
				fl_rectf (x (), y () + yy, w (), 4);
			}
			int f0 = ed->sel, X = x () + 8;
			bool face = false;
			for (auto &f : ed->figs) if (ed->sel >= f.first && ed->sel <= f.first + 1) { f0 = f.first; face = f.face; }
			for (int m = 0; m < (face ? 2 : 1); m ++)
				for (int k = 0; k < 2 && f0 + k < (ed->sh / 16) * 16; k ++) {
					int n = f0 + k;
					for (int yy = 0; yy < 16; yy ++)
						for (int xx = 0; xx < 8; xx ++) {
							int pen = ed->pen_at ((n & 15) * 8 + (m ? 7 - xx : xx), (n >> 4) * 16 + yy);
							if (!pen) continue;
							fl_color (ed->pen_colour (pen));
							fl_rectf (X + xx * 6, y () + 8 + yy * 3, 6, 3);
						}
					X += 56;
				}
		}
		fl_pop_clip ();
	}
};

/* ====================================================================== */
/* The 16 pens: left click the first, right click the second               */
/* ====================================================================== */

class CPenBox : public Fl_Widget {
	CpcPixelEditor *ed;
public:
	CPenBox (int x, int y, int w, int h, CpcPixelEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		int cw = w () / 8, chh = h () / 2;
		for (int i = 0; i < 16; i ++) {
			int X = x () + (i % 8) * cw, Y = y () + (i / 8) * chh;
			fl_color (ed->pen_colour (i));
			fl_rectf (X + 1, Y + 1, cw - 2, chh - 2);
			if (ed->sprites && i == 0) {        /* see-through */
				fl_color (fl_rgb_color (140, 140, 140));
				for (int k = 0; k < cw - 2; k += 4) fl_line (X + 1 + k, Y + 1, X + 1, Y + 1 + k);
			}
			const unsigned char *q = cpc_rgb [ed->pal [i]];
			bool light = q [0] + q [1] + q [2] > 380;
			fl_color (light ? FL_BLACK : FL_WHITE);
			fl_font (FL_HELVETICA_BOLD, 11);
			char b [8];
			snprintf (b, sizeof b, "%d%s%s", i, ed->col [0] == i ? "\xe2\x97\x80" : "", ed->col [1] == i ? "\xe2\x96\xb6" : "");
			fl_draw (b, X + 3, Y + chh - 5);
			fl_color (theme ().canvas_grid);
			fl_rect (X, Y, cw, chh);
		}
	}
	int handle (int e) override {
		if (e == FL_PUSH) {
			int cw = w () / 8, chh = h () / 2;
			int i = (Fl::event_x () - x ()) / cw + ((Fl::event_y () - y ()) / chh) * 8;
			if (i >= 0 && i < 16) ed->set_pen (Fl::event_button () == FL_RIGHT_MOUSE ? 1 : 0, i);
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

CpcPixelEditor::CpcPixelEditor (int x, int y, int w, int h, const std::string &png, const std::string &d)
	: Editor (x, y, w, h), path (png), dir (d) {
	sprites = base_name (png).find ("sprite") != std::string::npos;
	if (sprites) { col [0] = 1; col [1] = 0; }
	build (x, y, w, h);
	end ();
	reload ();
	relabel ();
}

void CpcPixelEditor::build (int x, int y, int w, int h) {
	const int PW = 300;
	sheet_scroll = new Fl_Scroll (x + 6, y + 6, w - 12, 140);
	sheet_scroll->box (FL_FLAT_BOX);
	sheet_view = new CSheetView (x + 6, y + 6, 512, 128, this);
	sheet_scroll->end ();
	canvas = new CPixelCanvas (x + 6, y + 152, w - PW - 18, h - 158, this);
	int px = x + w - PW - 6, py = y + 152;
	panel = new Fl_Group (px, py, PW, h - 158);
	l_sel = new Fl_Box (px, py, PW, 36);
	l_sel->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP | FL_ALIGN_CLIP); l_sel->labelsize (12);
	py += 38;
	l_pattern = new Fl_Box (px, py, 130, 24);
	l_pattern->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_pattern->labelsize (12);
	s_w = new Fl_Spinner (px + 150, py, 50, 24, "W");
	s_h = new Fl_Spinner (px + 230, py, 50, 24, "H");
	for (Fl_Spinner *s : { s_w, s_h }) {
		s->range (1, 8);
		s->callback ([] (Fl_Widget *, void *d) { CpcPixelEditor *e = (CpcPixelEditor *) d; e->set_size ((int) e->s_w->value (), (int) e->s_h->value ()); }, this);
	}
	b_addrow = new Fl_Button (px, py, 120, 24);
	b_addrow->labelsize (12);
	b_addrow->callback ([] (Fl_Widget *, void *d) { ((CpcPixelEditor *) d)->add_row (); }, this);
	py += 30;
	l_tools = new Fl_Box (px, py, PW, 18);
	l_tools->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_tools->labelfont (FL_HELVETICA_BOLD); l_tools->labelsize (12);
	py += 18;
	for (int i = 0; i < 5; i ++) {
		t_btn [i] = new Fl_Button (px + i * 60, py, 58, 24);
		t_btn [i]->type (FL_RADIO_BUTTON);
		t_btn [i]->labelsize (11);
		t_btn [i]->callback ([] (Fl_Widget *w, void *n) {
			for (Fl_Widget *p = w->parent (); p; p = p->parent ())
				if (CpcPixelEditor *e = dynamic_cast<CpcPixelEditor *> (p)) { e->set_tool ((int) (intptr_t) n); return; }
		}, (void *) (intptr_t) i);
	}
	py += 30;
	l_colours = new Fl_Box (px, py, PW, 18);
	l_colours->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_colours->labelfont (FL_HELVETICA_BOLD); l_colours->labelsize (12);
	py += 18;
	penbox = new CPenBox (px, py, PW, 52, this);
	py += 56;
	b_swap = new Fl_Button (px, py, 120, 24);
	b_swap->labelsize (11);
	b_swap->callback ([] (Fl_Widget *, void *d) { CpcPixelEditor *e = (CpcPixelEditor *) d; std::swap (e->col [0], e->col [1]); e->update_labels (); }, this);
	b_pal = new Fl_Button (px + 126, py, PW - 126, 24);
	b_pal->labelsize (11);
	b_pal->callback ([] (Fl_Widget *, void *d) { ((CpcPixelEditor *) d)->edit_palette (); }, this);
	py += 30;
	l_ops = new Fl_Box (px, py, PW, 18);
	l_ops->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_ops->labelfont (FL_HELVETICA_BOLD); l_ops->labelsize (12);
	py += 18;
	static const char *glyph [10] = { "", "", "@<-", "@->", "@8->", "@2->", "", "@1+", "", "" };
	for (int i = 0; i < 10; i ++) {
		o_btn [i] = new Fl_Button (px + (i % 5) * 60, py + (i / 5) * 28, 58, 26, glyph [i]);
		o_btn [i]->labelsize (11);
		o_btn [i]->callback ([] (Fl_Widget *w, void *n) {
			for (Fl_Widget *p = w->parent (); p; p = p->parent ())
				if (CpcPixelEditor *e = dynamic_cast<CpcPixelEditor *> (p)) { e->op ((int) (intptr_t) n); return; }
		}, (void *) (intptr_t) i);
	}
	py += 60;
	preview = new CPreview (px, py, PW, 64, this);
	py += 68;
	l_note = new Fl_Box (px, py, PW, std::max (40, y + h - py - 6));
	l_note->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP | FL_ALIGN_CLIP); l_note->labelsize (11);
	panel->resizable (l_note);
	panel->end ();
	resizable (canvas);
}

void CpcPixelEditor::layout_sheet () {
	int vh = std::min (sh * 2 + 4, 260);
	sheet_scroll->resize (x () + 6, y () + 6, Editor::w () - 12, std::max (vh, 40));
	sheet_view->resize (sheet_scroll->x (), sheet_scroll->y (), sw * 4, sh * 2);
	int top = sheet_scroll->y () + sheet_scroll->h () + 6;
	int PW = panel->w ();
	canvas->resize (x () + 6, top, Editor::w () - PW - 18, y () + Editor::h () - top - 6);
	int dy = top - panel->y ();
	if (dy) {
		for (int i = 0; i < panel->children (); i ++) {
			Fl_Widget *c = panel->child (i);
			c->position (c->x (), c->y () + dy);
		}
		panel->resize (panel->x (), top, PW, y () + Editor::h () - top - 6);
		l_note->size (l_note->w (), std::max (40, panel->y () + panel->h () - l_note->y ()));
	}
	init_sizes ();
	panel->init_sizes ();
	redraw ();
}

bool CpcPixelEditor::load_png () {
	int W, H;
	std::vector<uint8_t> p;
	if (!png_pens (path, pal, sprites, W, H, p) || W != 128) return false;
	sw = W; sh = H; pens = p;
	return true;
}

void CpcPixelEditor::reload () {
	palette_read (dir, pal);
	if (!load_png ()) {
		sw = 128; sh = sprites ? 32 : 64;
		pens.assign ((size_t) sw * sh, 0);
	}
	figs.clear ();
	for (const std::string &l : read_lines (join (dir, "gfx/sprites.txt"))) {
		auto ww = words (l);
		if (ww.size () >= 2 && isdigit ((unsigned char) ww [0][0])) figs.push_back ({ atoi (ww [0].c_str ()), ww [1], ww.size () > 2 && ww [2] == "face" });
	}
	undo_s.clear (); redo_s.clear ();
	modified = false;
	if (sprites && sel >= (sh / 16) * 16) sel = 0;
	layout_sheet ();
	update_labels ();
	if (on_change) on_change (this);
}

bool CpcPixelEditor::save () {
	if (!modified) return true;
	if (!pens_png (path, pal, sprites, sw, sh, pens)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	if (on_change) on_change (this);
	if (g_file_changed) g_file_changed (path);
	return true;
}

Fl_Color CpcPixelEditor::pen_colour (int pen) const { return fw_colour (pal [pen & 15]); }

void CpcPixelEditor::sheet_xy (int px, int py, int &sx, int &sy) const {
	if (sprites) { sx = (sel & 15) * 8 + px; sy = (sel >> 4) * 16 + py; return; }
	int t = sel + (py / 8) * pw + px / 4;
	sx = (t & 31) * 4 + (px & 3); sy = (t >> 5) * 8 + (py & 7);
}

std::vector<uint8_t> CpcPixelEditor::get_pic () const {
	int W = pic_w (), H = pic_h ();
	std::vector<uint8_t> p ((size_t) W * H);
	for (int y = 0; y < H; y ++)
		for (int x = 0; x < W; x ++) { int sx, sy; sheet_xy (x, y, sx, sy); p [y * W + x] = (uint8_t) pen_at (sx, sy); }
	return p;
}

void CpcPixelEditor::put_pic (const std::vector<uint8_t> &p) {
	int W = pic_w (), H = pic_h ();
	for (int y = 0; y < H; y ++)
		for (int x = 0; x < W; x ++) {
			int sx, sy;
			sheet_xy (x, y, sx, sy);
			if (sx < sw && sy < sh) pens [sy * sw + sx] = p [y * W + x] & 15;
		}
}

void CpcPixelEditor::snapshot () {
	if (undo_s.size () == MAX_UNDO) undo_s.erase (undo_s.begin ());
	std::vector<uint8_t> s = pens;
	s.push_back ((uint8_t) (sh / 16));
	undo_s.push_back (std::move (s));
	redo_s.clear ();
}

static void restore (std::vector<uint8_t> &pens, int &h, std::vector<uint8_t> s) {
	h = s.back () * 16;
	s.pop_back ();
	pens = std::move (s);
}

void CpcPixelEditor::undo () {
	if (undo_s.empty ()) return;
	std::vector<uint8_t> cur = pens; cur.push_back ((uint8_t) (sh / 16));
	redo_s.push_back (std::move (cur));
	int h0 = sh;
	restore (pens, sh, undo_s.back ());
	undo_s.pop_back ();
	if (sh != h0) layout_sheet ();
	touch ();
}

void CpcPixelEditor::redo () {
	if (redo_s.empty ()) return;
	std::vector<uint8_t> cur = pens; cur.push_back ((uint8_t) (sh / 16));
	undo_s.push_back (std::move (cur));
	int h0 = sh;
	restore (pens, sh, redo_s.back ());
	redo_s.pop_back ();
	if (sh != h0) layout_sheet ();
	touch ();
}

void CpcPixelEditor::touch () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
	sheet_view->redraw (); canvas->redraw (); preview->redraw ();
	update_labels ();
}

void CpcPixelEditor::select (int i) {
	int max = sprites ? (sh / 16) * 16 - 1 : 256 - pw * ph;
	sel = std::clamp (i, 0, std::max (0, max));
	sheet_view->redraw (); canvas->redraw (); preview->redraw ();
	update_labels ();
}

void CpcPixelEditor::set_size (int W, int H) {
	pw = std::clamp (W, 1, 8); ph = std::clamp (H, 1, 8);
	if (sel + pw * ph > 256) sel = 256 - pw * ph;
	s_w->value (pw); s_h->value (ph);
	select (sel);
}

void CpcPixelEditor::set_tool (int t) {
	tool = t;
	for (int i = 0; i < 5; i ++) t_btn [i]->value (i == t);
}

void CpcPixelEditor::set_pen (int b, int pen) { col [b] = pen & 15; update_labels (); }

void CpcPixelEditor::op (int which) {
	int W = pic_w (), H = pic_h ();
	std::vector<uint8_t> p = get_pic (), q = p;
	auto at = [&] (int x, int y) { return p [((y + H) % H) * W + (x + W) % W]; };
	switch (which) {
	case 0: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = p [y * W + W - 1 - x]; break;
	case 1: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = p [(H - 1 - y) * W + x]; break;
	case 2: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x + 1, y); break;
	case 3: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x - 1, y); break;
	case 4: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x, y + 1); break;
	case 5: for (int y = 0; y < H; y ++) for (int x = 0; x < W; x ++) q [y * W + x] = at (x, y - 1); break;
	case 6: for (auto &v : q) v = v == col [0] ? col [1] : v == col [1] ? col [0] : v; break;
	case 7: for (auto &v : q) v = 0; break;
	case 8: clip.w = W; clip.h = H; clip.s = p; return;
	case 9:
		if (!clip.w) return;
		for (int y = 0; y < H && y < clip.h; y ++) for (int x = 0; x < W && x < clip.w; x ++) q [y * W + x] = clip.s [y * clip.w + x];
		break;
	}
	if (q == p) return;
	snapshot ();
	put_pic (q);
	touch ();
}

void CpcPixelEditor::add_row () {
	if (!sprites) return;
	snapshot ();
	pens.resize ((size_t) sw * (sh + 16), 0);
	sh += 16;
	layout_sheet ();
	select ((sh / 16) * 16 - 16);
	touch ();
}

/* ---------------------------------------------------------------------- */
/* The palette: 16 pens, 27 colours. Both PNGs follow (their pixels are    */
/* the pens' colours).                                                     */
/* ---------------------------------------------------------------------- */

static bool recolour (const std::string &png, const unsigned char *from, const unsigned char *to, bool spr) {
	int W, H;
	std::vector<uint8_t> p;
	if (!file_exists (png)) return true;
	if (!png_pens (png, from, spr, W, H, p)) return false;
	return pens_png (png, to, spr, W, H, p);
}

bool CpcPixelEditor::test_palette (int pen, int c) {
	unsigned char np [16];
	memcpy (np, pal, 16);
	np [pen & 15] = (unsigned char) std::clamp (c, 0, 26);
	if (modified) save ();
	if (!recolour (join (dir, "gfx/tiles.png"), pal, np, false) || !recolour (join (dir, "gfx/sprites.png"), pal, np, true)) return false;
	if (!palette_write (dir, np)) return false;
	reload ();
	if (g_file_changed) {
		g_file_changed (join (dir, "gfx/tiles.png"));
		g_file_changed (join (dir, "gfx/sprites.png"));
		g_file_changed (join (dir, "gfx/palette.txt"));
	}
	return true;
}

void CpcPixelEditor::edit_palette () {
	unsigned char np [16];
	memcpy (np, pal, 16);
	static int cur;
	cur = col [0];
	Fl_Double_Window win (520, 250, tr ("cpcpix.palette_title"));
	Fl_Box head (10, 6, 500, 20, tr ("cpcpix.palette_help"));
	head.align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); head.labelsize (12);
	struct Ctx { unsigned char *np; Fl_Button *pens [16]; Fl_Window *w; } ctx;
	ctx.np = np; ctx.w = &win;
	for (int i = 0; i < 16; i ++) {
		ctx.pens [i] = new Fl_Button (10 + i * 31, 32, 29, 40);
		ctx.pens [i]->copy_label (std::to_string (i).c_str ());
		ctx.pens [i]->box (FL_BORDER_BOX);
		ctx.pens [i]->color (fw_colour (np [i]));
		ctx.pens [i]->callback ([] (Fl_Widget *w, void *d) {
			Ctx *c = (Ctx *) d;
			for (int k = 0; k < 16; k ++) if (c->pens [k] == w) cur = k;
			for (int k = 0; k < 16; k ++) c->pens [k]->labelfont (k == cur ? FL_HELVETICA_BOLD : FL_HELVETICA), c->pens [k]->labelsize (k == cur ? 16 : 12);
			c->w->redraw ();
		}, &ctx);
	}
	for (int c = 0; c < 27; c ++) {
		Fl_Button *b = new Fl_Button (10 + (c % 9) * 55, 84 + (c / 9) * 36, 52, 32);
		b->copy_label (std::to_string (c).c_str ());
		b->box (FL_BORDER_BOX);
		b->color (fw_colour (c));
		const unsigned char *q = cpc_rgb [c];
		b->labelcolor (q [0] + q [1] + q [2] > 380 ? FL_BLACK : FL_WHITE);
		b->user_data ((void *) (intptr_t) c);
		b->callback ([] (Fl_Widget *w, void *) {
			Ctx *c = (Ctx *) w->window ()->user_data ();
			c->np [cur] = (unsigned char) (intptr_t) w->user_data ();
			c->pens [cur]->color (fw_colour (c->np [cur]));
			c->w->redraw ();
		});
	}
	win.user_data (&ctx);
	for (int k = 0; k < 16; k ++) ctx.pens [k]->labelfont (k == cur ? FL_HELVETICA_BOLD : FL_HELVETICA), ctx.pens [k]->labelsize (k == cur ? 16 : 12);
	Fl_Button ok (300, 210, 100, 28, tr ("button.ok"));
	Fl_Button cancel (410, 210, 100, 28, tr ("button.cancel"));
	static int answer;
	answer = 0;
	ok.callback ([] (Fl_Widget *w, void *) { answer = 1; w->window ()->hide (); });
	cancel.callback ([] (Fl_Widget *w, void *) { answer = 0; w->window ()->hide (); });
	win.end ();
	win.set_modal ();
	win.position (window ()->x () + (window ()->w () - win.w ()) / 2, window ()->y () + (window ()->h () - win.h ()) / 2);
	win.show ();
	while (win.shown ()) Fl::wait ();
	if (!answer || !memcmp (np, pal, 16)) return;
	/* pens of the same colour can't be told apart in the PNGs */
	for (int i = 0; i < 16; i ++)
		for (int j = i + 1; j < 16; j ++)
			if (np [i] == np [j] && !(sprites && i == 0)) {
				if (fl_choice ("%s", tr ("button.cancel"), tr ("button.ok"), 0, trf ("cpcpix.same_colour", std::to_string (i), std::to_string (j)).c_str ()) != 1) return;
				i = 16; break;
			}
	if (modified) save ();
	if (!recolour (join (dir, "gfx/tiles.png"), pal, np, false) || !recolour (join (dir, "gfx/sprites.png"), pal, np, true) || !palette_write (dir, np)) {
		fl_alert ("%s", tr ("cpcpix.palette_failed"));
		return;
	}
	reload ();
	if (g_file_changed) {
		g_file_changed (join (dir, "gfx/tiles.png"));
		g_file_changed (join (dir, "gfx/sprites.png"));
	}
}

void CpcPixelEditor::update_labels () {
	static std::string sl, nt;
	char b [200];
	if (sprites) {
		std::string what;
		if (sel < 6) what = tr (("pixel.player" + std::to_string (sel)).c_str ());
		for (auto &f : figs) if (sel >= f.first && sel <= f.first + 1) what = f.name + (f.face ? " (face)" : "") + " " + std::to_string (sel - f.first + 1) + "/2";
		snprintf (b, sizeof b, "%s %d%s%s", tr ("pixel.frame"), sel, what.empty () ? "" : ": ", what.c_str ());
		sl = b;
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
	nt = tr (sprites ? "cpcpix.help_sprites" : "cpcpix.help_tiles");
	l_note->label (nt.c_str ());
	penbox->redraw ();
	redraw ();
}

int CpcPixelEditor::handle (int e) {
	if (e == FL_KEYBOARD && !(Fl::event_state () & FL_ALT)) {
		int k = Fl::event_key ();
		bool ctrl = Fl::event_state () & FL_CTRL, shift = Fl::event_state () & FL_SHIFT;
		if (ctrl) {
			if (k == 'z') { if (shift) redo (); else undo (); return 1; }
			if (k == 'y') { redo (); return 1; }
			if (k == 'c') { op (8); return 1; }
			if (k == 'v') { op (9); return 1; }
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
		case 'i': op (6); return 1;
		case FL_Delete: op (7); return 1;
		case FL_Left: if (shift) select (sel - 1); else op (2); return 1;
		case FL_Right: if (shift) select (sel + 1); else op (3); return 1;
		case FL_Up: if (shift) select (sel - (sprites ? 16 : 32)); else op (4); return 1;
		case FL_Down: if (shift) select (sel + (sprites ? 16 : 32)); else op (5); return 1;
		case FL_Page_Up: select (sel - 1); return 1;
		case FL_Page_Down: select (sel + 1); return 1;
		}
	}
	return Editor::handle (e);
}

void CpcPixelEditor::relabel () {
	static const char *tk [5] = { "pixel.pencil", "pixel.line", "pixel.box", "pixel.fbox", "pixel.fill" };
	for (int i = 0; i < 5; i ++) t_btn [i]->label (tr (tk [i]));
	static const char *ok [10] = { "pixel.op_fliph", "pixel.op_flipv", "pixel.op_left", "pixel.op_right", "pixel.op_up",
	                               "pixel.op_down", "cpcpix.op_swap", "pixel.op_clear", "pixel.op_copy", "pixel.op_paste" };
	for (int i = 0; i < 10; i ++) o_btn [i]->tooltip (tr (ok [i]));
	o_btn [0]->label (tr ("pixel.b_fliph")); o_btn [1]->label (tr ("pixel.b_flipv"));
	o_btn [6]->label (tr ("cpcpix.b_swap"));
	o_btn [8]->label (tr ("pixel.b_copy")); o_btn [9]->label (tr ("pixel.b_paste"));
	b_swap->label (tr ("pixel.swap"));
	b_pal->label (tr ("cpcpix.palette"));
	l_tools->label (tr ("pixel.tools"));
	l_colours->label (tr ("cpcpix.pens"));
	l_ops->label (tr ("pixel.ops"));
	l_pattern->label (tr ("pixel.pattern"));
	b_addrow->label (tr ("pixel.add_row"));
	s_w->value (pw); s_h->value (ph);
	if (sprites) { l_pattern->hide (); s_w->hide (); s_h->hide (); b_addrow->show (); }
	else { l_pattern->show (); s_w->show (); s_h->show (); b_addrow->hide (); }
	set_tool (tool);
	update_labels ();
}

void CpcPixelEditor::theme_changed () { redraw (); }

void CpcPixelEditor::test_paint (int x, int y, int pen) {
	std::vector<uint8_t> p = get_pic ();
	if (x < 0 || y < 0 || x >= pic_w () || y >= pic_h ()) return;
	snapshot ();
	p [y * pic_w () + x] = (uint8_t) (pen & 15);
	put_pic (p);
	touch ();
}
