/*
 * TOTETE Studio - roomopt.cxx
 * The optimiser works backwards: the last object drawn shows whole, so it
 * picks first the object that explains the most cells for its bytes (cells
 * already explained may be covered: something drawn later hides them),
 * then the one under it, and so on, until every cell that differs from
 * the backdrop is explained. Run twice (two ways of weighing gain against
 * bytes); the smaller wins.
 */
#include "roomopt.h"
#include <cstring>
#include <algorithm>

namespace {

const int RH = 22, RW = 32;
typedef int Grid [RH][RW];

void paint (const std::vector<RoomObj> &objs, Grid g) {
	for (const RoomObj &o : objs) {
		if (o.kind == "art") {
			const ArtPiece *a = art_get (o.name);
			if (a)
				for (int r = 0; r < a->h && o.y + r < RH; r ++)
					for (int c = 0; c < a->w && o.x + c < RW; c ++) {
						int v = a->cells [r * a->w + c];
						if (v >= 0) g [o.y + r][o.x + c] = ((152 + (v & 15)) << 8) | ArtPiece::attr_of (v);
					}
			continue;
		}
		if (o.kind.empty () || o.code == 255) continue;
		int x2 = o.kind == "char" ? o.x : o.x2, y2 = o.kind == "char" ? o.y : o.y2;
		int w = o.kind == "pattern" ? std::max (1, o.w) : 1, h = o.kind == "pattern" ? std::max (1, o.h) : 1;
		for (int r = o.y; r <= y2 && r < RH; r ++)
			for (int c = o.x; c <= x2 && c < RW; c ++) {
				int t;
				if (o.kind == "zigzag") t = o.code + ((c - o.x + r - o.y) & 1);
				else t = o.code + ((r - o.y) % h) * w + ((c - o.x) % w);
				if (t == 255) continue;
				g [r][c] = ((t & 255) << 8) | (o.attr & 255);
			}
	}
}

void blank (Grid g) { for (int r = 0; r < RH; r ++) for (int c = 0; c < RW; c ++) g [r][c] = 7; }

struct Field {
	int kind;                           // 0 one tile, 1 zigzag, 2 pattern
	int code, attr, w, h, px, py;
	Grid v;                             // the cell it would draw everywhere
};

int cost_of (const RoomObj &o) {
	if (o.kind == "char") return 5;
	if (o.kind == "art") { const ArtPiece *a = art_get (o.name); return 3 + (a ? art_bytes (*a) : 0); }
	if (o.kind == "pattern" && o.x2 - o.x + 1 == o.w && o.y2 - o.y + 1 == o.h) return 5;
	return o.kind.empty () ? 0 : 7;
}

RoomObj make (const Field &f, int x0, int y0, int x1, int y1) {
	RoomObj o;
	o.x = x0; o.y = y0; o.x2 = x1; o.y2 = y1; o.code = f.code; o.attr = f.attr;
	if (f.kind == 0) o.kind = (x0 == x1 && y0 == y1) ? "char" : "rect";
	else if (f.kind == 1) o.kind = "zigzag";
	else { o.kind = "pattern"; o.w = f.w; o.h = f.h; }
	return o;
}

std::vector<RoomObj> greedy (const Grid tg, const Grid under, const std::vector<Field> &F, int mode) {
	static bool expl [RH][RW];
	memset (expl, 0, sizeof expl);
	std::vector<RoomObj> out;
	for (;;) {
		bool left = false;
		for (int r = 0; r < RH && !left; r ++) for (int c = 0; c < RW; c ++) if (tg [r][c] != under [r][c] && !expl [r][c]) { left = true; break; }
		if (!left) break;
		double bs1 = -1e9, bs2 = -1e9;
		RoomObj best; bool found = false;
		for (const Field &f : F) {
			bool ok [RH][RW]; int gain [RH][RW]; bool any = false;
			for (int r = 0; r < RH; r ++)
				for (int c = 0; c < RW; c ++) {
					bool m = f.v [r][c] == tg [r][c];
					ok [r][c] = expl [r][c] || m;
					gain [r][c] = (m && !expl [r][c] && tg [r][c] != under [r][c]) ? 1 : 0;
					any = any || gain [r][c];
				}
			if (!any) continue;
			for (int y0 = 0; y0 < RH; y0 ++) {
				if (f.kind == 2 && ((y0 - f.py) % f.h + f.h) % f.h) continue;
				bool colok [RW]; int colg [RW];
				for (int c = 0; c < RW; c ++) colok [c] = true, colg [c] = 0;
				for (int y1 = y0; y1 < RH; y1 ++) {
					bool anyok = false;
					for (int c = 0; c < RW; c ++) { colok [c] = colok [c] && ok [y1][c]; colg [c] += gain [y1][c]; anyok = anyok || colok [c]; }
					if (!anyok) break;
					for (int x = 0; x < RW; ) {
						if (!colok [x]) { x ++; continue; }
						int a = x;
						while (x < RW && colok [x]) x ++;
						int b = x - 1;
						int starts [2], ns = 0;
						if (f.kind == 0) starts [ns ++] = a;
						else if (f.kind == 1) { for (int s = a; s <= a + 1; s ++) if (((s + y0 + f.px) & 1) == 0) starts [ns ++] = s; }
						else starts [ns ++] = a + (((f.px - a) % f.w) + f.w) % f.w;
						for (int k = 0; k < ns; k ++) {
							int xa = starts [k];
							if (xa > b) continue;
							int g = 0;
							for (int c = xa; c <= b; c ++) g += colg [c];
							if (g <= 0) continue;
							RoomObj o = make (f, xa, y0, b, y1);
							int cst = cost_of (o);
							double s1 = mode == 0 ? (double) g / cst : g - 0.5 * cst, s2 = g;
							if (s1 > bs1 || (s1 == bs1 && s2 > bs2)) { bs1 = s1; bs2 = s2; best = o; found = true; }
						}
					}
				}
			}
		}
		if (!found) break;                  // can't happen: a char explains any cell
		for (int r = best.y; r <= best.y2; r ++) for (int c = best.x; c <= best.x2; c ++) expl [r][c] = true;
		out.push_back (best);
	}
	return std::vector<RoomObj> (out.rbegin (), out.rend ());
}

bool same (const Grid a, const Grid b) {
	for (int r = 0; r < RH; r ++) for (int c = 0; c < RW; c ++) if (a [r][c] != b [r][c]) return false;
	return true;
}

}

int room_objects_bytes (const std::vector<RoomObj> &o) {
	int n = 0;
	for (auto &x : o) n += cost_of (x);
	return n;
}

bool room_optimise (const RoomSet &set, int room, std::vector<RoomObj> &out) {
	if (room < 0 || room >= (int) set.rooms.size ()) return false;
	const RoomDesign &d = set.rooms [room];
	std::vector<RoomObj> all = d.objects (), keep, walls, draw;
	/* comments stay first; invisible walls last, if nothing covers them later */
	std::vector<RoomObj> arts;          /* block art: last, over the rest, if nothing drawn later covers it */
	for (size_t i = 0; i < all.size (); i ++) {
		const RoomObj &o = all [i];
		if (o.kind.empty ()) { keep.push_back (o); continue; }
		if (o.kind == "art") {
			for (size_t j = i + 1; j < all.size (); j ++) {
				const RoomObj &p = all [j];
				if (p.kind.empty () || p.kind == "art" || p.code == 255) continue;
				int px2 = p.kind == "char" ? p.x : p.x2, py2 = p.kind == "char" ? p.y : p.y2;
				if (p.x <= o.x2 && px2 >= o.x && p.y <= o.y2 && py2 >= o.y) return false;
			}
			arts.push_back (o);
			continue;
		}
		if (o.code != 255) { draw.push_back (o); continue; }
		for (size_t j = i + 1; j < all.size (); j ++) {
			const RoomObj &p = all [j];
			if (p.kind.empty () || p.code == 255) continue;
			int px2 = p.kind == "char" ? p.x : p.x2, py2 = p.kind == "char" ? p.y : p.y2;
			int ox2 = o.kind == "char" ? o.x : o.x2, oy2 = o.kind == "char" ? o.y : o.y2;
			if (p.x <= ox2 && px2 >= o.x && p.y <= oy2 && py2 >= o.y) return false;
		}
		walls.push_back (o);
	}
	Grid under, tg;
	blank (under);
	std::vector<RoomObj> bgobjs;
	int b = (d.bg && !d.is_backdrop ()) ? set.backdrop_index (d.bg) : -1;
	if (b >= 0 && b != room) { bgobjs = set.rooms [b].objects (); paint (bgobjs, under); }
	memcpy (tg, under, sizeof tg);
	paint (draw, tg);
	/* the fields: each tile and colour on the screen; the zigzags and
	   patterns of the room and its backdrop, in each phase */
	std::vector<Field> F;
	std::vector<int> vals;
	for (int r = 0; r < RH; r ++)
		for (int c = 0; c < RW; c ++)
			if (tg [r][c] != under [r][c] && std::find (vals.begin (), vals.end (), tg [r][c]) == vals.end ()) vals.push_back (tg [r][c]);
	for (int v : vals) {
		Field f {0, v >> 8, v & 255, 1, 1, 0, 0, {}};
		for (int r = 0; r < RH; r ++) for (int c = 0; c < RW; c ++) f.v [r][c] = v;
		F.push_back (f);
	}
	std::vector<RoomObj> src = draw;
	src.insert (src.end (), bgobjs.begin (), bgobjs.end ());
	std::vector<std::vector<int>> seen;
	for (const RoomObj &o : src) {
		if (o.code == 255) continue;
		if (o.kind == "zigzag") {
			std::vector<int> k {1, o.code, o.attr};
			if (std::find (seen.begin (), seen.end (), k) != seen.end ()) continue;
			seen.push_back (k);
			for (int p = 0; p < 2; p ++) {
				Field f {1, o.code, o.attr, 1, 1, p, 0, {}};
				for (int r = 0; r < RH; r ++) for (int c = 0; c < RW; c ++) f.v [r][c] = (((o.code + ((c + r + p) & 1)) & 255) << 8) | (o.attr & 255);
				F.push_back (f);
			}
		} else if (o.kind == "pattern" && o.w >= 1 && o.h >= 1 && (o.w > 1 || o.h > 1)) {
			std::vector<int> k {2, o.code, o.attr, o.w, o.h};
			if (std::find (seen.begin (), seen.end (), k) != seen.end ()) continue;
			seen.push_back (k);
			for (int px = 0; px < o.w; px ++)
				for (int py = 0; py < o.h; py ++) {
					Field f {2, o.code, o.attr, o.w, o.h, px, py, {}};
					for (int r = 0; r < RH; r ++)
						for (int c = 0; c < RW; c ++) {
							int t = o.code + (((r - py) % o.h + o.h) % o.h) * o.w + (((c - px) % o.w + o.w) % o.w);
							f.v [r][c] = t == 255 ? -1 : (((t & 255) << 8) | (o.attr & 255));
						}
					F.push_back (f);
				}
		}
	}
	std::vector<RoomObj> bestv;
	int bestc = room_objects_bytes (draw);
	for (int mode = 0; mode < 2; mode ++) {
		std::vector<RoomObj> v = greedy (tg, under, F, mode);
		Grid chk;
		memcpy (chk, under, sizeof chk);
		paint (v, chk);
		if (!same (chk, tg)) continue;      // never: but then keep what there was
		int c = room_objects_bytes (v);
		if (c < bestc) { bestc = c; bestv = v; }
	}
	if (bestv.empty () && !draw.empty ()) return false;
	if (draw.empty ()) return false;
	out = keep;
	out.insert (out.end (), bestv.begin (), bestv.end ());
	out.insert (out.end (), arts.begin (), arts.end ());
	out.insert (out.end (), walls.begin (), walls.end ());
	return true;
}
