/*
 * TOTETE Studio - main.cxx
 * Make a game for the TOTETE engine: edit everything in it, build it,
 * run it. FLTK 1.4.
 *
 *   totete-studio [PROJECT_DIR]
 */
#include <FL/Fl.H>
#include "mainwin.h"
#include "settings.h"
#include "theme.h"
#include "i18n.h"
#include "files.h"
#include <string>

void test_drive (MainWindow *w, const std::string &script);

int main (int argc, char **argv) {
	Fl::lock ();                        /* the build thread wakes the window */
	settings_load ();
	i18n_load (settings ().language);
	theme_apply (settings ().dark);
	Fl::visual (FL_DOUBLE | FL_INDEX);
	Settings &s = settings ();
	MainWindow *w = new MainWindow (s.win_w, s.win_h);
	if (s.win_x >= 0) w->position (s.win_x, s.win_y);
	w->show ();
	std::string test;
	for (int i = 1; i + 1 < argc; i ++) if (std::string (argv [i]) == "--test") test = argv [i + 1];
	if (argc > 1 && argv [1][0] != '-') w->open_project (argv [1]);
	else if (!s.recent.empty () && file_exists (join (s.recent [0], "config.h"))) w->open_project (s.recent [0]);
	if (!test.empty ()) test_drive (w, test);
	return Fl::run ();
}
