/*
 * TOTETE Studio - newproject.cxx
 */
#include "newproject.h"
#include "i18n.h"
#include "files.h"
#include "settings.h"
#include <FL/Fl.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/fl_ask.H>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

/* GAME_NAME in config.h: the name, upper case, 10 letters (CPC: 16) */
static void set_game_name (const std::string &dir, const std::string &name) {
	std::string path = join (dir, "config.h"), text, out;
	if (!read_file (path, text)) return;
	std::string n;
	size_t max = project_is_cpc (dir) ? 16 : 10;
	for (char c : name) if (n.size () < max && c != '"' && c != '\\') n += (char) toupper ((unsigned char) c);
	size_t i = text.find ("#define GAME_NAME");
	if (i == std::string::npos) return;
	size_t a = text.find ('"', i), b = a == std::string::npos ? a : text.find ('"', a + 1);
	if (b == std::string::npos) return;
	text.replace (a + 1, b - a - 1, n);
	write_file (path, text);
}

bool create_project (const std::string &dir, const std::string &starter, std::string &err) {
	std::string tot = totete_dir ();
	if (tot.empty ()) { err = tr ("msg.no_totete"); return false; }
	std::string from = join (join (tot, "examples"), starter);
	if (!copy_tree (from, dir, { "build" }, err) || !copy_tree (join (tot, "engine"), join (dir, "engine"), {}, err)) return false;
	set_game_name (dir, fs::path (dir).filename ().string ());
	/* a new Spectrum game: the baddies' hit box as the player's, 12 x 12 at
	   4, 4 (config.def keeps the whole sprite, for the games made before) */
	std::string cfg = join (dir, "config.h"), text;
	if (!project_is_cpc (dir) && read_file (cfg, text) && text.find ("BADDIE_HIT_X") == std::string::npos)
		write_file (cfg, text + "\n/* the baddies' hit box, 12 x 12 at 4, 4 of the sprite */\n"
		                         "#define BADDIE_HIT_X    4\n#define BADDIE_HIT_Y    4\n#define BADDIE_HIT_W    12\n#define BADDIE_HIT_H    12\n");
	return true;
}

std::string new_project_dialog () {
	std::string tot = totete_dir ();
	if (tot.empty ()) { fl_alert ("%s", tr ("msg.no_totete")); return ""; }
	/* the starting games: examples/ */
	/* the starting games of each machine (examples/, by config.h) */
	static std::vector<std::string> starters [2];
	starters [0].clear (); starters [1].clear ();
	std::error_code e;
	for (auto &d : fs::directory_iterator (join (tot, "examples"), e))
		if (d.is_directory () && file_exists ((d.path () / "config.h").string ()))
			starters [project_is_cpc (d.path ().string ()) ? 1 : 0].push_back (d.path ().filename ().string ());
	for (auto &v : starters) std::sort (v.begin (), v.end ());
	if (starters [0].empty () && starters [1].empty ()) { fl_alert ("%s", tr ("msg.no_starters")); return ""; }

	Fl_Double_Window win (520, 236, tr ("new.title"));
	win.set_modal ();
	Fl_Input name (150, 16, 250, 26, tr ("new.name"));
	name.value ("mygame");
	Fl_Input where (150, 52, 250, 26, tr ("new.where"));
	/* by the last game made or opened, unless that was one of TOTETE's
	   examples (they'd become starting games): then the home folder */
	std::string home = get_env ("HOME").empty () ? get_env ("USERPROFILE") : get_env ("HOME");
	std::string def = home;
	if (!settings ().recent.empty ()) {
		std::string up = fs::path (settings ().recent [0]).parent_path ().string ();
		if (fs::path (up) != fs::path (join (tot, "examples"))) def = up;
	}
	where.value (def.c_str ());
	Fl_Button browse (406, 52, 90, 26, tr ("settings.browse"));
	browse.callback ([] (Fl_Widget *, void *d) {
		Fl_Native_File_Chooser fc;
		fc.type (Fl_Native_File_Chooser::BROWSE_DIRECTORY);
		fc.title (tr ("settings.choose_folder"));
		if (fc.show () == 0) ((Fl_Input *) d)->value (fc.filename ());
	}, &where);
	Fl_Choice machine (150, 88, 250, 26, tr ("new.machine"));
	machine.add (tr ("new.zx"));
	machine.add (tr ("new.cpc"));
	machine.value (0);
	Fl_Choice start (150, 124, 250, 26, tr ("new.start"));
	/* the machine's starting games; "starter" (the smallest) first choice */
	auto fill = [] (Fl_Choice *st, int m) {
		st->clear ();
		for (auto &s : starters [m]) st->add (s.c_str ());
		st->value (0);
		for (size_t i = 0; i < starters [m].size (); i ++)
			if (starters [m][i] == "starter" || starters [m][i] == "starter-cpc") st->value ((int) i);
	};
	fill (&start, 0);
	machine.callback ([] (Fl_Widget *w, void *d) {
		auto st = (Fl_Choice *) d;
		int m = ((Fl_Choice *) w)->value ();
		st->clear ();
		for (auto &s : starters [m]) st->add (s.c_str ());
		st->value (0);
		for (size_t i = 0; i < starters [m].size (); i ++)
			if (starters [m][i] == "starter" || starters [m][i] == "starter-cpc") st->value ((int) i);
	}, &start);
	(void) fill;
	Fl_Box help (150, 154, 350, 30, tr ("new.help"));
	help.labelsize (12); help.align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	Fl_Return_Button ok (520 - 200, 236 - 40, 90, 28, tr ("button.ok"));
	Fl_Button cancel (520 - 100, 236 - 40, 90, 28, tr ("button.cancel"));
	int result = 0;
	ok.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 1; w->window ()->hide (); }, &result);
	cancel.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 0; w->window ()->hide (); }, &result);
	win.end ();
	if (Fl_Window *m = Fl::first_window ()) if (m != &win) win.position (m->x () + (m->w () - win.w ()) / 2, m->y () + (m->h () - win.h ()) / 3);
	win.show ();
	for (;;) {
		while (win.shown ()) Fl::wait ();
		if (!result) return "";
		std::string nm = name.value ();
		bool bad = nm.empty () || nm.find_first_of ("/\\:*?\"<>|") != std::string::npos;
		std::string dir = join (where.value (), nm);
		if (bad) fl_alert ("%s", tr ("msg.bad_name"));
		else if (fs::exists (dir) && !fs::is_empty (dir, e)) fl_alert ("%s", trf ("msg.exists", dir).c_str ());
		else {
			std::string err;
			if (start.value () < 0 || start.value () >= (int) starters [machine.value ()].size ()) { fl_alert ("%s", tr ("msg.no_starters")); return ""; }
			if (!create_project (dir, starters [machine.value ()][start.value ()], err)) {
				fl_alert ("%s", trf ("msg.copy_failed", err).c_str ());
				return "";
			}
			return dir;
		}
		result = 0;
		win.show ();
	}
}
