/*
 * TOTETE Studio - testdrive.cxx
 * --test "cmd;cmd;...": drives the window for automatic checks.
 *   open:TREE/PATH   select a tree entry (opens it)
 *   build            build (and wait for it: waitbuild)
 *   waitbuild        until the build ends
 *   lang:CODE  theme:dark|light
 *   wait:SECONDS     shot:FILE.png (the screen, with ImageMagick)
 *   newproj:DIR      a new game in DIR from examples/demo
 *   quit
 */
#include "mainwin.h"
#include "builder.h"
#include "settings.h"
#include "theme.h"
#include "i18n.h"
#include "newproject.h"
#include <FL/Fl.H>
#include <sstream>
#include <vector>
#include <cstdlib>

static std::vector<std::string> cmds;
static size_t pc;
static MainWindow *W;

static void step (void *) {
	while (pc < cmds.size ()) {
		std::string c = cmds [pc ++], a;
		size_t k = c.find (':');
		if (k != std::string::npos) { a = c.substr (k + 1); c = c.substr (0, k); }
		if (c == "open") W->test_open (a);
		else if (c == "build") W->build (false);
		else if (c == "waitbuild") { if (build_busy ()) { pc --; Fl::repeat_timeout (0.2, step); return; } }
		else if (c == "lang") { settings ().language = a; i18n_load (a); W->relabel (); }
		else if (c == "theme") { settings ().dark = a == "dark"; theme_apply (settings ().dark); W->theme_changed (); }
		else if (c == "wait") { Fl::add_timeout (atof (a.c_str ()), step); return; }
		else if (c == "shot") {
			Fl::flush ();
			std::string cmd = "import -window root \"" + a + "\"";
			if (system (cmd.c_str ())) {}
		}
		else if (c == "newproj") {
			std::string err;
			if (create_project (a, "demo", err)) { W->close_project (); W->open_project (a); }
			else printf ("newproj: %s\n", err.c_str ());
		}
		else if (c == "settings") Fl::add_timeout (0.01, [] (void *) { W->settings (); });
		else if (c == "newdialog") Fl::add_timeout (0.01, [] (void *) { W->new_project (); });
		else if (c == "closedialog") { if (Fl::modal ()) Fl::modal ()->hide (); }
		else if (c == "quit") { exit (0); }
	}
}

void test_drive (MainWindow *w, const std::string &script) {
	W = w;
	std::istringstream in (script);
	std::string s;
	while (std::getline (in, s, ';')) if (!s.empty ()) cmds.push_back (s);
	Fl::add_timeout (0.5, step);
}
