/*
 * TOTETE Studio - roomeditor.cxx
 */
#include "roomeditor.h"
#include "roomopt.h"
#include "tileprops.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "settings.h"
#include "pixels.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Scroll.H>
#include <sstream>
#include <cmath>
#include <algorithm>

#define PANEL_W 330

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::string s;
	bool q = false;
	for (char c : l) {
		if (!q && c == '#') break;
		if (c == '"') { q = !q; continue; }
		if (!q && (c == ' ' || c == '\t')) { if (!s.empty ()) w.push_back (s); s.clear (); }
		else s += c;
	}
	if (!s.empty ()) w.push_back (s);
	return w;
}

static int to_int (const std::string &s) {
	if (s.size () > 2 && s [0] == '0' && (s [1] == 'x' || s [1] == 'X')) return (int) strtol (s.c_str () + 2, 0, 16);
	if (!s.empty () && s [0] == '$') return (int) strtol (s.c_str () + 1, 0, 16);
	return atoi (s.c_str ());
}

std::string Baddie::line (bool tiles) const {
	if (is_raw) return raw;
	char b [200];
	snprintf (b, sizeof b, "%-9s %d %d %d %d %d %s %d", beh.c_str (), v [0], v [1], v [2], v [3], v [4],
	          tiles ? std::to_string (tile).c_str () : fig.c_str (), ink);
	return b;
}

/* ====================================================================== */
/* The tileset                                                             */
/* ====================================================================== */

class TilePicker : public Fl_Widget {
	RoomEditor *ed;
public:
	TilePicker (int x, int y, RoomEditor *e) : Fl_Widget (x, y, 16 * 17 + 1, 16 * 17 + 1), ed (e) {}
	void draw () override {
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		unsigned char ir, ig, ib, pr, pg, pb;
		int a = ed->attr, br = (a & 64) ? 8 : 0;
		zx_colour ((a & 7) | br, ir, ig, ib);
		zx_colour (((a >> 3) & 7) | br, pr, pg, pb);
		/* paper and ink the same: still visible */
		if (ir == pr && ig == pg && ib == pb) { ir = 255 - pr; ig = 255 - pg; ib = 255 - pb; }
		unsigned char px [16 * 16 * 3];
		for (int t = 0; t < 256; t ++) {
			for (int yy = 0; yy < 16; yy ++)
				for (int xx = 0; xx < 16; xx ++) {
					unsigned char *o = px + (yy * 16 + xx) * 3;
					if (ed->rooms.cpc) { ed->rooms.tile_px (t, xx / 2, yy / 2, 0, o); continue; }
					bool ink = ed->rooms.tile_row (t, yy / 2) & (128 >> (xx / 2));
					o [0] = ink ? ir : pr; o [1] = ink ? ig : pg; o [2] = ink ? ib : pb;
				}
			fl_draw_image (px, x () + 1 + (t % 16) * 17, y () + 1 + (t / 16) * 17, 16, 16, 3);
		}
		/* the chosen tile(s) */
		int n = ed->tool == 3 ? ed->pw * ed->ph : ed->tool == 4 ? 2 : 1;
		fl_color (T.sel);
		for (int k = 0; k < n; k ++) {
			int t = (ed->tile + k) & 255;
			fl_rect (x () + (t % 16) * 17, y () + (t / 16) * 17, 18, 18);
		}
		fl_color (FL_RED);
		fl_rect (x () + (ed->tile % 16) * 17 - 1, y () + (ed->tile / 16) * 17 - 1, 20, 20);
	}
	int handle (int e) override {
		if (e == FL_PUSH || (e == FL_DRAG && Fl::event_button () == FL_LEFT_MOUSE)) {
			int c = (Fl::event_x () - x () - 1) / 17, r = (Fl::event_y () - y () - 1) / 17;
			if (c < 0 || c > 15 || r < 0 || r > 15) return 1;
			ed->tile = r * 16 + c;
			if (ed->tool == 0 && ed->sel >= 0) ed->from_controls ();
			ed->panel_redraw ();
			char b [64];
			snprintf (b, sizeof b, "%s %d", tr ("room.tile"), ed->tile);
			ed->status_text (b);
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* the piece the tool draws, as big as fits */
class PiecePreview : public Fl_Widget {
	RoomEditor *ed;
public:
	PiecePreview (int x, int y, int w, int h, RoomEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		fl_color (theme ().canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		if (ed->tool == 0) return;
		if (ed->tool >= 5) {                /* blocks: the colour; piece: the piece */
			const ArtPiece *a = ed->tool == 6 ? art_get (ed->piece) : nullptr;
			if (ed->tool == 5) {
				unsigned char r, g, b;
				zx_colour ((ed->attr & 7) | ((ed->attr & 64) ? 8 : 0), r, g, b);
				fl_color (fl_rgb_color (r, g, b));
				fl_rectf (x () + w () / 2 - 16, y () + h () / 2 - 16, 32, 32);
				fl_color (FL_GRAY);
				fl_rect (x () + w () / 2 - 16, y () + h () / 2 - 16, 32, 32);
				return;
			}
			if (!a) return;
			int z = std::max (1, std::min (4, std::min ((w () - 4) / (a->w * 8), (h () - 4) / (a->h * 8))));
			ed->draw_art (*a, x () + (w () - a->w * 8 * z) / 2, y () + (h () - a->h * 8 * z) / 2, z);
			return;
		}
		/* a pattern twice each way (once if that doesn't fit), a zigzag 4 x 3,
		   a rect 3 x 2, a char once */
		int cols = 1, rows = 1;
		if (ed->tool == 3) {
			cols = ed->pw * 2; rows = ed->ph * 2;
			if (cols * 8 > w () - 4 || rows * 8 > h () - 4) { cols = ed->pw; rows = ed->ph; }
		} else if (ed->tool == 4) { cols = 4; rows = 3; }
		else if (ed->tool == 2) { cols = 3; rows = 2; }
		int z = std::max (1, std::min (4, std::min ((w () - 4) / (cols * 8), (h () - 4) / (rows * 8))));
		int W = cols * 8 * z, H = rows * 8 * z;
		fl_push_clip (x () + 1, y () + 1, w () - 2, h () - 2);
		ed->draw_piece (x () + (w () - W) / 2, y () + (h () - H) / 2, z, cols, rows);
		fl_pop_clip ();
	}
};

/* a piece of block art at X, Y, z pixels a Spectrum pixel (fractions of
   1/2 too: z2 = 2 z) */
void RoomEditor::draw_art (const ArtPiece &a, int X, int Y, int z) const {
	std::vector<unsigned char> px ((size_t) 8 * z * 8 * z * 3);
	for (int r = 0; r < a.h; r ++)
		for (int c = 0; c < a.w; c ++) {
			int v = a.cells [r * a.w + c];
			if (v < 0) continue;
			for (int yy = 0; yy < 8 * z; yy ++)
				for (int xx = 0; xx < 8 * z; xx ++) rooms.tile_px (152 + (v & 15), xx / z, yy / z, ArtPiece::attr_of (v), &px [((size_t) yy * 8 * z + xx) * 3]);
			fl_draw_image (px.data (), X + c * 8 * z, Y + r * 8 * z, 8 * z, 8 * z, 3);
		}
}

void RoomEditor::draw_piece (int X, int Y, int z, int cols, int rows) const {
	if (tool >= 5) return;
	std::vector<unsigned char> px ((size_t) 8 * z * 8 * z * 3);
	for (int r = 0; r < rows; r ++)
		for (int c = 0; c < cols; c ++) {
			int t = tile;
			if (tool == 3 && tile != 255) t = tile + (r % std::max (1, ph)) * pw + c % std::max (1, pw);
			else if (tool == 4) t = tile + ((c + r) & 1);
			int cx = X + c * 8 * z, cy = Y + r * 8 * z;
			if (t == 255 && tool != 4) {    /* an invisible wall */
				fl_color (fl_rgb_color (40, 40, 40)); fl_rectf (cx, cy, 8 * z, 8 * z);
				fl_color (fl_rgb_color (200, 60, 60)); fl_line (cx, cy, cx + 8 * z - 1, cy + 8 * z - 1);
				continue;
			}
			for (int yy = 0; yy < 8 * z; yy ++)
				for (int xx = 0; xx < 8 * z; xx ++) rooms.tile_px (t & 255, xx / z, yy / z, attr, &px [((size_t) yy * 8 * z + xx) * 3]);
			fl_draw_image (px.data (), cx, cy, 8 * z, 8 * z, 3);
		}
}

void RoomEditor::panel_redraw () {
	picker->redraw ();
	preview->redraw ();
}

/* ====================================================================== */
/* The room                                                                */
/* ====================================================================== */

class RoomCanvas : public Fl_Widget {
	RoomEditor *ed;
	std::vector<unsigned char> rgb, big, attrs;
	int z = 3, ox = 0, oy = 0;
	/* dragging */
	enum { NONE, NEW, MOVE, SIZE, PAINT, BMOVE, BHANDLE, START, BPAINT } drag = NONE;
	int ax = 0, ay = 0, bx = 0, by = 0, handle_n = 0, gx0 = 0, gy0 = 0;
	RoomObj orig;
	Baddie borig;
	bool snapped = false;
	int hx = -1, hy = -1;                   // the cell under the mouse (-1: none)
	int hqx = 0, hqy = 0;                   // and the quarter (blocks)
public:
	RoomCanvas (int x, int y, int w, int h, RoomEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void layout () {
		z = std::max (1, std::min (w () / 256, h () / 176));
		ox = x () + (w () - 256 * z) / 2;
		oy = y () + (h () - 176 * z) / 2;
	}
	void resize (int X, int Y, int W, int H) override { Fl_Widget::resize (X, Y, W, H); layout (); }
	int cell_x (int X) const { return (X - ox) / z / 8; }
	int cell_y (int Y) const { return (Y - oy) / z / 8; }
	int pix_x (int X) const { return (X - ox) / z; }
	int pix_y (int Y) const { return (Y - oy) / z; }

	/* the handles of a baddie, as the shape of its behaviour says: pixel
	   positions; 0 is its body (where it starts) */
	void handles (const Baddie &b, std::vector<std::pair<int, int>> &hs, std::string &shape) const {
		const Behaviour *bh = ed->behaviour (b.beh);
		shape = bh ? bh->shape : "path";
		hs.clear ();
		const int *v = b.v;
		if (shape == "cells") { hs.push_back ({ v [0] * 8, v [1] * 8 }); hs.push_back ({ v [2] * 8 + 7, v [3] * 8 + 7 }); return; }
		hs.push_back ({ v [0], v [1] });
		if (shape == "path") hs.push_back ({ v [2], v [3] });
		else if (shape == "span") hs.push_back ({ v [2], v [1] });
		else if (shape == "box") hs.push_back ({ v [2], v [3] });
		else if (shape == "fall") hs.push_back ({ v [0], v [3] });
	}

	void draw_sprite (int frame, int px, int py, int ink, bool ghost) {
		unsigned char r, g, b;
		if (ed->sprites.cpc) {                  /* the CPC: its own colours */
			unsigned char c [3];
			for (int y = 0; y < 16; y ++)
				for (int x = 0; x < 16; x ++)
					if (ed->sprites.cpc_px (frame, x, y, c)) {
						if (ghost && ((x + y) & 1)) continue;
						fl_color (fl_rgb_color (c [0], c [1], c [2]));
						fl_rectf (ox + (px + x) * z, oy + (py + y) * z, z, z);
					}
			return;
		}
		zx_colour ((ink & 7) | ((ink & 64) ? 8 : 0), r, g, b);
		if ((ink & 7) == 0) r = g = b = 40;
		if (!ghost && attrs.size () == 22 * 32) {   /* the paper: the mask clears it to the cell's paper */
			for (int y = 0; y < 16; y ++)
				for (int x = 0; x < 16; x ++) {
					if (!ed->sprites.paper (frame, x, y)) continue;
					int cx = (px + x) / 8, cy = (py + y) / 8;
					if (cx < 0 || cx > 31 || cy < 0 || cy > 21) continue;
					int a = attrs [cy * 32 + cx];
					unsigned char pr, pg, pb;
					zx_colour (((a >> 3) & 7) | ((a & 64) ? 8 : 0), pr, pg, pb);
					fl_color (fl_rgb_color (pr, pg, pb));
					fl_rectf (ox + (px + x) * z, oy + (py + y) * z, z, z);
				}
		}
		fl_color (fl_rgb_color (r, g, b));
		for (int y = 0; y < 16; y ++)
			for (int x = 0; x < 16; x ++)
				if (ed->sprites.pixel (frame, x, y)) {
					if (ghost && ((x + y) & 1)) continue;
					fl_rectf (ox + (px + x) * z, oy + (py + y) * z, z, z);
				}
	}

	void draw () override {
		layout ();
		const Theme &T = theme ();
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		rgb.resize (256 * 176 * 3);
		attrs.resize (22 * 32);
		ed->rooms.render (ed->di, rgb.data (), attrs.data ());
		big.resize (256 * z * 176 * z * 3);
		for (int yy = 0; yy < 176 * z; yy ++) {
			const unsigned char *s = &rgb [(yy / z) * 256 * 3];
			unsigned char *o = &big [yy * 256 * z * 3];
			for (int xx = 0; xx < 256 * z; xx ++) { const unsigned char *p = s + (xx / z) * 3; *o ++ = p [0]; *o ++ = p [1]; *o ++ = p [2]; }
		}
		fl_draw_image (big.data (), ox, oy, 256 * z, 176 * z, 3);
		fl_push_clip (ox, oy, 256 * z, 176 * z);
		if (ed->grid) {
			fl_color (fl_rgb_color (90, 90, 90));
			fl_line_style (FL_DOT, 1);
			for (int c = 1; c < 32; c ++) fl_yxline (ox + c * 8 * z, oy, oy + 176 * z);
			for (int r = 1; r < 22; r ++) fl_xyline (ox, oy + r * 8 * z, ox + 256 * z);
			fl_line_style (0);
		}
		if (ed->solid) {
			/* the cells as the engine will take them: last object wins */
			int a [22][32], tl [22][32];
			for (auto &r : a) for (int &c : r) c = 0;
			for (auto &r : tl) for (int &c : r) c = 0;
			TileProps tp;
			tp.load (join (join (ed->dir, "gfx"), "tiles.txt"));
			int b = ed->rooms.rooms [ed->di].bg ? ed->rooms.backdrop_index (ed->rooms.rooms [ed->di].bg) : -1;
			std::vector<RoomObj> all;
			if (b >= 0) { auto bo = ed->rooms.rooms [b].objects (); all.insert (all.end (), bo.begin (), bo.end ()); }
			all.insert (all.end (), ed->objs.begin (), ed->objs.end ());
			for (auto &o : all) {
				if (o.kind.empty ()) continue;
				if (o.kind == "art") {
					const ArtPiece *ap = art_get (o.name);
					if (ap)
						for (int r = 0; r < ap->h && o.y + r < 22; r ++)
							for (int c = 0; c < ap->w && o.x + c < 32; c ++) {
								int v = ap->cells [r * ap->w + c];
								if (v < 0) continue;
								a [o.y + r][o.x + c] = (ArtPiece::attr_of (v) >> 6) & 3;
								tl [o.y + r][o.x + c] = 152 + (v & 15);
							}
					continue;
				}
				for (int r = o.y; r <= (o.kind == "char" ? o.y : o.y2) && r < 22; r ++)
					for (int c = o.x; c <= (o.kind == "char" ? o.x : o.x2) && c < 32; c ++) {
						a [r][c] = (o.attr >> 6) & 3;
						int t = o.code;
						if (o.kind == "zigzag") t = o.code + ((c - o.x + r - o.y) & 1);
						else if (o.kind == "pattern" && t != 255) t = o.code + ((r - o.y) % std::max (1, o.h)) * o.w + (c - o.x) % std::max (1, o.w);
						tl [r][c] = t & 255;
					}
			}
			/* what the tiles do (gfx/tiles.txt): arrows on conveyors, dots on
			   floors that crumble */
			for (int r = 0; r < 22; r ++)
				for (int c = 0; c < 32; c ++) {
					int k = tp.kind [tl [r][c]];
					int X = ox + c * 8 * z, Y = oy + r * 8 * z, m = 8 * z;
					int pp = tp.push_part (tl [r][c]);
					if (pp >= 0) {                  /* a push block: its corner marks */
						fl_color (fl_rgb_color (255, 90, 90));
						int cx = X + ((pp & 1) ? m - 4 : 1), cy = Y + ((pp & 2) ? m - 4 : 1);
						fl_rectf (cx, cy, 3, 3);
						continue;
					}
					if (!k || k == TileProps::PUSH) continue;
					if (k == TileProps::CRUMBLE) {
						fl_color (fl_rgb_color (255, 200, 0));
						for (int i = 1; i < 4; i ++) fl_rectf (X + i * m / 4 - 1, Y + m / 2 - 1, 3, 3);
					} else {
						fl_color (fl_rgb_color (0, 230, 255));
						int d = k == TileProps::CONV_LEFT ? -1 : 1, cx = X + m / 2, cy = Y + m / 2;
						fl_polygon (cx + d * m / 3, cy, cx - d * m / 4, cy - m / 4, cx - d * m / 4, cy + m / 4);
					}
				}
			for (int r = 0; r < 22; r ++)
				for (int c = 0; c < 32; c ++) {
					if (!a [r][c]) continue;
					fl_color (a [r][c] == 1 ? fl_rgb_color (255, 255, 255) : a [r][c] == 2 ? fl_rgb_color (255, 40, 40) : fl_rgb_color (60, 200, 255));
					int X = ox + c * 8 * z, Y = oy + r * 8 * z;
					fl_line (X, Y, X + 8 * z - 1, Y + 8 * z - 1);
					if (a [r][c] != 3) fl_line (X + 8 * z - 1, Y, X, Y + 8 * z - 1);
				}
		}
		/* the selected object */
		if (ed->layer == 0 && ed->sel >= 0 && ed->sel < (int) ed->objs.size () && !ed->objs [ed->sel].kind.empty ()) {
			const RoomObj &o = ed->objs [ed->sel];
			int x2 = o.kind == "char" ? o.x : o.x2, y2 = o.kind == "char" ? o.y : o.y2;
			fl_color (T.sel);
			fl_line_style (FL_SOLID, 2);
			fl_rect (ox + o.x * 8 * z, oy + o.y * 8 * z, (x2 - o.x + 1) * 8 * z, (y2 - o.y + 1) * 8 * z);
			fl_line_style (0);
			if (o.sized ()) fl_rectf (ox + (x2 + 1) * 8 * z - 6, oy + (y2 + 1) * 8 * z - 6, 6, 6);
		}
		/* the piece under the mouse: what a click puts there */
		if (drag == NONE && hx >= 0 && ed->layer == 0 && ed->tool == 6) {
			const ArtPiece *a = art_get (ed->piece);
			if (a) {
				ed->draw_art (*a, ox + hx * 8 * z, oy + hy * 8 * z, z);
				fl_color (T.sel);
				fl_line_style (FL_DOT, 1);
				fl_rect (ox + hx * 8 * z, oy + hy * 8 * z, a->w * 8 * z, a->h * 8 * z);
				fl_line_style (0);
			}
		}
		if (hx >= 0 && ed->layer == 0 && ed->tool == 5) {      /* the quarter under the mouse */
			fl_color (T.sel);
			fl_rect (ox + hqx * 4 * z, oy + hqy * 4 * z, 4 * z, 4 * z);
		}
		if (drag == NONE && hx >= 0 && ed->layer == 0 && ed->tool > 0 && ed->tool < 5) {
			int cols = ed->tool == 3 ? ed->pw : ed->tool == 4 ? 2 : 1, rows = ed->tool == 3 ? ed->ph : ed->tool == 4 ? 2 : 1;
			ed->draw_piece (ox + hx * 8 * z, oy + hy * 8 * z, z, cols, rows);
			fl_color (T.sel);
			fl_line_style (FL_DOT, 1);
			fl_rect (ox + hx * 8 * z, oy + hy * 8 * z, cols * 8 * z, rows * 8 * z);
			fl_line_style (0);
		}
		/* a rectangle being made */
		if (drag == NEW) {
			int x0 = std::min (ax, bx), y0 = std::min (ay, by), x1 = std::max (ax, bx), y1 = std::max (ay, by);
			fl_color (T.sel);
			fl_line_style (FL_DASH, 2);
			fl_rect (ox + x0 * 8 * z, oy + y0 * 8 * z, (x1 - x0 + 1) * 8 * z, (y1 - y0 + 1) * 8 * z);
			fl_line_style (0);
		}
		/* the baddies */
		bool bl = ed->layer == 1;
		for (int i = 0; i < (int) ed->bads.size (); i ++) {
			const Baddie &b = ed->bads [i];
			if (b.is_raw) continue;
			const Behaviour *bh = ed->behaviour (b.beh);
			std::vector<std::pair<int, int>> hs;
			std::string shape;
			handles (b, hs, shape);
			bool s = bl && i == ed->bsel;
			Fl_Color c = s ? T.sel : fl_rgb_color (255, 220, 0);
			if (!bl) c = fl_rgb_color (160, 160, 160);
			fl_color (c);
			fl_line_style (FL_DASH, s ? 2 : 1);
			if (bh && bh->tiles) {
				int x0 = std::min (hs [0].first, hs [1].first), x1 = std::max (hs [0].first, hs [1].first);
				int y0 = std::min (hs [0].second, hs [1].second), y1 = std::max (hs [0].second, hs [1].second);
				fl_rect (ox + x0 * z, oy + y0 * z, (x1 - x0 + 1) * z, (y1 - y0 + 1) * z);
			} else {
				int f = ed->figure (b.fig);
				int fr = f >= 0 ? ed->figs [f].first : -1;
				if (shape == "path" && hs.size () > 1) {
					fl_line (ox + (hs [0].first + 8) * z, oy + (hs [0].second + 8) * z, ox + (hs [1].first + 8) * z, oy + (hs [1].second + 8) * z);
					draw_sprite (fr, hs [1].first, hs [1].second, b.ink, true);
				} else if (shape == "span") {
					int x0 = std::min (b.v [0], b.v [2]), x1 = std::max (b.v [0], b.v [2]);   /* (drawn left: flip) */
					fl_line (ox + x0 * z, oy + (b.v [1] + 16) * z + 2, ox + (x1 + 16) * z, oy + (b.v [1] + 16) * z + 2);
				} else if (shape == "box") {
					int x0 = std::min (b.v [0], b.v [2]), x1 = std::max (b.v [0], b.v [2]);   /* (drawn up or left: flip) */
					int y0 = std::min (b.v [1], b.v [3]), y1 = std::max (b.v [1], b.v [3]);
					fl_rect (ox + x0 * z, oy + y0 * z, (x1 - x0 + 16) * z, (y1 - y0 + 16) * z);
				} else if (shape == "fall") {
					fl_line (ox + (b.v [0] + 8) * z, oy + (b.v [1] + 16) * z, ox + (b.v [0] + 8) * z, oy + (b.v [3] + 16) * z);
				}
				fl_line_style (0);
				draw_sprite (fr, hs [0].first, hs [0].second, b.ink, false);
				fl_color (c);
				fl_rect (ox + hs [0].first * z, oy + hs [0].second * z, 16 * z, 16 * z);
			}
			fl_line_style (0);
			if (bl) for (size_t k = 1; k < hs.size (); k ++) {
				int X = ox + hs [k].first * z, Y = oy + hs [k].second * z;
				if (!(bh && bh->tiles) && shape != "span") { X += 8 * z; Y += 8 * z; }
				if (shape == "span") { X += (k == 1 ? 16 : 0) * z; Y += 16 * z; }
				fl_color (c);
				fl_rectf (X - 5, Y - 5, 10, 10);
			}
		}
		/* the player's start */
		if (ed->is_start ()) {
			draw_sprite (0, ed->map.start_x, ed->map.start_y, 7, false);
			fl_color (fl_rgb_color (40, 200, 60));
			fl_rect (ox + ed->map.start_x * z, oy + ed->map.start_y * z, 16 * z, 16 * z);
		}
		fl_pop_clip ();
		/* the play area's frame */
		fl_color (fl_rgb_color (240, 140, 40));
		fl_rect (ox - 1, oy - 1, 256 * z + 2, 176 * z + 2);
	}

	int object_at (int cx, int cy) const {
		for (int i = (int) ed->objs.size () - 1; i >= 0; i --) if (ed->objs [i].covers (cx, cy)) return i;
		return -1;
	}

	/* the baddie (and its handle) at pixel (px, py): -1 none */
	int baddie_at (int px, int py, int &hn) const {
		for (int i = (int) ed->bads.size () - 1; i >= 0; i --) {
			const Baddie &b = ed->bads [i];
			if (b.is_raw) continue;
			std::vector<std::pair<int, int>> hs;
			std::string shape;
			handles (b, hs, shape);
			const Behaviour *bh = ed->behaviour (b.beh);
			int tol = std::max (2, 6 / z);
			for (size_t k = 1; k < hs.size (); k ++) {
				int X = hs [k].first, Y = hs [k].second;
				if (!(bh && bh->tiles) && shape != "span") { X += 8; Y += 8; }
				if (shape == "span") { X += k == 1 ? 16 : 0; Y += 16; }
				if (abs (px - X) <= tol && abs (py - Y) <= tol) { hn = (int) k; return i; }
			}
			if (bh && bh->tiles) {
				if (px >= hs [0].first && px <= hs [1].first && py >= hs [0].second && py <= hs [1].second) { hn = 0; return i; }
			} else if (px >= hs [0].first && px < hs [0].first + 16 && py >= hs [0].second && py < hs [0].second + 16) { hn = 0; return i; }
		}
		return -1;
	}

	int handle (int e) override {
		int X = Fl::event_x (), Y = Fl::event_y ();
		int cx = std::clamp (cell_x (X), 0, 31), cy = std::clamp (cell_y (Y), 0, 21);
		int px = std::clamp (pix_x (X), 0, 255), py = std::clamp (pix_y (Y), 0, 175);
		bool inside = X >= ox && Y >= oy && X < ox + 256 * z && Y < oy + 176 * z;
		switch (e) {
		case FL_ENTER: return 1;
		case FL_LEAVE: if (hx >= 0) { hx = -1; redraw (); } return 1;
		case FL_MOVE: {
			if (!inside) { if (hx >= 0) { hx = -1; redraw (); } return 1; }
			if (ed->layer == 0 && ed->tool == 5 && (px / 4 != hqx || py / 4 != hqy)) { hqx = px / 4; hqy = py / 4; hx = cx; hy = cy; redraw (); }
			if (ed->layer == 0 && ed->tool > 0 && (cx != hx || cy != hy)) { hx = cx; hy = cy; redraw (); }
			char b [200];
			int o = object_at (cx, cy);
			snprintf (b, sizeof b, "%s %d, %d   %s %d, %d   %s", tr ("room.cell"), cx, cy, tr ("room.pixel"), px, py,
			          o >= 0 ? ed->objs [o].line ().c_str () : "");
			ed->status_text (b);
			return 1;
		}
		case FL_PUSH: {
			take_focus ();
			if (!inside) return 1;
			snapped = false;
			if (ed->layer == 0 && ed->tool == 5) {
				int bt = Fl::event_button () == FL_RIGHT_MOUSE ? 3 : 1;
				if (bt == 1) { ed->snapshot (); snapped = true; drag = BPAINT; }
				ed->paint_block (px / 4, py / 4, bt, Fl::event_state (FL_SHIFT), Fl::event_state (FL_CTRL | FL_COMMAND));
				return 1;
			}
			if (Fl::event_button () == FL_RIGHT_MOUSE) { if (ed->layer == 0) ed->pick (cx, cy); return 1; }
			if (ed->layer == 1) {
				if (ed->is_start () && px >= ed->map.start_x && px < ed->map.start_x + 16 && py >= ed->map.start_y && py < ed->map.start_y + 16) {
					drag = START; ax = px - ed->map.start_x; ay = py - ed->map.start_y; return 1;
				}
				int hn = 0, i = baddie_at (px, py, hn);
				ed->bselect (i);
				if (i >= 0) { drag = hn ? BHANDLE : BMOVE; handle_n = hn; ax = px; ay = py; borig = ed->bads [i]; }
				return 1;
			}
			if (ed->tool == 0) {
				/* select: the corner of the selection sizes it */
				if (ed->sel >= 0 && ed->objs [ed->sel].sized ()) {
					const RoomObj &o = ed->objs [ed->sel];
					int hx = ox + (o.x2 + 1) * 8 * z, hy = oy + (o.y2 + 1) * 8 * z;
					if (abs (X - hx) < 8 && abs (Y - hy) < 8) { drag = SIZE; orig = o; return 1; }
				}
				int i = object_at (cx, cy);
				ed->select (i);
				if (i >= 0) { drag = MOVE; ax = cx; ay = cy; orig = ed->objs [i]; }
				return 1;
			}
			if (ed->tool == 1) { ed->snapshot (); snapped = true; ed->paint_char (cx, cy); drag = PAINT; return 1; }
			if (ed->tool == 6) { ed->put_piece (cx, cy); return 1; }
			drag = NEW; ax = bx = cx; ay = by = cy;
			redraw ();
			return 1;
		}
		case FL_DRAG: {
			if (drag == PAINT) { if (inside) ed->paint_char (cx, cy); return 1; }
			if (drag == BPAINT) {
				if (inside) {
					hqx = px / 4; hqy = py / 4; hx = cx; hy = cy;
					ed->paint_block (px / 4, py / 4, 1, Fl::event_state (FL_SHIFT), Fl::event_state (FL_CTRL | FL_COMMAND));
				}
				return 1;
			}
			if (drag == NEW) { bx = cx; by = cy; redraw (); return 1; }
			if (drag == MOVE && ed->sel >= 0) {
				RoomObj &o = ed->objs [ed->sel];
				int dx = cx - ax, dy = cy - ay;
				int w = orig.x2 - orig.x, h = orig.y2 - orig.y;
				int nx = std::clamp (orig.x + dx, 0, 31 - (o.kind == "char" ? 0 : w)), ny = std::clamp (orig.y + dy, 0, 21 - (o.kind == "char" ? 0 : h));
				if (nx != o.x || ny != o.y) {
					if (!snapped) { RoomObj now = o; o = orig; ed->snapshot (); o = now; snapped = true; }
					o.x = nx; o.y = ny; o.x2 = nx + w; o.y2 = ny + h;
					if (o.kind == "char") { o.x2 = nx; o.y2 = ny; }
					ed->apply_objects ();
				}
				return 1;
			}
			if (drag == SIZE && ed->sel >= 0) {
				RoomObj &o = ed->objs [ed->sel];
				int nx2 = std::max (o.x, cx), ny2 = std::max (o.y, cy);
				if (nx2 != o.x2 || ny2 != o.y2) {
					if (!snapped) { ed->snapshot (); snapped = true; }
					o.x2 = nx2; o.y2 = ny2;
					ed->apply_objects ();
				}
				return 1;
			}
			if ((drag == BMOVE || drag == BHANDLE) && ed->bsel >= 0) {
				Baddie &b = ed->bads [ed->bsel];
				const Behaviour *bh = ed->behaviour (b.beh);
				bool cells = bh && bh->tiles;
				int dx = px - ax, dy = py - ay;
				if (cells) { dx = (int) lround (dx / 8.0); dy = (int) lround (dy / 8.0); }
				else if (!(Fl::event_state () & FL_SHIFT)) { dx = (int) lround (dx / 2.0) * 2; dy = (int) lround (dy / 2.0) * 2; }
				Baddie nb = borig;
				std::string shape = bh ? bh->shape : "path";
				if (drag == BMOVE) {
					nb.v [0] += dx; nb.v [1] += dy;
					if (shape == "path" || shape == "box" || cells || shape == "span") nb.v [2] += dx;
					if (shape == "path" || shape == "box" || cells || shape == "fall") nb.v [3] += dy;
				} else {
					if (shape == "fall") nb.v [3] += dy;
					else if (shape == "span") nb.v [2] += dx;
					else { nb.v [2] += dx; nb.v [3] += dy; }
				}
				int mx = cells ? 31 : 240, my = cells ? 21 : 160;
				for (int k = 0; k < 4; k ++) nb.v [k] = std::clamp (nb.v [k], 0, (k & 1) ? my : mx);
				if (memcmp (nb.v, b.v, sizeof nb.v)) {
					if (!snapped) { ed->snapshot (); snapped = true; }
					b = nb;
					ed->apply_baddies ();
					ed->show_baddie ();
				}
				return 1;
			}
			if (drag == START) {
				int nx = std::clamp (px - ax, 0, 240), ny = std::clamp (py - ay, 0, 160);
				if (!(Fl::event_state () & FL_SHIFT)) { nx &= ~7; ny &= ~7; }
				if (nx != ed->map.start_x || ny != ed->map.start_y) {
					if (!snapped) { ed->snapshot (); snapped = true; }
					ed->map.start_x = nx; ed->map.start_y = ny;
					ed->touch ();
				}
				return 1;
			}
			return 1;
		}
		case FL_RELEASE:
			if (drag == NEW) {
				RoomObj o;
				static const char *K [] = { "", "char", "rect", "pattern", "zigzag" };
				o.kind = K [ed->tool];
				o.x = std::min (ax, bx); o.y = std::min (ay, by); o.x2 = std::max (ax, bx); o.y2 = std::max (ay, by);
				o.code = ed->tile; o.attr = ed->attr;
				if (ed->tool == 3) { o.w = ed->pw; o.h = ed->ph; }
				ed->add_object (o);
			}
			drag = NONE;
			redraw ();
			return 1;
		case FL_KEYBOARD: return ed->handle (e);
		case FL_FOCUS: case FL_UNFOCUS: return 1;   /* take_focus () on a click: keys come here */
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

RoomEditor::RoomEditor (int x, int y, int w, int h, const std::string &d, const std::string &room)
	: Editor (x, y, w, h), dir (d), room_name (room) {
	map_path = join (dir, "gfx/map.txt");
	rooms_path = join (dir, "gfx/rooms.txt");
	canvas = new RoomCanvas (x, y, w - PANEL_W, h - 24, this);
	status = new Fl_Box (x, y + h - 24, w - PANEL_W, 24);
	status->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
	status->labelsize (12);
	status->labelfont (FL_COURIER);
	build_panel (x + w - PANEL_W, y, PANEL_W, h);
	resizable (canvas);
	end ();
	reload ();
	relabel ();
}

static Fl_Choice *colour_choice (int x, int y, int w, const char *l) {
	Fl_Choice *c = new Fl_Choice (x, y, w, 24, l);
	c->align (FL_ALIGN_TOP_LEFT);
	return c;
}

void RoomEditor::build_panel (int X, int Y, int W, int H) {
	panel = new Fl_Group (X, Y, W, H);
	panel->box (FL_FLAT_BOX);
	int y = Y + 4;
	l_tiles = new Fl_Button (X + 4, y, W / 2 - 6, 26);
	l_bad = new Fl_Button (X + W / 2 + 2, y, W / 2 - 6, 26);
	l_tiles->type (FL_RADIO_BUTTON); l_bad->type (FL_RADIO_BUTTON);
	l_tiles->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->set_layer (0); }, this);
	l_bad->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->set_layer (1); }, this);
	y += 32;
	int top = y;
	/* --------------------------------------------------------- tiles */
	p_tiles = new Fl_Group (X, top, W, H - (top - Y));
	{
		int bw = (W - 8) / 5;
		for (int i = 0; i < 5; i ++) {
			t_btn [i] = new Fl_Button (X + 4 + i * bw, y, bw - 2, 24);
			t_btn [i]->type (FL_RADIO_BUTTON);
			t_btn [i]->labelsize (12);
		}
		y += 28;
		/* block art: paint, put a piece; the pieces; save as a piece */
		t_btn [5] = new Fl_Button (X + 4, y, 70, 24);
		t_btn [6] = new Fl_Button (X + 76, y, 60, 24);
		c_piece = new Fl_Choice (X + 138, y, 104, 24);
		b_mkpiece = new Fl_Button (X + 244, y, W - 248, 24);
		for (int i = 0; i < 7; i ++) {
			if (i >= 5) { t_btn [i]->type (FL_RADIO_BUTTON); t_btn [i]->labelsize (12); }
			t_btn [i]->callback ([] (Fl_Widget *w, void *d) {
				RoomEditor *e = (RoomEditor *) d;
				for (int k = 0; k < 7; k ++) if (e->t_btn [k] == w) e->set_tool (k);
			}, this);
		}
		c_piece->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			const Fl_Menu_Item *m = e->c_piece->mvalue ();
			if (m && m->label ()) { e->piece = m->label (); e->set_tool (6); }
		}, this);
		b_mkpiece->labelsize (12);
		b_mkpiece->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->save_piece (); }, this);
		y += 30;
		picker = new TilePicker (X + (W - 273) / 2, y, this);
		y += 278;
		s_w = new Fl_Spinner (X + 30, y, 50, 24, "W");
		s_h = new Fl_Spinner (X + 110, y, 50, 24, "H");
		for (Fl_Spinner *s : { s_w, s_h }) {
			s->range (1, 8); s->value (1);
			s->callback ([] (Fl_Widget *, void *d) {
				RoomEditor *e = (RoomEditor *) d;
				e->pw = (int) e->s_w->value (); e->ph = (int) e->s_h->value ();
				if (e->tool == 0 && e->sel >= 0) e->from_controls ();
				e->panel_redraw ();
			}, this);
		}
		preview = new PiecePreview (X + 170, y - 4, W - 176, 58, this);
		y += 70;
		c_ink = colour_choice (X + 6, y, 92, 0);
		c_paper = colour_choice (X + 104, y, 92, 0);
		k_bright = new Fl_Check_Button (X + 202, y - 12, 124, 20);
		k_flash = new Fl_Check_Button (X + 202, y + 8, 124, 20);
		auto cc = [] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			e->attr = (e->c_ink->value () & 7) | ((e->c_paper->value () & 7) << 3) | (e->k_bright->value () ? 64 : 0) | (e->k_flash->value () ? 128 : 0);
			if (e->tool == 0 && e->sel >= 0) e->from_controls ();
			e->panel_redraw ();
		};
		for (Fl_Widget *w : { (Fl_Widget *) c_ink, (Fl_Widget *) c_paper, (Fl_Widget *) k_bright, (Fl_Widget *) k_flash }) w->callback (cc, this);
		y += 30;
		note = new Fl_Box (X + 6, y, W - 12, 18);
		note->labelsize (11);
		note->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
		y += 38;
		c_bg = new Fl_Choice (X + 6, y, 170, 24);
		c_bg->align (FL_ALIGN_TOP_LEFT);
		c_bg->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			e->snapshot ();
			e->rooms.rooms [e->di].bg = e->c_bg->value ();
			e->apply_objects ();
		}, this);
		s_hdr1 = new Fl_Spinner (X + 186, y, 70, 24, "HDR1");
		s_hdr1->align (FL_ALIGN_TOP_LEFT);
		s_hdr1->range (0, 255);
		s_hdr1->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			e->snapshot ();
			e->rooms.rooms [e->di].hdr1 = (int) e->s_hdr1->value ();
			e->apply_objects ();
		}, this);
		y += 32;
		int lh = std::max (60, Y + H - y - 34);
		list = new Fl_Hold_Browser (X + 4, y, W - 8, lh);
		list->textfont (FL_COURIER);
		list->textsize (11);
		list->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			e->set_tool (0);
			e->select (e->list->value () - 1);
			if (Fl::event_clicks () && Fl::event () == FL_RELEASE) {   /* double click: type it */
				Fl::event_clicks (0);
				e->edit_line (e->list->value () - 1);
			}
		}, this);
		y += lh + 4;
		int b4 = (W - 8) / 5;
		b_up = new Fl_Button (X + 4, y, b4 - 2, 24);
		b_down = new Fl_Button (X + 4 + b4, y, b4 - 2, 24);
		b_del = new Fl_Button (X + 4 + 2 * b4, y, b4 - 2, 24);
		b_apply = new Fl_Button (X + 4 + 3 * b4, y, b4 - 2, 24);
		b_opt = new Fl_Button (X + 4 + 4 * b4, y, W - 8 - 4 * b4 - 2, 24);
		b_up->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			if (e->sel > 0) { e->snapshot (); std::swap (e->objs [e->sel], e->objs [e->sel - 1]); e->sel --; e->apply_objects (); }
		}, this);
		b_down->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			if (e->sel >= 0 && e->sel + 1 < (int) e->objs.size ()) { e->snapshot (); std::swap (e->objs [e->sel], e->objs [e->sel + 1]); e->sel ++; e->apply_objects (); }
		}, this);
		b_del->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->delete_selected (); }, this);
		b_apply->callback ([] (Fl_Widget *, void *d) { RoomEditor *e = (RoomEditor *) d; if (e->sel >= 0) e->from_controls (); }, this);
		b_opt->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->optimise (); }, this);
		for (Fl_Button *b : { b_up, b_down, b_del, b_apply, b_opt }) b->labelsize (12);
		p_tiles->resizable (list);
	}
	p_tiles->end ();
	/* ------------------------------------------------------- baddies */
	y = top;
	p_bad = new Fl_Group (X, top, W, H - (top - Y));
	{
		blist = new Fl_Hold_Browser (X + 4, y, W - 8, 130);
		blist->textfont (FL_COURIER);
		blist->textsize (11);
		blist->callback ([] (Fl_Widget *, void *d) { RoomEditor *e = (RoomEditor *) d; e->bselect (e->blist->value () - 1); }, this);
		y += 136;
		c_beh = new Fl_Choice (X + 6, y, 140, 24);
		b_badd = new Fl_Button (X + 152, y, 70, 24);
		b_bdel = new Fl_Button (X + 226, y, 70, 24);
		b_badd->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->add_baddie (); }, this);
		b_bdel->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->delete_baddie (); }, this);
		c_beh->callback ([] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			if (e->bsel < 0 || e->c_beh->value () < 0) return;
			e->snapshot ();
			e->bads [e->bsel].beh = e->behs [e->c_beh->value ()].name;
			e->apply_baddies ();
			e->show_baddie ();
		}, this);
		y += 30;
		bnote = new Fl_Box (X + 6, y, W - 12, 18);
		bnote->labelsize (11);
		bnote->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
		y += 22;
		for (int k = 0; k < 5; k ++) {
			l_v [k] = new Fl_Box (X + 6, y, 150, 24);
			l_v [k]->align (FL_ALIGN_RIGHT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
			l_v [k]->labelsize (12);
			s_v [k] = new Fl_Spinner (X + 162, y, 80, 24);
			s_v [k]->range (0, 255);
			s_v [k]->callback ([] (Fl_Widget *w, void *d) {
				RoomEditor *e = (RoomEditor *) d;
				if (e->bsel < 0) return;
				e->snapshot ();
				for (int j = 0; j < 5; j ++) e->bads [e->bsel].v [j] = (int) e->s_v [j]->value ();
				e->apply_baddies ();
			}, this);
			y += 28;
		}
		y += 16;
		c_fig = new Fl_Choice (X + 6, y, 140, 24);
		c_fig->align (FL_ALIGN_TOP_LEFT);
		s_tile = new Fl_Spinner (X + 6, y, 70, 24);
		s_tile->align (FL_ALIGN_TOP_LEFT);
		s_tile->range (0, 255);
		c_bink = new Fl_Choice (X + 152, y, 90, 24);
		c_bink->align (FL_ALIGN_TOP_LEFT);
		k_bbright = new Fl_Check_Button (X + 246, y, 50, 24);
		s_battr = new Fl_Spinner (X + 152, y, 80, 24);
		s_battr->align (FL_ALIGN_TOP_LEFT);
		s_battr->range (0, 255);
		auto fc = [] (Fl_Widget *, void *d) {
			RoomEditor *e = (RoomEditor *) d;
			if (e->bsel < 0) return;
			e->snapshot ();
			Baddie &b = e->bads [e->bsel];
			const Behaviour *bh = e->behaviour (b.beh);
			if (bh && bh->tiles) { b.tile = (int) e->s_tile->value (); b.ink = (int) e->s_battr->value (); }
			else {
				if (e->c_fig->value () >= 0 && e->c_fig->value () < (int) e->figs.size ()) b.fig = e->figs [e->c_fig->value ()].name;
				b.ink = (e->c_bink->value () & 7) | (e->k_bbright->value () ? 64 : 0);
			}
			e->apply_baddies ();
		};
		for (Fl_Widget *w : { (Fl_Widget *) c_fig, (Fl_Widget *) s_tile, (Fl_Widget *) c_bink, (Fl_Widget *) k_bbright, (Fl_Widget *) s_battr }) w->callback (fc, this);
		y += 40;
		b_start = new Fl_Button (X + 6, y, W - 12, 26);
		b_start->callback ([] (Fl_Widget *, void *d) { ((RoomEditor *) d)->set_start_here (); }, this);
		l_bhelp = new Fl_Box (X + 6, y + 32, W - 12, 110);
		l_bhelp->align (FL_ALIGN_LEFT | FL_ALIGN_TOP | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
		l_bhelp->labelsize (11);
		Fl_Box *rest = new Fl_Box (X, y + 146, W, 10);
		p_bad->resizable (rest);
	}
	p_bad->end ();
	p_bad->hide ();
	panel->resizable (p_tiles);
	panel->end ();
}

const Behaviour *RoomEditor::behaviour (const std::string &n) const {
	for (auto &b : behs) if (b.name == n) return &b;
	return 0;
}

int RoomEditor::figure (const std::string &n) const {
	for (size_t i = 0; i < figs.size (); i ++) if (figs [i].name == n) return (int) i;
	return -1;
}

/* list.txt (the engine's behaviours), sprites.txt (figures), MAX_ENEMIES */
void RoomEditor::load_lists () {
	behs.clear ();
	std::string lt = join (dir, "engine/behaviours/list.txt");
	if (!file_exists (lt)) lt = join (totete_dir (), "engine/behaviours/list.txt");
	for (const std::string &l : read_lines (lt)) {
		auto w = words (l);
		if (w.size () >= 3 && (w [0] == "help" || w [0] == "help_es")) {      /* help NAME "text" */
			for (auto &b : behs) if (b.name == w [1]) (w [0] == "help" ? b.help : b.help_es) = w [2];
			continue;
		}
		if (w.size () < 3) continue;
		Behaviour b;
		b.name = w [0]; b.id = atoi (w [1].c_str ()); b.tiles = w [2] == "tiles";
		b.shape = b.tiles ? "cells" : "path";
		static const char *PN [] = { "X1", "Y1", "X2", "Y2", "SPEED" };
		for (size_t j = 3; j < w.size (); j ++) {
			if (w [j] == "shape" && j + 1 < w.size ()) b.shape = w [++ j];
			else if (w [j] == "help" && j + 1 < w.size ()) b.help = w [++ j];
			else if (w [j] == "help_es" && j + 1 < w.size ()) b.help_es = w [++ j];
			else if (w [j] == "unused") {    /* unused Y2 SPEED ...: to the end, or the next key */
				while (j + 1 < w.size ()) {
					int k = -1;
					for (int i = 0; i < 5; i ++) if (w [j + 1] == PN [i]) k = i;
					if (k < 0) break;
					b.unused [k] = true; j ++;
				}
			}
			else for (int k = 0; k < 5; k ++) {
				if (w [j] == PN [k] && j + 1 < w.size ()) { b.label [k] = w [++ j]; break; }
				if (w [j] == std::string (PN [k]) + "_es" && j + 1 < w.size ()) { b.label_es [k] = w [++ j]; break; }
			}
		}
		behs.push_back (b);
	}
	figs.clear ();
	for (const std::string &l : read_lines (join (dir, "gfx/sprites.txt"))) {
		auto w = words (l);
		if (w.size () < 2 || !isdigit ((unsigned char) w [0][0])) continue;
		figs.push_back ({ w [1], atoi (w [0].c_str ()), w.size () > 2 && w [2] == "face" });
	}
	read_max ();
	sprites.load (join (dir, "gfx/sprites.png"));
}

void RoomEditor::read_max () {
	max_enemies = 3;
	for (const std::string &l : read_lines (join (dir, "config.h"))) config_define (l, "MAX_ENEMIES", max_enemies);
}

/* config.h: its MAX_ENEMIES line to n (one added if there is none); the
   Configuration editor reloads it */
bool RoomEditor::raise_max (int n) {
	std::string path = join (dir, "config.h"), out;
	bool done = false;
	for (const std::string &l : read_lines (path)) {
		int v;
		if (!done && config_define (l, "MAX_ENEMIES", v)) {
			size_t p = l.find ("MAX_ENEMIES") + 11;
			while (p < l.size () && (l [p] == ' ' || l [p] == '\t')) p ++;
			size_t q = p;
			while (q < l.size () && isdigit ((unsigned char) l [q])) q ++;
			out += l.substr (0, p) + std::to_string (n) + l.substr (q) + "\n";
			done = true;
		} else out += l + "\n";
	}
	if (!done) out += "#define MAX_ENEMIES     " + std::to_string (n) + "\n";
	if (!write_file (path, out)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	max_enemies = n;
	if (g_file_changed) g_file_changed (path);
	return true;
}

void RoomEditor::gfx_changed () {
	load_lists ();                      /* the figures (sprites.txt) too */
	sprites.load (join (dir, "gfx/sprites.png"));
	rooms.load_tiles (join (dir, "gfx/tiles.png"));
	redraw ();
}

void RoomEditor::reload () {
	load_lists ();
	map.load (map_path);
	rooms.load (rooms_path, join (dir, "gfx/tiles.png"));
	mi = map.find (room_name);
	di = mi >= 0 ? rooms.find (map.rooms [mi].draws ()) : rooms.find (room_name);
	if (di < 0) {           /* a backdrop or a room not in the map */
		di = rooms.find (room_name);
		if (di < 0) { di = rooms.add (room_name, -1); }
	}
	{       /* the room's own block art: room_NAME */
		lay_name = "room_";
		for (char c : rooms.rooms [di].name) lay_name += isalnum ((unsigned char) c) ? c : '_';
		art_forget (lay_name);
	}
	objs = rooms.rooms [di].objects ();
	lay_load ();
	lay_touched = false;
	fill_pieces ();
	st_map = file_stamp (map_path); st_rooms = file_stamp (rooms_path);
	o_start = map.start; o_sx = map.start_x; o_sy = map.start_y;
	bads.clear ();
	if (mi >= 0)
		for (const std::string &l : map.rooms [mi].lines) {
			auto w = words (l);
			Baddie b;
			const Behaviour *bh = w.empty () ? 0 : behaviour (w [0]);
			if (!bh || w.size () < 8) { b.raw = l; b.is_raw = true; bads.push_back (b); continue; }
			b.beh = w [0];
			for (int k = 0; k < 5; k ++) b.v [k] = to_int (w [k + 1]);
			if (bh->tiles) { b.tile = to_int (w [6]); b.ink = to_int (w [7]); }
			else { b.fig = w [6]; b.ink = to_int (w [7]); }
			bads.push_back (b);
		}
	undo_s.clear (); redo_s.clear ();
	sel = bsel = -1;
	modified = false;
	/* the panel's lists */
	c_bg->clear ();
	c_bg->add (tr ("room.no_backdrop"));
	for (auto &r : rooms.rooms) if (r.is_backdrop ()) {
		std::string l;
		for (char c : r.name) { if (c == '/' || c == '&' || c == '_' || c == '\\') l += '\\'; l += c; }
		c_bg->add (l.c_str ());
	}
	c_bg->value (std::min (rooms.rooms [di].bg, c_bg->size () - 2));
	s_hdr1->value (rooms.rooms [di].hdr1);
	c_beh->clear ();
	for (auto &b : behs) c_beh->add (b.name.c_str ());
	c_beh->value (0);
	c_fig->clear ();
	for (auto &f : figs) { std::string l; for (char c : f.name) { if (c == '/' || c == '&' || c == '_' || c == '\\') l += '\\'; l += c; } c_fig->add (l.c_str ()); }
	fill_object_list ();
	fill_baddie_list ();
	show_baddie ();
	sync_controls ();
	canvas->redraw ();
	if (on_change) on_change (this);
}

void RoomEditor::relabel () {
	l_tiles->label (tr ("room.layer_tiles"));
	l_bad->label (tr ("room.layer_baddies"));
	static const char *T [] = { "room.t_select", "room.t_char", "room.t_rect", "room.t_pattern", "room.t_zigzag", "room.t_blocks", "room.t_piece" };
	static const char *TT [] = { "room.tip_select", "room.tip_char", "room.tip_rect", "room.tip_pattern", "room.tip_zigzag", "room.tip_blocks", "room.tip_piece" };
	for (int i = 0; i < 7; i ++) { t_btn [i]->label (tr (T [i])); t_btn [i]->tooltip (tr (TT [i])); }
	b_mkpiece->label (tr ("room.mkpiece"));
	b_mkpiece->tooltip (tr ("room.mkpiece_tip"));
	c_piece->tooltip (tr ("room.pieces_tip"));
	c_ink->label (tr ("room.ink"));
	c_paper->label (tr ("room.paper"));
	k_bright->label (tr ("room.bright"));
	k_flash->label (tr ("room.flash"));
	note->label (tool == 5 ? tr ("room.blocks_note") : tr ("room.colour_note"));
	c_bg->label (tr ("room.backdrop"));
	b_up->label (tr ("room.up")); b_down->label (tr ("room.down"));
	b_del->label (tr ("room.delete")); b_apply->label (tr ("room.apply"));
	b_apply->tooltip (tr ("room.apply_tip"));
	b_opt->label (tr ("room.optimise"));
	b_opt->tooltip (tr ("room.optimise_tip"));
	b_badd->label (tr ("room.add")); b_bdel->label (tr ("room.delete"));
	b_start->label (tr ("room.start_here"));
	c_fig->label (tr ("room.figure"));
	c_bink->label (tr ("room.ink"));
	k_bbright->label (tr ("room.bright_short"));
	s_tile->label (tr ("room.tile"));
	s_battr->label (tr ("room.attr"));
	for (Fl_Choice *c : { c_ink, c_paper, c_bink }) {
		int v = c->value ();
		c->clear ();
		for (int k = 0; k < 8; k ++) c->add (tr (("colour." + std::to_string (k)).c_str ()));
		c->value (v < 0 ? 0 : v);
	}
	if (c_bg->size () > 0) c_bg->replace (0, tr ("room.no_backdrop"));
	/* the CPC: tiles have their own colours, the attribute only says what a
	   cell is */
	if (rooms.cpc) {
		for (int i = 5; i < 7; i ++) t_btn [i]->deactivate ();
		c_piece->deactivate (); b_mkpiece->deactivate ();
		c_ink->hide (); c_paper->hide ();
		k_bright->label (tr ("room.cpc_solid"));
		k_flash->label (tr ("room.cpc_deadly"));
		note->label (tr ("room.cpc_note"));
	} else { c_ink->show (); c_paper->show (); }
	sync_controls ();
	show_baddie ();
	set_layer (layer);
	set_tool (tool);
	redraw ();
}

void RoomEditor::theme_changed () { redraw (); }

void RoomEditor::status_text (const std::string &s) { status->copy_label (s.c_str ()); }

bool RoomEditor::is_start () const { return mi >= 0 && map.start == map.rooms [mi].name; }

void RoomEditor::set_layer (int l) {
	layer = l;
	l_tiles->value (l == 0); l_bad->value (l == 1);
	if (l == 0) { p_tiles->show (); p_bad->hide (); panel->resizable (p_tiles); }
	else { p_tiles->hide (); p_bad->show (); panel->resizable (p_bad); }
	canvas->redraw ();
}

void RoomEditor::set_tool (int t) {
	if (t == 5 && tool != 5 && !blocks_ready ()) t = tool;
	if (t == 6 && piece.empty ()) { fill_pieces (); if (piece.empty ()) { fl_beep (); t = tool; } }
	tool = t;
	for (int i = 0; i < 7; i ++) t_btn [i]->value (i == t);
	if (!rooms.cpc) note->label (tool == 5 ? tr ("room.blocks_note") : tr ("room.colour_note"));
	if (t != 0) sel = -1, list->deselect ();
	panel_redraw ();
	canvas->redraw ();
}

void RoomEditor::snapshot () {
	undo_s.push_back ({ objs, bads, rooms.rooms [di].bg, rooms.rooms [di].hdr1, map.start_x, map.start_y, map.start, lay });
	if (undo_s.size () > 200) undo_s.erase (undo_s.begin ());
	redo_s.clear ();
}

void RoomEditor::undo () {
	if (undo_s.empty ()) { fl_beep (); return; }
	redo_s.push_back ({ objs, bads, rooms.rooms [di].bg, rooms.rooms [di].hdr1, map.start_x, map.start_y, map.start, lay });
	Snap s = undo_s.back (); undo_s.pop_back ();
	objs = s.objs; bads = s.bads; rooms.rooms [di].bg = s.bg; rooms.rooms [di].hdr1 = s.hdr1;
	map.start_x = s.sx; map.start_y = s.sy; map.start = s.start;
	lay = s.lay; lay_piece ();
	sel = std::min (sel, (int) objs.size () - 1); bsel = std::min (bsel, (int) bads.size () - 1);
	apply_objects (); apply_baddies ();
	c_bg->value (rooms.rooms [di].bg); s_hdr1->value (rooms.rooms [di].hdr1);
}

void RoomEditor::redo () {
	if (redo_s.empty ()) { fl_beep (); return; }
	undo_s.push_back ({ objs, bads, rooms.rooms [di].bg, rooms.rooms [di].hdr1, map.start_x, map.start_y, map.start, lay });
	Snap s = redo_s.back (); redo_s.pop_back ();
	objs = s.objs; bads = s.bads; rooms.rooms [di].bg = s.bg; rooms.rooms [di].hdr1 = s.hdr1;
	map.start_x = s.sx; map.start_y = s.sy; map.start = s.start;
	lay = s.lay; lay_piece ();
	apply_objects (); apply_baddies ();
}

void RoomEditor::touch () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
	canvas->redraw ();
}

void RoomEditor::apply_objects () {
	lay_sync ();
	rooms.rooms [di].set_objects (objs);
	fill_object_list ();
	touch ();
}

void RoomEditor::apply_baddies () {
	if (mi < 0) return;
	std::vector<std::string> l;
	for (auto &b : bads) { const Behaviour *bh = behaviour (b.beh); l.push_back (b.line (bh && bh->tiles)); }
	map.rooms [mi].lines = l;
	fill_baddie_list ();
	touch ();
}

/* object i as a line of rooms.txt, typed by hand: so its kind can change
   too (a rect into a pattern...); Ctrl+Z takes it back */
void RoomEditor::edit_line (int i) {
	if (i < 0 || i >= (int) objs.size ()) return;
	std::string cur = objs [i].kind.empty () ? objs [i].raw : objs [i].line ();
	for (;;) {
		const char *r = fl_input ("%s", cur.c_str (), tr ("room.edit_line"));
		if (!r) return;
		std::string t = r;
		while (!t.empty () && isspace ((unsigned char) t.back ())) t.pop_back ();
		while (!t.empty () && isspace ((unsigned char) t [0])) t.erase (0, 1);
		if (t == cur || apply_line (i, t)) return;
		fl_alert ("%s", tr ("room.bad_line"));
		cur = t;
	}
}

/* object i becomes the object of line t; false (nothing changed) if t
   isn't one */
bool RoomEditor::apply_line (int i, const std::string &t) {
	if (i < 0 || i >= (int) objs.size ()) return false;
	{
		RoomDesign tmp;
		tmp.lines.push_back (t);
		std::vector<RoomObj> v = tmp.objects ();
		RoomObj o = v.empty () ? RoomObj () : v [0];
		bool ok;
		if (o.kind.empty ()) ok = !t.empty () && t [0] == '#';        /* a comment */
		else {
			int x2 = o.kind == "char" ? o.x : o.x2, y2 = o.kind == "char" ? o.y : o.y2;
			ok = o.x >= 0 && o.y >= 0 && x2 >= o.x && y2 >= o.y && x2 < 32 && y2 < 24
			  && o.code >= 0 && o.code < 256 && o.attr >= 0 && o.attr < 256
			  && (o.kind != "pattern" || (o.w >= 1 && o.w <= 8 && o.h >= 1 && o.h <= 8));
		}
		if (!ok) return false;
		snapshot ();
		objs [i] = o;
		sel = i;
		apply_objects ();
		select (i);
		return true;
	}
}

void RoomEditor::fill_object_list () {
	list->clear ();
	for (auto &o : objs) list->add ((o.kind.empty () ? o.raw : o.line ()).c_str ());
	if (sel >= 0 && sel < list->size ()) { list->select (sel + 1); list->middleline (sel + 1); }
}

void RoomEditor::fill_baddie_list () {
	blist->clear ();
	int n = 0;
	for (auto &b : bads) {
		if (b.is_raw) { blist->add (("@." + b.raw).c_str ()); continue; }
		n ++;
		char s [200];
		snprintf (s, sizeof s, "@.%-9s %s (%d,%d)", b.beh.c_str (), b.fig.c_str (), b.v [0], b.v [1]);
		blist->add (s);
	}
	if (bsel >= 0 && bsel < blist->size ()) blist->select (bsel + 1);
	static std::string t;
	read_max ();                        /* (changed in Configuration meanwhile?) */
	t = trf ("room.baddies_count", std::to_string (n), std::to_string (max_enemies));
	if (mi < 0) t = tr ("room.not_in_map");
	bnote->copy_label (t.c_str ());
	bnote->labelcolor (n > max_enemies ? fl_rgb_color (220, 50, 50) : FL_FOREGROUND_COLOR);
}

void RoomEditor::select (int i) {
	sel = (i >= 0 && i < (int) objs.size () && !objs [i].kind.empty ()) ? i : -1;
	if (sel >= 0) { list->select (sel + 1); list->middleline (sel + 1); }
	else list->deselect ();
	sync_controls ();
	canvas->redraw ();
}

/* the selected object's tile and colour (or the current ones) in the panel */
void RoomEditor::sync_controls () {
	if (sel >= 0 && tool == 0 && objs [sel].kind != "art") {
		const RoomObj &o = objs [sel];
		tile = o.code; attr = o.attr; pw = o.w; ph = o.h;
	}
	c_ink->value (attr & 7);
	c_paper->value ((attr >> 3) & 7);
	k_bright->value ((attr & 64) != 0);
	k_flash->value ((attr & 128) != 0);
	s_w->value (pw); s_h->value (ph);
	panel_redraw ();
}

void RoomEditor::from_controls () {
	if (sel < 0 || objs [sel].kind == "art") return;
	RoomObj &o = objs [sel];
	if (o.code == tile && o.attr == attr && (o.kind != "pattern" || (o.w == pw && o.h == ph))) return;
	snapshot ();
	o.code = tile; o.attr = attr;
	if (o.kind == "pattern") { o.w = pw; o.h = ph; }
	apply_objects ();
}

void RoomEditor::pick (int cx, int cy) {
	for (int i = (int) objs.size () - 1; i >= 0; i --)
		if (objs [i].covers (cx, cy)) {
			const RoomObj &o = objs [i];
			if (o.kind == "art") {
				const ArtPiece *a = art_get (o.name);
				int v = a ? a->at (cx - o.x, cy - o.y) : -1;
				if (v < 0) continue;            /* see-through: what is under it */
				tile = 152 + (v & 15); attr = ArtPiece::attr_of (v);
				sync_controls ();
				return;
			}
			if (o.kind == "pattern") {
				tile = o.code + ((cy - o.y) % o.h) * o.w + ((cx - o.x) % o.w);
			} else if (o.kind == "zigzag") tile = o.code + ((cx - o.x + cy - o.y) & 1);
			else tile = o.code;
			attr = o.attr;
			if (tool == 0 && sel >= 0) { int s = sel; sync_controls (); sel = s; from_controls (); }
			else sync_controls ();
			return;
		}
}

void RoomEditor::add_object (const RoomObj &o) {
	if (o.kind == "zigzag" && o.code == 255) { fl_beep (); return; }
	snapshot ();
	objs.push_back (o);
	apply_objects ();
}

void RoomEditor::paint_char (int cx, int cy) {
	/* a char already there, on top: changed; else a new one */
	if (!objs.empty () && objs.back ().kind == "char" && objs.back ().x == cx && objs.back ().y == cy) {
		if (objs.back ().code == tile && objs.back ().attr == attr) return;
		objs.back ().code = tile; objs.back ().attr = attr;
	} else {
		for (int i = (int) objs.size () - 1; i >= 0; i --)
			if (objs [i].kind == "char" && objs [i].x == cx && objs [i].y == cy) {
				/* the same cell painted again: the old one goes */
				bool on_top = true;
				for (int j = i + 1; j < (int) objs.size (); j ++) if (objs [j].covers (cx, cy)) on_top = false;
				if (on_top) { objs.erase (objs.begin () + i); }
				break;
			}
		RoomObj o;
		o.kind = "char"; o.x = o.x2 = cx; o.y = o.y2 = cy; o.code = tile; o.attr = attr;
		objs.push_back (o);
	}
	apply_objects ();
}

void RoomEditor::move_selected (int dx, int dy) {
	if (layer == 1) {
		if (bsel < 0) return;
		snapshot ();
		Baddie &b = bads [bsel];
		const Behaviour *bh = behaviour (b.beh);
		int st = bh && bh->tiles ? 1 : 8;
		b.v [0] += dx * st; b.v [2] += dx * st; b.v [1] += dy * st; b.v [3] += dy * st;
		apply_baddies (); show_baddie ();
		return;
	}
	if (sel < 0) return;
	RoomObj &o = objs [sel];
	int w = o.x2 - o.x, h = o.y2 - o.y;
	int nx = std::clamp (o.x + dx, 0, 31 - w), ny = std::clamp (o.y + dy, 0, 21 - h);
	if (nx == o.x && ny == o.y) return;
	snapshot ();
	o.x = nx; o.y = ny; o.x2 = nx + w; o.y2 = ny + h;
	apply_objects ();
}

void RoomEditor::delete_selected () {
	if (layer == 1) { delete_baddie (); return; }
	if (sel < 0) return;
	snapshot ();
	objs.erase (objs.begin () + sel);
	sel = -1;
	apply_objects ();
}

/* ----------------------------------------------------------- baddies */

void RoomEditor::bselect (int i) {
	bsel = (i >= 0 && i < (int) bads.size () && !bads [i].is_raw) ? i : -1;
	if (bsel >= 0) blist->select (bsel + 1); else blist->deselect ();
	show_baddie ();
	canvas->redraw ();
}

void RoomEditor::show_baddie () {
	bool on = bsel >= 0;
	const Behaviour *bh = on ? behaviour (bads [bsel].beh) : 0;
	static const char *N [] = { "X1", "Y1", "X2", "Y2", "SPEED" };
	static std::string labs [5];
	bool es = settings ().language == "es";
	for (int k = 0; k < 5; k ++) {
		labs [k] = std::string (N [k]);
		const std::string &lb = bh ? (es && !bh->label_es [k].empty () ? bh->label_es [k] : bh->label [k]) : labs [k];
		if (bh && !lb.empty ()) labs [k] = lb + " (" + N [k] + ")";
		else if (bh && bh->tiles && k < 4) labs [k] += tr ("room.in_cells");
		l_v [k]->label (labs [k].c_str ());
		if (on) s_v [k]->value (bads [bsel].v [k]);
		if (on && !(bh && bh->unused [k])) { s_v [k]->activate (); l_v [k]->activate (); }
		else { s_v [k]->deactivate (); if (on) l_v [k]->deactivate (); else l_v [k]->activate (); }
	}
	static std::string hl;
	hl = bh ? (es && !bh->help_es.empty () ? bh->help_es : bh->help) : "";
	l_bhelp->label (hl.c_str ());
	bool tiles = bh && bh->tiles;
	if (tiles) { c_fig->hide (); c_bink->hide (); k_bbright->hide (); s_tile->show (); s_battr->show (); }
	else { c_fig->show (); c_bink->show (); k_bbright->show (); s_tile->hide (); s_battr->hide (); }
	if (sprites.cpc) { c_bink->hide (); k_bbright->hide (); }
	if (on) {
		const Baddie &b = bads [bsel];
		for (size_t i = 0; i < behs.size (); i ++) if (behs [i].name == b.beh) c_beh->value ((int) i);
		if (tiles) { s_tile->value (b.tile); s_battr->value (b.ink); }
		else { c_fig->value (figure (b.fig)); c_bink->value (b.ink & 7); k_bbright->value ((b.ink & 64) != 0); }
	}
	for (Fl_Widget *w : { (Fl_Widget *) c_fig, (Fl_Widget *) c_bink, (Fl_Widget *) k_bbright, (Fl_Widget *) s_tile, (Fl_Widget *) s_battr, (Fl_Widget *) b_bdel }) {
		if (on) w->activate (); else w->deactivate ();
	}
	if (is_start () || mi < 0) b_start->deactivate (); else b_start->activate ();
	p_bad->redraw ();
}

void RoomEditor::add_baddie () {
	if (mi < 0) { fl_alert ("%s", tr ("room.not_in_map")); return; }
	int n = 0;
	for (auto &b : bads) if (!b.is_raw) n ++;
	read_max ();
	if (n >= max_enemies) {             /* past it: raise MAX_ENEMIES (8 at most) */
		if (n >= 8) { fl_alert ("%s", tr ("room.too_many8")); return; }
		if (fl_choice ("%s", tr ("button.cancel"), tr ("room.add"), 0, trf ("room.too_many", std::to_string (max_enemies), std::to_string (n + 1)).c_str ()) != 1) return;
		if (!raise_max (n + 1)) return;
	}
	int k = c_beh->value ();
	if (k < 0 || k >= (int) behs.size ()) return;
	snapshot ();
	Baddie b;
	b.beh = behs [k].name;
	if (behs [k].tiles) { b.v [0] = 14; b.v [1] = 10; b.v [2] = 17; b.v [3] = 10; b.v [4] = 4; b.tile = 62; b.ink = 2; }
	else {
		b.v [0] = 64; b.v [1] = 80; b.v [2] = 160; b.v [3] = 80; b.v [4] = 1; b.ink = 6;
		if (behs [k].shape == "box") { b.v [0] = 64; b.v [1] = 40; b.v [2] = 180; b.v [3] = 120; }
		if (behs [k].shape == "fall") { b.v [2] = 30; b.v [3] = 140; }
		b.fig = figs.empty () ? "?" : figs [0].name;
	}
	/* before the comments and blank lines at the end of the block */
	size_t at = bads.size ();
	while (at > 0 && bads [at - 1].is_raw && bads [at - 1].raw.find_first_not_of (" \t") == std::string::npos) at --;
	bads.insert (bads.begin () + at, b);
	bsel = (int) at;
	apply_baddies ();
	show_baddie ();
}

void RoomEditor::delete_baddie () {
	if (bsel < 0) return;
	snapshot ();
	bads.erase (bads.begin () + bsel);
	bsel = -1;
	apply_baddies ();
	show_baddie ();
}

void RoomEditor::set_start_here () {
	if (mi < 0) return;
	snapshot ();
	map.start = map.rooms [mi].name;
	touch ();
	show_baddie ();
}

int RoomEditor::handle (int e) {
	/* Ctrl+Z / Ctrl+Y also when the focus is elsewhere (the tree, a button):
	   FLTK offers unhandled keys to everyone as a shortcut */
	if (e == FL_SHORTCUT && visible_r ()) {
		int k = Fl::event_key ();
		bool ctrl = Fl::event_state () & (FL_CTRL | FL_COMMAND);
		Fl_Widget *f = Fl::focus ();
		bool typing = f && (dynamic_cast<Fl_Input_ *> (f) != 0);
		if (ctrl && !typing && k == 'z') { if (Fl::event_state () & FL_SHIFT) redo (); else undo (); return 1; }
		if (ctrl && !typing && k == 'y') { redo (); return 1; }
	}
	if (e == FL_KEYBOARD) {
		int k = Fl::event_key ();
		bool ctrl = Fl::event_state () & (FL_CTRL | FL_COMMAND);
		Fl_Widget *f = Fl::focus ();
		bool typing = f && (dynamic_cast<Fl_Input_ *> (f) != 0);
		if (ctrl && !typing && k == 'z') { if (Fl::event_state () & FL_SHIFT) redo (); else undo (); return 1; }
		if (ctrl && !typing && k == 'y') { redo (); return 1; }
		if (!typing && !ctrl) {
			if (k == FL_Delete || k == FL_BackSpace) { delete_selected (); return 1; }
			if (k == FL_Left) { move_selected (-1, 0); return 1; }
			if (k == FL_Right) { move_selected (1, 0); return 1; }
			if (k == FL_Up) { move_selected (0, -1); return 1; }
			if (k == FL_Down) { move_selected (0, 1); return 1; }
			if (k == 'g') { grid = !grid; canvas->redraw (); return 1; }
			if (k == 'k') { solid = !solid; canvas->redraw (); return 1; }
			if (k == 's') { set_tool (0); return 1; }
			if (k >= '1' && k <= '6') { set_tool (k - '0'); return 1; }
			if (k == 'b') { set_layer (1 - layer); return 1; }
		}
	}
	return Editor::handle (e);
}

bool RoomEditor::save () {
	if (!modified) return true;
	rooms.rooms [di].set_objects (objs);
	if (lay_touched) {                  /* the room's block art: its png (or none) */
		const ArtPiece *a = nullptr;
		for (auto &o : objs) if (o.kind == "art" && o.name == lay_name) a = art_get (lay_name);
		std::string png = join (join (join (dir, "gfx"), "art"), lay_name + ".png");
		if (a) {
			ArtPiece copy = *a;
			if (!art_save (lay_name, copy)) { fl_alert ("%s", trf ("msg.cant_write", png).c_str ()); return false; }
			if (g_file_changed) g_file_changed (png);
		} else if (file_exists (png)) { remove_file (png); art_forget (lay_name); }
		lay_touched = false;
	}
	/* only this room goes in: the rest of each file as it is now on disk
	   (the map editor or another room may have saved since) */
	if (file_stamp (rooms_path) != st_rooms) {
		RoomSet fresh;
		fresh.load (rooms_path, join (dir, "gfx/tiles.png"));
		int f = fresh.find (rooms.rooms [di].name);
		if (f < 0) f = fresh.add (rooms.rooms [di].name, -1);
		fresh.rooms [f] = rooms.rooms [di];
		rooms = fresh; di = f;
	}
	if (mi >= 0 && file_stamp (map_path) != st_map) {
		MapFile fresh;
		fresh.load (map_path);
		int f = fresh.find (room_name);
		if (f >= 0) {
			fresh.rooms [f].lines = map.rooms [mi].lines;
			if (map.start != o_start || map.start_x != o_sx || map.start_y != o_sy) {
				fresh.start = map.start; fresh.start_x = map.start_x; fresh.start_y = map.start_y;
			}
			map = fresh; mi = f;
		}
	}
	if (!rooms.save ()) { fl_alert ("%s", trf ("msg.cant_write", rooms_path).c_str ()); return false; }
	if (mi >= 0 && !map.save ()) { fl_alert ("%s", trf ("msg.cant_write", map_path).c_str ()); return false; }
	st_map = file_stamp (map_path); st_rooms = file_stamp (rooms_path);
	o_start = map.start; o_sx = map.start_x; o_sy = map.start_y;
	modified = false;
	if (g_file_changed) { g_file_changed (rooms_path); if (mi >= 0) g_file_changed (map_path); }
	if (on_change) on_change (this);
	return true;
}

void RoomEditor::test_rect (int x, int y, int x2, int y2) {
	RoomObj o;
	o.kind = "rect"; o.x = x; o.y = y; o.x2 = x2; o.y2 = y2; o.code = tile; o.attr = attr;
	add_object (o);
}

void RoomEditor::test_baddie (const std::string &beh) {
	for (size_t i = 0; i < behs.size (); i ++) if (behs [i].name == beh) c_beh->value ((int) i);
	add_baddie ();
}

/* the same drawing in fewer bytes (roomopt.h); Ctrl+Z takes it back */
void RoomEditor::optimise () {
	if (di < 0) return;
	rooms.rooms [di].set_objects (objs);
	int before = room_objects_bytes (objs);
	std::vector<RoomObj> o;
	if (!room_optimise (rooms, di, o)) { status_text (trf ("room.optimised_not", std::to_string (before))); return; }
	snapshot ();
	objs = o;
	sel = -1;
	apply_objects ();
	status_text (trf ("room.optimised", std::to_string (before), std::to_string (room_objects_bytes (objs))));
}

/* shown again: if the map editor (or another room) saved map.txt or
   rooms.txt meanwhile, read them again (nothing here is unsaved: leaving
   this editor saved it) */
void RoomEditor::activated () {
	if (!modified && (file_stamp (map_path) != st_map || file_stamp (rooms_path) != st_rooms)) reload ();
	else fill_baddie_list ();           /* (MAX_ENEMIES may have changed) */
}

/* a room that draws a shared design ("uses" in map.txt): what is drawn
   here is drawn in all of them, so the tab says so */
std::string RoomEditor::design_note () const {
	if (mi < 0 || map.rooms [mi].design.empty ()) return "";
	const std::string &d = map.rooms [mi].design;
	int n = 0;
	for (auto &r : map.rooms) if (r.draws () == d) n ++;
	return " " + trf ("room.shared", d, std::to_string (n));
}

/* ====================================================================== */
/* Block art                                                               */
/* ====================================================================== */

/* the room's own block art (the object "art room_NAME X Y") as 32 x 22
   cells */
void RoomEditor::lay_load () {
	lay.assign (32 * 22, -1);
	for (auto &o : objs)
		if (o.kind == "art" && o.name == lay_name) {
			const ArtPiece *a = art_get (lay_name);
			if (!a) continue;
			for (int r = 0; r < a->h; r ++)
				for (int c = 0; c < a->w; c ++)
					if (o.y + r < 22 && o.x + c < 32) lay [(o.y + r) * 32 + o.x + c] = a->cells [r * a->w + c];
		}
}

/* where lay has something: x0, y0 - x1, y1; false if nothing */
static bool lay_box (const std::vector<short> &lay, int &x0, int &y0, int &x1, int &y1) {
	x0 = 32; y0 = 22; x1 = -1; y1 = -1;
	for (int r = 0; r < 22; r ++)
		for (int c = 0; c < 32; c ++)
			if (lay [r * 32 + c] >= 0) { x0 = std::min (x0, c); x1 = std::max (x1, c); y0 = std::min (y0, r); y1 = std::max (y1, r); }
	return x1 >= 0;
}

void RoomEditor::lay_piece () {
	int x0, y0, x1, y1;
	ArtPiece a;
	if (lay_box (lay, x0, y0, x1, y1)) {
		a.w = x1 - x0 + 1; a.h = y1 - y0 + 1;
		a.cells.assign (a.w * a.h, -1);
		for (int r = 0; r < a.h; r ++)
			for (int c = 0; c < a.w; c ++) a.cells [r * a.w + c] = lay [(y0 + r) * 32 + x0 + c];
	}
	art_put (lay_name, a);
}

/* after painting: the piece, and its object (at the end if new; gone if
   nothing is painted) */
void RoomEditor::lay_apply () {
	lay_touched = true;
	lay_piece ();
	int x0, y0, x1, y1, k = -1;
	for (size_t i = 0; i < objs.size (); i ++) if (objs [i].kind == "art" && objs [i].name == lay_name) k = (int) i;
	if (!lay_box (lay, x0, y0, x1, y1)) {
		if (k >= 0) { objs.erase (objs.begin () + k); if (sel == k) sel = -1; else if (sel > k) sel --; }
	} else {
		if (k < 0) {
			RoomObj o;
			o.kind = "art"; o.name = lay_name;
			objs.push_back (o);
			k = (int) objs.size () - 1;
		}
		RoomObj &o = objs [k];
		o.x = x0; o.y = y0; o.w = x1 - x0 + 1; o.h = y1 - y0 + 1; o.x2 = x1; o.y2 = y1;
	}
	rooms.rooms [di].set_objects (objs);
	fill_object_list ();
	touch ();
}

/* the object of the room's art was moved (or deleted, or undone): the
   cells go with it */
void RoomEditor::lay_sync () {
	int k = -1, x0, y0, x1, y1;
	for (size_t i = 0; i < objs.size (); i ++) if (objs [i].kind == "art" && objs [i].name == lay_name) k = (int) i;
	bool any = lay_box (lay, x0, y0, x1, y1);
	if (k < 0) {
		if (any) { lay.assign (32 * 22, -1); lay_touched = true; lay_piece (); }
		return;
	}
	if (!any) return;
	int dx = objs [k].x - x0, dy = objs [k].y - y0;
	if (!dx && !dy) return;
	std::vector<short> n (32 * 22, -1);
	for (int r = 0; r < 22; r ++)
		for (int c = 0; c < 32; c ++)
			if (lay [r * 32 + c] >= 0 && r + dy >= 0 && r + dy < 22 && c + dx >= 0 && c + dx < 32) n [(r + dy) * 32 + c + dx] = lay [r * 32 + c];
	lay = n;
	lay_touched = true;
	lay_piece ();
}

static unsigned char rom_block_row (int n, int y) {
	return ((n & (y < 4 ? 2 : 8)) ? 0xF0 : 0) | ((n & (y < 4 ? 1 : 4)) ? 0x0F : 0);
}

/* tiles 152-167 must be the ROM block graphics (as in the stories editor:
   blank ones are filled in, if you say so) */
bool RoomEditor::blocks_ready () {
	std::vector<int> bad;
	bool blank = true;
	for (int n = 0; n < 16; n ++)
		for (int y = 0; y < 8; y ++)
			if (rooms.tile_row (152 + n, y) != rom_block_row (n, y)) {
				bad.push_back (152 + n);
				for (int yy = 0; yy < 8; yy ++) if (rooms.tile_row (152 + n, yy)) blank = false;
				break;
			}
	if (bad.empty ()) return true;
	if (!blank) { fl_alert ("%s", tr ("story.blocks_taken")); return false; }
	if (fl_choice ("%s", tr ("button.cancel"), tr ("story.png_add"), 0, tr ("story.blocks_ask")) != 1) return false;
	Sheet sh;
	std::string tp = join (dir, "gfx/tiles.png");
	if (!sh.load (tp, false)) return false;
	for (int t : bad)
		for (int y = 0; y < 8; y ++)
			for (int x = 0; x < 8; x ++) sh.set_tile_px (t, x, y, rom_block_row (t - 152, y) & (128 >> x));
	if (!sh.save (tp)) { fl_alert ("%s", trf ("msg.cant_write", tp).c_str ()); return false; }
	rooms.load_tiles (tp);
	if (g_file_changed) g_file_changed (tp);
	return true;
}

static int colour_dist (int a, int b) {
	unsigned char r1, g1, b1, r2, g2, b2;
	zx_colour (a, r1, g1, b1); zx_colour (b, r2, g2, b2);
	return (r1 - r2) * (r1 - r2) + (g1 - g2) * (g1 - g2) + (b1 - b2) * (b1 - b2);
}

/* a quarter of a cell of the room's block art, as the stories editor
   paints them: a colour the cell has, just the quarter; a third one
   replaces the colour fewer of its other quarters have (a tie: the one
   that looks more like it); BRIGHT is the cell's. Button 3 takes the
   colour; erase: the whole cell see-through */
void RoomEditor::paint_block (int qx, int qy, int button, bool shift, bool erase) {
	int cx = qx / 2, cy = qy / 2;
	if (cx < 0 || cx > 31 || cy < 0 || cy > 21) return;
	if ((int) lay.size () != 32 * 22) lay.assign (32 * 22, -1);
	int bit = ((qy & 1) ? 4 : 1) << ((qx & 1) ? 0 : 1);
	int v = lay [cy * 32 + cx];
	int pat = v < 0 ? 0 : v & 15, ink = v < 0 ? 0 : (v >> 4) & 7, paper = v < 0 ? 0 : (v >> 7) & 7, br = v < 0 ? 0 : (v >> 10) & 1;
	if (button == 3) {
		if (v < 0) { pick (cx, cy); return; }
		int c = (pat & bit) ? ink : paper;
		attr = c | (br ? 64 : 0);
		sync_controls ();
		return;
	}
	int nv;
	if (erase) nv = -1;
	else {
		if (shift) pat &= ~bit;
		else {
			int c = attr & 7;
			if (c != 0) br = (attr & 64) ? 1 : 0;
			if ((pat & bit) && c == ink) {}
			else if (!(pat & bit) && c == paper) {}
			else if (c == ink) pat |= bit;
			else if (c == paper) pat &= ~bit;
			else {
				int ni = 0, np = 0;
				for (int b = 1; b < 16; b <<= 1) if (b != bit) ((pat & b) ? ni : np) ++;
				bool repl_ink = ni < np || (ni == np && colour_dist (c, ink) < colour_dist (c, paper));
				if (repl_ink) { ink = c; pat |= bit; }
				else { paper = c; pat &= ~bit; }
			}
		}
		if (pat == 15) { pat = 0; paper = ink; }
		if (pat == 0) ink = paper;
		if (!ink && !paper) br = 0;
		nv = pat | ink << 4 | paper << 7 | br << 10;
	}
	if (nv == v) return;
	lay [cy * 32 + cx] = (short) nv;
	lay_apply ();
}

void RoomEditor::put_piece (int cx, int cy) {
	const ArtPiece *a = art_get (piece);
	if (!a) { fl_beep (); return; }
	RoomObj o;
	o.kind = "art"; o.name = piece;
	o.x = std::min (cx, 32 - a->w); o.y = std::min (cy, 22 - a->h);
	if (o.x < 0 || o.y < 0) { fl_beep (); return; }
	o.w = a->w; o.h = a->h; o.x2 = o.x + a->w - 1; o.y2 = o.y + a->h - 1;
	add_object (o);
}

/* the room's block art becomes a piece of its own, gfx/art/NAME.png, that
   other rooms (and stories) can use; here its object becomes that piece */
void RoomEditor::save_piece () {
	int x0, y0, x1, y1;
	if (!lay_box (lay, x0, y0, x1, y1)) { fl_alert ("%s", tr ("room.mkpiece_none")); return; }
	const char *r = fl_input ("%s", "", tr ("room.mkpiece_ask"));
	if (!r) return;
	std::string n;
	for (const char *p = r; *p; p ++) n += isalnum ((unsigned char) *p) ? *p : '_';
	if (n.empty ()) return;
	if (file_exists (join (join (join (dir, "gfx"), "art"), n + ".png")) &&
	    fl_choice ("%s", tr ("button.cancel"), tr ("room.mkpiece_replace"), 0, trf ("room.mkpiece_exists", n).c_str ()) != 1) return;
	save_piece_as (n);
}

bool RoomEditor::save_piece_as (const std::string &n) {
	const ArtPiece *a = art_get (lay_name);
	if (!a || n == lay_name) return false;
	ArtPiece copy = *a;
	std::string png = join (join (join (dir, "gfx"), "art"), n + ".png");
	if (!art_save (n, copy)) { fl_alert ("%s", trf ("msg.cant_write", png).c_str ()); return false; }
	if (g_file_changed) g_file_changed (png);
	snapshot ();
	for (auto &o : objs) if (o.kind == "art" && o.name == lay_name) o.name = n;
	lay.assign (32 * 22, -1);
	lay_touched = true;
	lay_piece ();
	piece = n;
	fill_pieces ();
	apply_objects ();
	status_text (trf ("room.mkpiece_done", n, std::to_string (art_bytes (copy))));
	return true;
}

/* gfx/art's pieces (not the rooms' own) in the choice */
void RoomEditor::fill_pieces () {
	c_piece->clear ();
	int k = -1, i = 0;
	for (const std::string &n : art_names ()) {
		if (n.rfind ("room_", 0) == 0) continue;
		std::string l;
		for (char c : n) { if (c == '/' || c == '&' || c == '_' || c == '\\') l += '\\'; l += c; }
		c_piece->add (l.c_str ());
		if (n == piece) k = i;
		i ++;
	}
	if (k < 0 && i) { k = 0; piece = c_piece->menu () [0].label (); }
	if (k >= 0) c_piece->value (k);
}

void RoomEditor::test_block (int qx, int qy, int c, int bright, int erase) {
	if (tool != 5) set_tool (5);
	attr = c | (bright ? 64 : 0);
	snapshot ();
	paint_block (qx, qy, 1, false, erase != 0);
}
