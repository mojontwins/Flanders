/*
 * TOTETE Studio - pixels.cxx
 */
#include "pixels.h"
#include <FL/Fl_PNG_Image.H>
#include <cstring>

static bool is_red (const unsigned char *c) { return c [0] > 160 && c [1] < 100 && c [2] < 100; }
static bool is_dark (const unsigned char *c) { return c [0] + c [1] + c [2] < 384; }

void auto_paper (Frame &f) {
	unsigned char out [16][16];
	int st [600][2], sp = 0, x, y;
	memset (out, 0, sizeof out);
	for (x = 0; x < 16; x ++) {
		st [sp][0] = x; st [sp ++][1] = 0;
		st [sp][0] = x; st [sp ++][1] = 15;
		st [sp][0] = 0; st [sp ++][1] = x;
		st [sp][0] = 15; st [sp ++][1] = x;
	}
	while (sp) {
		sp --;
		x = st [sp][0]; y = st [sp][1];
		if (x < 0 || x > 15 || y < 0 || y > 15 || out [y][x] || f.s [y][x] == PX_INK) continue;
		out [y][x] = 1;
		if (sp < 590) {
			st [sp][0] = x + 1; st [sp ++][1] = y;
			st [sp][0] = x - 1; st [sp ++][1] = y;
			st [sp][0] = x; st [sp ++][1] = y + 1;
			st [sp][0] = x; st [sp ++][1] = y - 1;
		}
	}
	for (y = 0; y < 16; y ++)
		for (x = 0; x < 16; x ++) {
			if (f.s [y][x] == PX_INK) continue;
			int keep = out [y][x];
			for (int dy = -1; dy <= 1; dy ++)
				for (int dx = -1; dx <= 1; dx ++)
					if (x + dx >= 0 && x + dx < 16 && y + dy >= 0 && y + dy < 16 && f.s [y + dy][x + dx] == PX_INK) keep = 0;
			f.s [y][x] = keep ? PX_CLEAR : PX_PAPER;
		}
}

bool Sheet::load (const std::string &png, bool sprites) {
	w = h = 0; rgb.clear ();
	Fl_PNG_Image img (png.c_str ());
	if (img.fail () || img.w () < 1 || !img.data () || !img.data () [0]) return false;
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int depth = img.d (), ld = img.ld () ? img.ld () : img.w () * depth;
	w = img.w (); h = img.h ();
	rgb.assign ((size_t) w * h * 3, 0);
	std::vector<bool> clear ((size_t) w * h, false);
	for (int y = 0; y < h; y ++)
		for (int x = 0; x < w; x ++) {
			const unsigned char *p = d + y * ld + x * depth;
			unsigned char *o = at (x, y);
			if (depth >= 3) { o [0] = p [0]; o [1] = p [1]; o [2] = p [2]; }
			else o [0] = o [1] = o [2] = p [0];
			bool a = depth == 4 ? p [3] >= 128 : depth == 2 ? p [1] >= 128 : true;
			if (!a) clear [y * w + x] = true;
		}
	/* see-through pixels of the file: solid colours that read the same */
	for (int y = 0; y < h; y ++)
		for (int x = 0; x < w; x ++) {
			if (!clear [y * w + x]) continue;
			unsigned char *o = at (x, y);
			bool red = false;
			if (sprites && x < 256) {
				int ox = x & ~15, oy = y & ~15;
				for (int yy = oy; yy < oy + 16 && yy < h && !red; yy ++)
					for (int xx = ox; xx < ox + 16 && xx < w; xx ++)
						if (!clear [yy * w + xx] && is_red (at (xx, yy))) { red = true; break; }
			}
			if (red) { o [0] = 255; o [1] = 0; o [2] = 0; } else o [0] = o [1] = o [2] = 0;
		}
	return true;
}

bool Sheet::save (const std::string &png) const {
	return fl_write_png (png.c_str (), rgb.data (), w, h, 3) == 0;
}

bool Sheet::tile_px (int t, int x, int y) const {
	int px = (t & 31) * 8 + x, py = (t >> 5) * 8 + y;
	if (px >= w || py >= h) return false;
	return !is_dark (at (px, py));
}

void Sheet::set_tile_px (int t, int x, int y, bool ink) {
	int px = (t & 31) * 8 + x, py = (t >> 5) * 8 + y;
	if (px >= w || py >= h) return;
	unsigned char *o = at (px, py);
	o [0] = o [1] = o [2] = ink ? 255 : 0;
}

Frame Sheet::frame (int f) const {
	Frame fr;
	memset (fr.s, 0, sizeof fr.s);
	int ox = (f & 15) * 16, oy = (f >> 4) * 16;
	if (ox + 16 > w || oy + 16 > h) return fr;
	for (int y = 0; y < 16; y ++)
		for (int x = 0; x < 16; x ++) if (is_red (at (ox + x, oy + y))) fr.own_mask = true;
	for (int y = 0; y < 16; y ++)
		for (int x = 0; x < 16; x ++) {
			const unsigned char *c = at (ox + x, oy + y);
			if (fr.own_mask) fr.s [y][x] = is_red (c) ? PX_CLEAR : is_dark (c) ? PX_INK : PX_PAPER;
			else fr.s [y][x] = is_dark (c) ? PX_CLEAR : PX_INK;
		}
	if (!fr.own_mask) auto_paper (fr);
	return fr;
}

void Sheet::put_frame (int f, const Frame &fr) {
	int ox = (f & 15) * 16, oy = (f >> 4) * 16;
	if (ox + 16 > w || oy + 16 > h) return;
	for (int y = 0; y < 16; y ++)
		for (int x = 0; x < 16; x ++) {
			unsigned char *o = at (ox + x, oy + y);
			int s = fr.s [y][x];
			if (fr.own_mask) {
				if (s == PX_CLEAR) { o [0] = 255; o [1] = 0; o [2] = 0; }
				else o [0] = o [1] = o [2] = s == PX_INK ? 0 : 255;
			} else o [0] = o [1] = o [2] = s == PX_INK ? 255 : 0;
		}
}

void Sheet::add_row () {
	rgb.resize ((size_t) w * (h + 16) * 3, 0);
	h += 16;
}
