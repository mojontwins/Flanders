/*
 * TOTETE Studio - projtree.cxx
 */
#include <cstring>
#include "projtree.h"
#include "files.h"
#include "i18n.h"
#include <sstream>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

static std::string esc (std::string s) {        /* "/" is Fl_Tree's separator */
	for (size_t i = 0; (i = s.find ('/', i)) != std::string::npos; i += 2) s.replace (i, 1, "\\/");
	return s;
}

void ProjectTree::scan (const std::string &d) {
	dir = d;
	cpc = project_is_cpc (d);
	name = fs::path (d).filename ().string ();
	items.clear ();
	entries.clear ();
	auto add = [&] (const std::string &where, ItemKind k, const std::string &label, const std::string &path,
	                const std::string &arg = "", int num = -1) {
		items.push_back (std::make_unique<Item> ());
		Item *it = items.back ().get ();
		it->kind = k; it->label = label; it->path = path; it->arg = arg; it->number = num;
		entries.push_back ({ where.empty () ? esc (label) : where + "/" + esc (label), it });
		return it;
	};
	std::string fMap = tr ("tree.map"), fRooms = fMap + "/" + tr ("tree.rooms"), fBack = fMap + "/" + tr ("tree.backdrops");
	std::string fGfx = tr ("tree.graphics"), fSfx = tr ("tree.sfx"), fSrc = tr ("tree.source");
	std::string fEng = fSrc + "/" + tr ("tree.engine"), fFiles = tr ("tree.files");

	add ("", IK_CONFIG, tr ("tree.config"), join (d, "config.h"));
	add ("", IK_MAP, fMap, join (d, "gfx/map.txt"));
	int n = 0;
	for (const std::string &l : read_lines (join (d, "gfx/map.txt"))) {
		auto w = words (l);
		if (w.size () < 2 || w [0] != "room") continue;
		std::string nm = (isdigit ((unsigned char) w [1][0]) && w.size () > 2) ? w [2] : w [1];
		char num [8];
		snprintf (num, sizeof num, "%02d ", n);
		add (fRooms, IK_ROOM, num + nm, join (d, "gfx/map.txt"), nm, n);
		n ++;
	}
	for (const std::string &l : read_lines (join (d, "gfx/rooms.txt"))) {
		if (l.rfind ("room bg ", 0) == 0) add (fBack, IK_BACKDROP, l.substr (5), join (d, "gfx/rooms.txt"), l.substr (5));
	}
	{	/* the designs that several rooms draw ("uses NAME" in map.txt) */
		std::vector<std::pair<std::string, int>> sh;
		for (const std::string &l : read_lines (join (d, "gfx/map.txt"))) {
			auto w = words (l);
			if (w.empty () || w [0] != "room") continue;
			for (size_t i = 1; i + 1 < w.size (); i ++)
				if (w [i] == "uses") {
					auto f = std::find_if (sh.begin (), sh.end (), [&] (auto &p) { return p.first == w [i + 1]; });
					if (f == sh.end ()) sh.push_back ({ w [i + 1], 1 }); else f->second ++;
				}
		}
		std::string fDes = fMap + "/" + tr ("tree.designs");
		for (auto &p : sh) add (fDes, IK_BACKDROP, trf ("tree.design", p.first, std::to_string (p.second)), join (d, "gfx/rooms.txt"), p.first);
	}
	add (fGfx, IK_IMAGE, "tiles.png", join (d, "gfx/tiles.png"));
	add (fGfx, IK_IMAGE, "sprites.png", join (d, "gfx/sprites.png"));
	add (fGfx, IK_TEXT, tr ("tree.figures"), join (d, "gfx/sprites.txt"));
	if (cpc) add (fGfx, IK_TEXT, "palette.txt", join (d, "gfx/palette.txt"));
	add ("", IK_TEXT, tr ("tree.script"), join (d, "gfx/script.txt"));
	std::string sfx = join (d, "sound/sfx.txt");
	add ("", IK_SFX, fSfx, sfx);
	for (const std::string &l : read_lines (sfx)) {
		auto w = words (l);
		if (w.size () >= 2 && w [0] == "sfx") add (fSfx, IK_SFX, w [1], sfx, w [1]);
	}
	bool st_title = false, st_won = false, st_over = false;    /* stories doing the title / the endings */
	{
		std::string st = join (d, "gfx/stories.txt"), fSt = tr ("tree.stories");
		add ("", IK_STORY, fSt, st);
		for (const std::string &l : read_lines (st)) {
			auto w = words (l);
			if (w.size () >= 2 && (w [0] == "story" || w [0] == "screen" || w [0] == "figure")) add (fSt, IK_STORY, w [1], st, w [1]);
			if (w.size () == 2 && w [0] == "title") st_title = true;
			if (w.size () == 2 && w [0] == "won") st_won = true;
			if (w.size () == 2 && w [0] == "over") st_over = true;
		}
	}
	add ("", IK_MUSIC, tr ("tree.music"), join (d, cpc ? "sound/title.wyz" : "sound/title.txt"));
	/* the game's code: the usual four, then every other .h / .c of the
	   game's folder (extern.h, its data...); one a story replaces says so */
	for (const char *f : { "title.h", "ending.h", "hud.h", "user.h" })
		if (file_exists (join (d, f))) {
			bool unused = (!strcmp (f, "title.h") && st_title) || (!strcmp (f, "ending.h") && st_won && st_over);
			add (fSrc, IK_TEXT, unused ? trf ("tree.src_unused", f) : std::string (f), join (d, f));
		}
	{
		std::vector<std::string> more;
		std::error_code e;
		for (auto it = fs::directory_iterator (d, e); it != fs::directory_iterator (); it.increment (e)) {
			std::string n = it->path ().filename ().string (), ext = it->path ().extension ().string ();
			if (!it->is_regular_file () || (ext != ".h" && ext != ".c")) continue;
			if (n == "config.h" || n == "title.h" || n == "ending.h" || n == "hud.h" || n == "user.h") continue;
			more.push_back (n);
		}
		std::sort (more.begin (), more.end ());
		for (const std::string &n : more) add (fSrc, IK_TEXT, n, join (d, n));
	}
	/* the game's own engine */
	std::string eng = join (d, "engine");
	if (dir_exists (eng)) {
		std::vector<std::string> files;
		std::error_code e;
		for (auto it = fs::recursive_directory_iterator (eng, e); it != fs::recursive_directory_iterator (); it.increment (e)) {
			std::string ext = it->path ().extension ().string ();
			if (it->is_regular_file () && (ext == ".c" || ext == ".h" || ext == ".txt" || ext == ".def"))
				files.push_back (fs::relative (it->path (), eng).generic_string ());
		}
		std::sort (files.begin (), files.end ());
		for (const std::string &f : files) {
			std::string where = fEng, leaf = f;
			size_t s = f.rfind ('/');
			if (s != std::string::npos) { where += "/" + esc (f.substr (0, s)); leaf = f.substr (s + 1); }
			add (where, IK_TEXT, leaf, join (eng, f));
		}
	}
	add (fFiles, IK_TEXT, "map.txt", join (d, "gfx/map.txt"));
	add (fFiles, IK_TEXT, "rooms.txt", join (d, "gfx/rooms.txt"));
	add (fFiles, IK_TEXT, "config.h", join (d, "config.h"));
}

std::string item_text_file (const Item &it) {
	return it.path;
}
