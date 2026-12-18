/*
 * TOTETE Studio - mapeditor.cxx
 */
#include "mapeditor.h"
#include "roomopt.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "settings.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Menu_Item.H>
#include <cmath>
#include <regex>
#include <algorithm>

#define NODE_W 128                  /* the picture: a room at half size */
#define NODE_H 88
#define LABEL_H 18
#define HANDLE 12
#define SNAP 8
#define BAR_H 36

/* ====================================================================== */
/* The canvas                                                              */
/* ====================================================================== */

class GraphCanvas : public Fl_Widget {
	MapEditor *ed;
	double zoom = 1.0, panx = 0, pany = 0;
	int sel = -1, sel_link_room = -1, sel_link_side = -1;
	enum { NONE, MOVE, LINK, PAN } drag = NONE;
	int drag_dx = 0, drag_dy = 0, link_room = -1, link_side = -1, mx = 0, my = 0, pan_x0 = 0, pan_y0 = 0;
	double panx0 = 0, pany0 = 0;
	bool moved = false;
	std::map<std::string, Fl_RGB_Image *> pics;     // design -> picture (full size)
	std::map<std::string, Fl_Image *> scaled;       // design -> at the zoom
	int scaled_w = 0;
public:
	GraphCanvas (int x, int y, int w, int h, MapEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	~GraphCanvas () { clear_pics (); }
	void clear_pics () {
		for (auto &p : scaled) delete p.second;
		for (auto &p : pics) delete p.second;
		scaled.clear (); pics.clear ();
	}
	int sx (double wx) const { return x () + (int) lround ((wx - panx) * zoom); }
	int sy (double wy) const { return y () + (int) lround ((wy - pany) * zoom); }
	double wx (int X) const { return (X - x ()) / zoom + panx; }
	double wy (int Y) const { return (Y - y ()) / zoom + pany; }

	Fl_Image *picture (const MapRoom &r) {
		int w = (int) lround (NODE_W * zoom), h = (int) lround (NODE_H * zoom);
		if (w != scaled_w) { for (auto &p : scaled) delete p.second; scaled.clear (); scaled_w = w; }
		const std::string &d = r.draws ();
		auto s = scaled.find (d);
		if (s != scaled.end ()) return s->second;
		auto p = pics.find (d);
		if (p == pics.end ()) {
			unsigned char *rgb = new unsigned char [256 * 176 * 3];
			ed->rooms.render (ed->rooms.find (d), rgb);
			Fl_RGB_Image *im = new Fl_RGB_Image (rgb, 256, 176, 3);
			im->alloc_array = 1;
			p = pics.insert ({ d, im }).first;
		}
		Fl_Image *sc = p->second->copy (std::max (8, w), std::max (6, h));
		scaled [d] = sc;
		return sc;
	}

	/* a side's handle, in world coordinates (its centre) */
	static void handle_at (const MapRoom &r, int side, double &x, double &y) {
		switch (side) {
		case EX_L: x = r.gx; y = r.gy + NODE_H / 2.0; break;
		case EX_R: x = r.gx + NODE_W; y = r.gy + NODE_H / 2.0; break;
		case EX_U: x = r.gx + NODE_W / 2.0; y = r.gy; break;
		default:   x = r.gx + NODE_W / 2.0; y = r.gy + NODE_H; break;
		}
	}

	int room_at (int X, int Y) const {
		double a = wx (X), b = wy (Y);
		auto &v = ed->map.rooms;
		for (int i = (int) v.size () - 1; i >= 0; i --)
			if (a >= v [i].gx && a < v [i].gx + NODE_W && b >= v [i].gy && b < v [i].gy + NODE_H + LABEL_H) return i;
		return -1;
	}

	bool handle_hit (int X, int Y, int &room, int &side) const {
		auto &v = ed->map.rooms;
		double r = (HANDLE / 2.0 + 3) / zoom;
		for (int i = (int) v.size () - 1; i >= 0; i --)
			for (int s = 0; s < 4; s ++) {
				double hx, hy;
				handle_at (v [i], s, hx, hy);
				if (fabs (wx (X) - hx) <= r && fabs (wy (Y) - hy) <= r) { room = i; side = s; return true; }
			}
		return false;
	}

	/* a link's curve, screen points */
	void curve (int i, int s, int k, std::vector<std::pair<double, double>> &pts) const {
		auto &v = ed->map.rooms;
		double x0, y0, x1, y1;
		handle_at (v [i], s, x0, y0);
		handle_at (v [k], opposite (s), x1, y1);
		static const int nx [4] = { -1, 1, 0, 0 }, ny [4] = { 0, 0, -1, 1 };
		double d = std::max (40.0, std::hypot (x1 - x0, y1 - y0) / 3);
		double cx0 = x0 + nx [s] * d, cy0 = y0 + ny [s] * d;
		int o = opposite (s);
		double cx1 = x1 + nx [o] * d, cy1 = y1 + ny [o] * d;
		pts.clear ();
		for (int t = 0; t <= 24; t ++) {
			double u = t / 24.0, a = (1 - u) * (1 - u) * (1 - u), b = 3 * u * (1 - u) * (1 - u), c = 3 * u * u * (1 - u), e = u * u * u;
			pts.push_back ({ sx (a * x0 + b * cx0 + c * cx1 + e * x1), sy (a * y0 + b * cy0 + c * cy1 + e * y1) });
		}
	}

	bool link_hit (int X, int Y, int &room, int &side) const {
		auto &v = ed->map.rooms;
		std::vector<std::pair<double, double>> pts;
		for (int i = 0; i < (int) v.size (); i ++)
			for (int s = 0; s < 4; s ++) {
				int k = v [i].ex [s];
				if (k < 0) continue;
				curve (i, s, k, pts);
				for (size_t j = 1; j < pts.size (); j ++) {
					double ax = pts [j - 1].first, ay = pts [j - 1].second, bx = pts [j].first, by = pts [j].second;
					double dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
					double t = l ? std::clamp (((X - ax) * dx + (Y - ay) * dy) / l, 0.0, 1.0) : 0;
					if (std::hypot (ax + t * dx - X, ay + t * dy - Y) < 5) { room = i; side = s; return true; }
				}
			}
		return false;
	}

	/* an arrow tip at (x1, y1), pointing from (x0, y0); outlined, so it
	   shows over a room's picture too */
	void arrow (double x0, double y0, double x1, double y1, Fl_Color c) {
		double a = atan2 (y1 - y0, x1 - x0), l = std::clamp (16 * zoom, 11.0, 22.0);
		int ax = (int) lround (x1 - l * cos (a - 0.45)), ay = (int) lround (y1 - l * sin (a - 0.45));
		int bx = (int) lround (x1 - l * cos (a + 0.45)), by = (int) lround (y1 - l * sin (a + 0.45));
		fl_color (c);
		fl_polygon ((int) lround (x1), (int) lround (y1), ax, ay, bx, by);
		fl_color (theme ().dark ? FL_BLACK : FL_WHITE);
		fl_loop ((int) lround (x1), (int) lround (y1), ax, ay, bx, by);
	}

	void draw () override {
		const Theme &T = theme ();
		auto &v = ed->map.rooms;
		fl_push_clip (x (), y (), w (), h ());
		fl_color (T.canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		/* a grid every 4 snaps, faint */
		fl_color (T.canvas_grid);
		double step = SNAP * 8;
		for (double gx = floor (panx / step) * step; sx (gx) < x () + w (); gx += step) fl_yxline (sx (gx), y (), y () + h ());
		for (double gy = floor (pany / step) * step; sy (gy) < y () + h (); gy += step) fl_xyline (x (), sy (gy), x () + w ());
		/* the links */
		Fl_Color link_c = T.dark ? fl_rgb_color (200, 200, 200) : fl_rgb_color (40, 40, 40);
		Fl_Color one_c = T.dark ? fl_rgb_color (240, 170, 80) : fl_rgb_color (200, 110, 0);
		std::vector<std::pair<double, double>> pts;
		struct Tip { double x0, y0, x1, y1; Fl_Color c; };
		std::vector<Tip> tips;              /* one-way links: drawn over the rooms */
		for (int i = 0; i < (int) v.size (); i ++)
			for (int s = 0; s < 4; s ++) {
				int k = v [i].ex [s];
				if (k < 0) continue;
				bool both = v [k].ex [opposite (s)] == i;
				if (both && k < i) continue;              /* drawn once */
				if (both && k == i && s > opposite (s)) continue;
				bool selected = (sel_link_room == i && sel_link_side == s) ||
				                (both && sel_link_room == k && sel_link_side == opposite (s));
				curve (i, s, k, pts);
				fl_color (selected ? T.sel : both ? link_c : one_c);
				fl_line_style (both ? FL_SOLID : FL_DASH, selected ? 4 : 2);
				fl_begin_line ();
				for (auto &p : pts) fl_vertex (p.first, p.second);
				fl_end_line ();
				fl_line_style (0);
				if (!both) {                /* a tip halfway and one at the end */
					Fl_Color c = selected ? T.sel : one_c;
					size_t m = pts.size () / 2, n = pts.size ();
					tips.push_back ({ pts [m - 1].first, pts [m - 1].second, pts [m + 1].first, pts [m + 1].second, c });
					tips.push_back ({ pts [n - 3].first, pts [n - 3].second, pts [n - 1].first, pts [n - 1].second, c });
				}
			}
		/* the link being made */
		if (drag == LINK && link_room >= 0) {
			double hx, hy;
			handle_at (v [link_room], link_side, hx, hy);
			fl_color (T.sel);
			fl_line_style (FL_DASH, 2);
			fl_line (sx (hx), sy (hy), mx, my);
			fl_line_style (0);
		}
		/* the rooms */
		int si = ed->map.find (ed->map.start);
		fl_font (FL_HELVETICA, std::max (9, (int) lround (12 * std::min (zoom, 1.3))));
		for (int i = 0; i < (int) v.size (); i ++) {
			const MapRoom &r = v [i];
			int X = sx (r.gx), Y = sy (r.gy), W = (int) lround (NODE_W * zoom), H = (int) lround (NODE_H * zoom);
			if (X > x () + w () || Y > y () + h () || X + W < x () || Y + H + 40 < y ()) continue;
			Fl_Image *im = picture (r);
			if (im) im->draw (X, Y);
			fl_color (i == sel ? T.sel : T.dark ? fl_rgb_color (140, 140, 140) : fl_rgb_color (60, 60, 60));
			fl_line_style (FL_SOLID, i == sel ? 3 : 1);
			fl_rect (X - 1, Y - 1, W + 2, H + 2);
			fl_line_style (0);
			char num [8];
			snprintf (num, sizeof num, "%02d ", i);
			std::string lab = std::string (num) + r.name;
			if (!r.design.empty ()) lab += "  (" + r.design + ")";
			fl_color (T.text_fg);
			fl_draw (lab.c_str (), X, Y + H + 2, W + 60, (int) lround (LABEL_H * zoom), FL_ALIGN_TOP_LEFT | FL_ALIGN_CLIP, 0, 0);
			/* badges: start, fly */
			int bx = X + 3;
			if (i == si) {
				fl_color (fl_rgb_color (40, 170, 60));
				fl_rectf (bx, Y + 3, 40, 14);
				fl_color (FL_WHITE);
				fl_draw (tr ("map.start"), bx, Y + 3, 40, 14, FL_ALIGN_CENTER);
				bx += 44;
			}
			if (r.fly) {
				fl_color (fl_rgb_color (60, 110, 200));
				fl_rectf (bx, Y + 3, 30, 14);
				fl_color (FL_WHITE);
				fl_draw ("fly", bx, Y + 3, 30, 14, FL_ALIGN_CENTER);
			}
			/* the handles */
			for (int s = 0; s < 4; s ++) {
				double hx, hy;
				handle_at (r, s, hx, hy);
				int hs = HANDLE;
				fl_color (r.ex [s] >= 0 ? (T.dark ? fl_rgb_color (220, 220, 220) : fl_rgb_color (30, 30, 30)) : T.sel);
				fl_rectf (sx (hx) - hs / 2, sy (hy) - hs / 2, hs, hs);
				fl_color (T.canvas_bg);
				fl_rect (sx (hx) - hs / 2, sy (hy) - hs / 2, hs, hs);
			}
		}
		if (v.empty ()) {
			fl_color (T.out_dim);
			fl_font (FL_HELVETICA, 14);
			fl_draw (tr ("map.empty"), x (), y (), w (), h (), FL_ALIGN_CENTER | FL_ALIGN_WRAP);
		}
		for (const Tip &t : tips) arrow (t.x0, t.y0, t.x1, t.y1, t.c);
		fl_pop_clip ();
	}

	void set_zoom (double z, int X, int Y) {
		z = std::clamp (z, 0.25, 3.0);
		double a = wx (X), b = wy (Y);
		zoom = z;
		panx = a - (X - x ()) / zoom;
		pany = b - (Y - y ()) / zoom;
		redraw ();
	}
	void zoom_by (double f) { set_zoom (zoom * f, x () + w () / 2, y () + h () / 2); }

	void fit () {
		auto &v = ed->map.rooms;
		if (v.empty ()) { zoom = 1; panx = pany = 0; redraw (); return; }
		double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
		for (auto &r : v) { x0 = std::min (x0, (double) r.gx); y0 = std::min (y0, (double) r.gy); x1 = std::max (x1, r.gx + NODE_W + 60.0); y1 = std::max (y1, r.gy + NODE_H + LABEL_H + 0.0); }
		double m = 40;
		zoom = std::clamp (std::min (w () / (x1 - x0 + 2 * m), h () / (y1 - y0 + 2 * m)), 0.25, 1.5);
		panx = x0 - m - (w () / zoom - (x1 - x0 + 2 * m)) / 2;
		pany = y0 - m - (h () / zoom - (y1 - y0 + 2 * m)) / 2;
		redraw ();
	}

	void select_room (int i) { sel = i; sel_link_room = sel_link_side = -1; redraw (); }
	void forget () { sel = -1; sel_link_room = sel_link_side = -1; }

	void context (int X, int Y) {
		int i = room_at (X, Y);
		if (i < 0) {
			Fl_Menu_Item m [] = { { tr ("map.add_here"), 0, 0, 0, FL_MENU_DIVIDER }, { tr ("map.optimise_all") }, { 0 } };
			const Fl_Menu_Item *r = m->popup (X, Y);
			if (r == m) ed->add_room ((int) wx (X), (int) wy (Y));
			else if (r == m + 1) ed->optimise_all ();
			return;
		}
		select_room (i);
		const MapRoom &r = ed->map.rooms [i];
		Fl_Menu_Item m [] = {
			{ tr ("map.edit_room"), 0, 0, 0, FL_MENU_DIVIDER },
			{ tr ("map.set_start") },
			{ tr ("map.fly"), 0, 0, 0, FL_MENU_TOGGLE | (r.fly ? FL_MENU_VALUE : 0) | FL_MENU_DIVIDER },
			{ tr ("map.rename") },
			{ tr ("map.duplicate") },
			{ tr ("map.to_backdrop"), 0, 0, 0, FL_MENU_DIVIDER },
			{ tr ("map.delete") },
			{ 0 } };
		const Fl_Menu_Item *c = m->popup (X, Y);
		if (!c) return;
		switch ((int) (c - m)) {
		case 0: if (ed->open_room) ed->open_room (r.name); break;
		case 1: ed->set_start (i); break;
		case 2: ed->toggle_fly (i); break;
		case 3: ed->rename_room (i); break;
		case 4: ed->duplicate_room (i); break;
		case 5: ed->copy_as_backdrop (i); break;
		case 6: ed->delete_room (i); break;
		}
	}

	int handle (int e) override {
		auto &v = ed->map.rooms;
		int X = Fl::event_x (), Y = Fl::event_y ();
		switch (e) {
		case FL_ENTER: case FL_MOVE: return 1;
		case FL_FOCUS: case FL_UNFOCUS: return 1;
		case FL_PUSH: {
			take_focus ();
			mx = X; my = Y; moved = false;
			if (Fl::event_button () == FL_RIGHT_MOUSE) { context (X, Y); return 1; }
			if (Fl::event_button () == FL_MIDDLE_MOUSE) { drag = PAN; pan_x0 = X; pan_y0 = Y; panx0 = panx; pany0 = pany; return 1; }
			int r, s;
			if (handle_hit (X, Y, r, s)) {
				drag = LINK; link_room = r; link_side = s;
				return 1;
			}
			int i = room_at (X, Y);
			if (i >= 0) {
				if (Fl::event_clicks ()) { if (ed->open_room) ed->open_room (v [i].name); return 1; }
				select_room (i);
				drag = MOVE;
				drag_dx = (int) (wx (X) - v [i].gx); drag_dy = (int) (wy (Y) - v [i].gy);
				return 1;
			}
			if (link_hit (X, Y, r, s)) { sel = -1; sel_link_room = r; sel_link_side = s; redraw (); return 1; }
			forget ();
			drag = PAN; pan_x0 = X; pan_y0 = Y; panx0 = panx; pany0 = pany;
			redraw ();
			return 1;
		}
		case FL_DRAG:
			mx = X; my = Y;
			if (drag == MOVE && sel >= 0) {
				int nx = (int) (wx (X) - drag_dx), ny = (int) (wy (Y) - drag_dy);
				nx = (int) lround (nx / (double) SNAP) * SNAP; ny = (int) lround (ny / (double) SNAP) * SNAP;
				if (nx != v [sel].gx || ny != v [sel].gy) {
					if (!moved) ed->snapshot ();
					moved = true;
					v [sel].gx = nx; v [sel].gy = ny;
					ed->touch ();
				}
			} else if (drag == PAN) {
				panx = panx0 - (X - pan_x0) / zoom;
				pany = pany0 - (Y - pan_y0) / zoom;
			}
			redraw ();
			return 1;
		case FL_RELEASE:
			if (drag == LINK) {
				int t = room_at (X, Y), hr, hs;
				if (t < 0 && handle_hit (X, Y, hr, hs)) t = hr;
				if (t >= 0) ed->link (link_room, link_side, t, (Fl::event_state () & FL_SHIFT) != 0);
				else if (std::hypot (X - mx, Y - my) < 3) {}
			}
			drag = NONE; link_room = -1;
			redraw ();
			return 1;
		case FL_MOUSEWHEEL:
			set_zoom (zoom * (Fl::event_dy () < 0 ? 1.15 : 1 / 1.15), X, Y);
			return 1;
		case FL_KEYBOARD: {
			int k = Fl::event_key ();
			bool ctrl = Fl::event_state () & (FL_CTRL | FL_COMMAND);
			if (k == FL_Delete || k == FL_BackSpace) {
				if (sel >= 0) ed->delete_room (sel);
				else if (sel_link_room >= 0) {
					int i = sel_link_room, s = sel_link_side;
					sel_link_room = sel_link_side = -1;
					ed->unlink (i, s, true);
				}
				return 1;
			}
			if (ctrl && k == 'z') { ed->undo (); return 1; }
			if (k == '+' || k == '=' || k == FL_KP + '+') { zoom_by (1.2); return 1; }
			if (k == '-' || k == FL_KP + '-') { zoom_by (1 / 1.2); return 1; }
			if (k == FL_Home) { fit (); return 1; }
			if (k == FL_F + 2 && sel >= 0) { ed->rename_room (sel); return 1; }
			if ((k == FL_Enter || k == FL_KP_Enter) && sel >= 0 && ed->open_room) { ed->open_room (v [sel].name); return 1; }
			return 0;
		}
		}
		return Fl_Widget::handle (e);
	}
	friend class MapEditor;
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

MapEditor::MapEditor (int x, int y, int w, int h, const std::string &dir) : Editor (x, y, w, h) {
	map_path = join (dir, "gfx/map.txt");
	rooms_path = join (dir, "gfx/rooms.txt");
	tiles_path = join (dir, "gfx/tiles.png");
	script_path = join (dir, "gfx/script.txt");
	Fl_Group *bar = new Fl_Group (x, y, w, BAR_H);
	Fl_Button *a = new Fl_Button (x + 6, y + 5, 120, 26);
	a->callback ([] (Fl_Widget *, void *d) {
		MapEditor *m = (MapEditor *) d;
		GraphCanvas *c = m->canvas;
		m->add_room ((int) c->wx (c->x () + c->w () / 2) - NODE_W / 2, (int) c->wy (c->y () + c->h () / 2) - NODE_H / 2);
	}, this);
	Fl_Button *zo = new Fl_Button (x + 132, y + 5, 30, 26, "-");
	zo->callback ([] (Fl_Widget *, void *d) { ((MapEditor *) d)->canvas->zoom_by (1 / 1.2); }, this);
	Fl_Button *zi = new Fl_Button (x + 164, y + 5, 30, 26, "+");
	zi->callback ([] (Fl_Widget *, void *d) { ((MapEditor *) d)->canvas->zoom_by (1.2); }, this);
	Fl_Button *f = new Fl_Button (x + 196, y + 5, 70, 26);
	f->callback ([] (Fl_Widget *, void *d) { ((MapEditor *) d)->canvas->fit (); }, this);
	Fl_Button *u = new Fl_Button (x + 268, y + 5, 80, 26);
	u->callback ([] (Fl_Widget *, void *d) { ((MapEditor *) d)->undo (); }, this);
	Fl_Box *hb = new Fl_Box (x + 356, y + 5, w - 362, 26);
	hb->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
	hb->labelsize (12);
	bar->resizable (hb);
	bar->end ();
	b_add = a; b_zin = zi; b_zout = zo; b_fit = f; b_undo = u; hint = hb;
	canvas = new GraphCanvas (x, y + BAR_H, w, h - BAR_H, this);
	resizable (canvas);
	end ();
	relabel ();
	reload ();
}

void MapEditor::gfx_changed () {
	rooms.load_tiles (tiles_path);
	canvas->clear_pics ();
	canvas->redraw ();
}

void MapEditor::reload () {
	map.load (map_path);
	rooms.load (rooms_path, tiles_path);
	map.layout_missing ();
	loaded_names.clear ();
	for (auto &r : map.rooms) loaded_names.push_back (r.name);
	renamed.clear ();
	undo_stack.clear ();
	modified = rooms_modified = false;
	canvas->clear_pics ();
	canvas->forget ();
	if (!fitted) { canvas->fit (); fitted = true; }   // (later: the view stays)
	canvas->redraw ();
	st_map = file_stamp (map_path); st_rooms = file_stamp (rooms_path);
	if (on_change) on_change (this);
}

void MapEditor::activated () {
	if (!modified && (file_stamp (map_path) != st_map || file_stamp (rooms_path) != st_rooms)) reload ();
}

void MapEditor::relabel () {
	b_add->label (tr ("map.add"));
	b_fit->label (tr ("map.fit"));
	b_undo->label (tr ("map.undo"));
	b_zin->tooltip (tr ("map.zoom_in"));
	b_zout->tooltip (tr ("map.zoom_out"));
	hint->label (tr ("map.hint"));
	canvas->redraw ();
}

void MapEditor::theme_changed () { redraw (); }

void MapEditor::snapshot () {
	undo_stack.push_back ({ map.rooms, map.start, rooms.rooms });
	if (undo_stack.size () > 100) undo_stack.erase (undo_stack.begin ());
}

void MapEditor::touch () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
	canvas->redraw ();
}

void MapEditor::undo () {
	if (undo_stack.empty ()) { fl_beep (); return; }
	Snap s = undo_stack.back ();
	undo_stack.pop_back ();
	if (s.designs.size () != rooms.rooms.size ()) rooms_modified = true;
	map.rooms = s.rooms; map.start = s.start; rooms.rooms = s.designs;
	canvas->forget ();
	canvas->clear_pics ();
	touch ();
}

void MapEditor::link (int from, int side, int to, bool both) {
	auto &v = map.rooms;
	if (from < 0 || to < 0) return;
	if (v [from].ex [side] == to && (!both || v [to].ex [opposite (side)] == from)) return;
	snapshot ();
	v [from].ex [side] = to;
	if (both) v [to].ex [opposite (side)] = from;
	touch ();
}

void MapEditor::unlink (int from, int side, bool both) {
	auto &v = map.rooms;
	int to = v [from].ex [side];
	if (to < 0) return;
	snapshot ();
	v [from].ex [side] = -1;
	if (both && v [to].ex [opposite (side)] == from) v [to].ex [opposite (side)] = -1;
	touch ();
}

void MapEditor::add_room (int wx, int wy) {
	snapshot ();
	MapRoom r;
	r.name = map.new_name ("room");
	while (rooms.find (r.name) >= 0) r.name += "x";
	int like = canvas->sel >= 0 ? rooms.find (map.rooms [canvas->sel].draws ()) : (map.rooms.empty () ? -1 : rooms.find (map.rooms [0].draws ()));
	rooms.add (r.name, like);
	rooms_modified = true;
	r.gx = (int) lround (wx / (double) SNAP) * SNAP; r.gy = (int) lround (wy / (double) SNAP) * SNAP;
	r.has_pos = true;
	map.rooms.push_back (r);
	if (map.start.empty ()) map.start = r.name;
	canvas->select_room ((int) map.rooms.size () - 1);
	touch ();
	save ();                            /* saved at once: the tree has it, it opens */
}

void MapEditor::duplicate_room (int i) {
	snapshot ();
	MapRoom r = map.rooms [i];
	r.design = r.draws ();
	r.name = map.new_name (map.rooms [i].name);
	for (int s = 0; s < 4; s ++) r.ex [s] = -1;
	r.gx += 24; r.gy += 24;
	map.rooms.push_back (r);
	canvas->select_room ((int) map.rooms.size () - 1);
	touch ();
	save ();
}

/* off the map only, or its drawing (rooms.txt) too when no other room
   draws it */
void MapEditor::delete_room (int i) {
	if (i < 0 || i >= (int) map.rooms.size ()) return;
	const std::string d = map.rooms [i].draws ();
	bool shared = false;
	for (int j = 0; j < (int) map.rooms.size (); j ++) if (j != i && map.rooms [j].draws () == d) shared = true;
	bool has = rooms.find (d) >= 0;
	int c;
	if (shared || !has) c = fl_choice ("%s", tr ("button.cancel"), tr ("map.delete"), 0,
	                                   trf (has ? "map.ask_delete_shared" : "map.ask_delete", map.rooms [i].name, d).c_str ());
	else c = fl_choice ("%s", tr ("button.cancel"), tr ("map.delete_map"), tr ("map.delete_all"), trf ("map.ask_delete_all", map.rooms [i].name).c_str ());
	if (c == 0) return;
	do_delete (i, c == 2);
}

void MapEditor::do_delete (int i, bool drawing) {
	snapshot ();
	std::string d = map.rooms [i].draws ();
	map.remove (i);
	if (drawing) {
		int k = rooms.find (d);
		if (k >= 0) { rooms.rooms.erase (rooms.rooms.begin () + k); rooms_modified = true; }
	}
	canvas->forget ();
	canvas->clear_pics ();
	touch ();
	save ();
}

void MapEditor::rename_room (int i) {
	const char *n = fl_input ("%s", map.rooms [i].name.c_str (), tr ("map.ask_name"));
	if (!n || !*n) return;
	do_rename (i, n);
}

void MapEditor::do_rename (int i, const char *n) {
	std::string s;
	for (const char *p = n; *p; p ++) s += (isalnum ((unsigned char) *p) || *p == '_') ? *p : '_';
	if (s == map.rooms [i].name) return;
	if (map.find (s) >= 0 || (rooms.find (s) >= 0 && map.rooms [i].draws () != s)) { fl_alert ("%s", trf ("map.name_taken", s).c_str ()); return; }
	snapshot ();
	std::string old = map.rooms [i].name;
	/* its drawing is renamed too, if it is its own and no other room uses it */
	if (map.rooms [i].design.empty ()) {
		bool shared = false;
		for (auto &r : map.rooms) if (&r != &map.rooms [i] && r.design == old) shared = true;
		int d = rooms.find (old);
		if (!shared && d >= 0) { rooms.rooms [d].name = s; rooms_modified = true; canvas->clear_pics (); }
		else map.rooms [i].design = old;
	}
	map.rooms [i].name = s;
	if (map.start == old) map.start = s;
	/* first name -> this one (for the script) */
	std::string first = old;
	for (auto &p : renamed) if (p.second == old) first = p.first;
	renamed [first] = s;
	touch ();
}

/* a backdrop is a drawing of rooms.txt called "bg NAME" (not a room of the
   map): this copies the room's drawing into a new one */
void MapEditor::copy_as_backdrop (int i) {
	if (i < 0 || i >= (int) map.rooms.size ()) return;
	int d = rooms.find (map.rooms [i].draws ());
	if (d < 0) return;
	const char *n = fl_input ("%s", map.rooms [i].name.c_str (), tr ("map.ask_backdrop"));
	if (!n || !*n) return;
	if (do_backdrop (i, n)) fl_message ("%s", trf ("map.backdrop_made", rooms.rooms.back ().name).c_str ());
}

bool MapEditor::do_backdrop (int i, const char *n) {
	int d = rooms.find (map.rooms [i].draws ());
	if (d < 0) return false;
	std::string s;
	for (const char *p = n; *p; p ++) s += (isalnum ((unsigned char) *p) || *p == '_') ? *p : '_';
	std::string full = "bg " + s;
	if (rooms.find (full) >= 0) { fl_alert ("%s", trf ("map.name_taken", full).c_str ()); return false; }
	snapshot ();
	RoomDesign r = rooms.rooms [d];
	r.name = full;
	r.bg = 0; r.hdr1 = 0;               // a backdrop has no backdrop
	r.set_objects (r.objects ());
	rooms.rooms.push_back (r);          // at the end: the others keep their numbers
	rooms_modified = true;
	touch ();
	return true;
}

/* every drawing of rooms.txt (rooms and backdrops) the same in fewer
   bytes (roomopt.h); Ctrl+Z takes it back */
void MapEditor::optimise_all () {
	int n = do_optimise_all ();
	if (n <= 0) fl_message ("%s", tr ("map.optimised_none"));
	else fl_message ("%s", trf ("map.optimised", std::to_string (n), std::to_string (last_optimised)).c_str ());
}

int MapEditor::do_optimise_all () {
	int saved = 0, rooms_n = 0;
	std::vector<std::vector<RoomObj>> res (rooms.rooms.size ());
	std::vector<bool> got (rooms.rooms.size (), false);
	for (size_t i = 0; i < rooms.rooms.size (); i ++) {
		int before = room_objects_bytes (rooms.rooms [i].objects ());
		if (room_optimise (rooms, (int) i, res [i])) {
			got [i] = true; rooms_n ++;
			saved += before - room_objects_bytes (res [i]);
		}
	}
	last_optimised = saved;
	if (!rooms_n) return 0;
	snapshot ();
	for (size_t i = 0; i < rooms.rooms.size (); i ++)
		if (got [i]) rooms.rooms [i].set_objects (res [i]);
	rooms_modified = true;
	canvas->clear_pics ();
	touch ();
	return rooms_n;
}

void MapEditor::set_start (int i) {
	snapshot ();
	map.start = map.rooms [i].name;
	touch ();
}

void MapEditor::toggle_fly (int i) {
	snapshot ();
	map.rooms [i].fly = !map.rooms [i].fly;
	touch ();
}

/* the script: rooms by number (as loaded) become names, renamed rooms
   their new names */
void MapEditor::update_script () {
	std::string text;
	if (!read_file (script_path, text)) return;
	std::string out = text;
	/* numbers: ENTERING SCREEN n, PRESS FIRE AT n, WARP TO n */
	std::regex num ("(ENTERING\\s+SCREEN|PRESS\\s+FIRE\\s+AT|WARP\\s+TO)(\\s+)([0-9]+)\\b", std::regex::icase);
	std::string r;
	auto it = std::sregex_iterator (out.begin (), out.end (), num);
	size_t last = 0;
	bool numbers = false;
	for (; it != std::sregex_iterator (); ++ it) {
		int n = std::stoi ((*it) [3]);
		r += out.substr (last, it->position (0) - last);
		std::string name = n < (int) loaded_names.size () ? loaded_names [n] : "";
		if (!name.empty () && renamed.count (name)) name = renamed [name];
		if (!name.empty () && map.find (name) >= 0 && (n >= (int) map.rooms.size () || map.rooms [n].name != name)) {
			r += (*it) [1].str () + (*it) [2].str () + name;
			numbers = true;
		} else r += it->str (0);
		last = it->position (0) + it->length (0);
	}
	r += out.substr (last);
	out = r;
	for (auto &p : renamed) {
		if (p.first == p.second) continue;
		std::regex w ("\\b" + p.first + "\\b");
		out = std::regex_replace (out, w, p.second);
	}
	if (out != text) {
		write_file (script_path, out);
		if (g_file_changed) g_file_changed (script_path);
		(void) numbers;
	}
}

bool MapEditor::save () {
	if (!modified) return true;
	if (rooms_modified) {
		if (!rooms.save ()) { fl_alert ("%s", trf ("msg.cant_write", rooms_path).c_str ()); return false; }
	}
	update_script ();
	if (!map.save ()) { fl_alert ("%s", trf ("msg.cant_write", map_path).c_str ()); return false; }
	if (g_file_changed) g_file_changed (rooms_path);    /* (after map.txt: the tree reads both) */
	loaded_names.clear ();
	for (auto &r : map.rooms) loaded_names.push_back (r.name);
	renamed.clear ();
	modified = rooms_modified = false;
	st_map = file_stamp (map_path); st_rooms = file_stamp (rooms_path);
	if (on_change) on_change (this);
	return true;
}

void MapEditor::test_link (const std::string &a, int side, const std::string &b, bool both) {
	link (map.find (a), side, map.find (b), both);
}

void MapEditor::test_move (const std::string &room, int gx, int gy) {
	int i = map.find (room);
	if (i < 0) return;
	snapshot ();
	map.rooms [i].gx = gx; map.rooms [i].gy = gy; map.rooms [i].has_pos = true;
	touch ();
	canvas->redraw ();
}
