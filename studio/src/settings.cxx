/*
 * TOTETE Studio - settings.cxx
 */
#include "settings.h"
#include "i18n.h"
#include "files.h"
#include <FL/Fl.H>
#include <FL/Fl_Preferences.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Native_File_Chooser.H>

static Settings S;
Settings &settings () { return S; }

static Fl_Preferences &prefs () {
	static Fl_Preferences p (Fl_Preferences::USER_L, "mojontwins", "totete-studio");
	return p;
}

static std::string get (Fl_Preferences &p, const char *k, const std::string &d) {
	char buf [2048];
	p.get (k, buf, d.c_str (), sizeof buf);
	return buf;
}

void settings_load () {
	Fl_Preferences &p = prefs ();
	int v;
	S.language = get (p, "language", "en");
	p.get ("dark", v, 0); S.dark = v != 0;
	S.z88dk = get (p, "z88dk", "");
	S.totete_dir = get (p, "totete_dir", "");
	p.get ("font_size", S.font_size, 14);
	p.get ("win_x", S.win_x, -1); p.get ("win_y", S.win_y, -1);
	p.get ("win_w", S.win_w, 1100); p.get ("win_h", S.win_h, 720);
	S.recent.clear ();
	Fl_Preferences r (p, "recent");
	for (int i = 0; i < 8; i ++) {
		std::string d = get (r, std::to_string (i).c_str (), "");
		if (!d.empty ()) S.recent.push_back (d);
	}
}

void settings_save () {
	Fl_Preferences &p = prefs ();
	p.set ("language", S.language.c_str ());
	p.set ("dark", S.dark ? 1 : 0);
	p.set ("z88dk", S.z88dk.c_str ());
	p.set ("totete_dir", S.totete_dir.c_str ());
	p.set ("font_size", S.font_size);
	p.set ("win_x", S.win_x); p.set ("win_y", S.win_y);
	p.set ("win_w", S.win_w); p.set ("win_h", S.win_h);
	Fl_Preferences r (p, "recent");
	for (int i = 0; i < 8; i ++)
		r.set (std::to_string (i).c_str (), i < (int) S.recent.size () ? S.recent [i].c_str () : "");
	p.flush ();
}

void settings_add_recent (const std::string &dir) {
	auto &v = S.recent;
	for (size_t i = 0; i < v.size (); i ++) if (v [i] == dir) { v.erase (v.begin () + i); break; }
	v.insert (v.begin (), dir);
	if (v.size () > 8) v.resize (8);
	settings_save ();
}

std::string z88dk_setup () {
	std::string z = S.z88dk;
	if (z.empty ()) {
		/* a z88dk/ folder by the engine (the package), else the environment */
		std::string t = totete_dir ();
		if (!t.empty () && dir_exists (join (t, "z88dk/bin"))) z = join (t, "z88dk");
		else if (!get_env ("ZCCCFG").empty ()) return "environment";
		else return "";
	}
	if (!dir_exists (join (z, "bin")) || !dir_exists (join (z, "lib/config"))) return "";
#ifdef _WIN32
	const char *sep = ";";
#else
	const char *sep = ":";
#endif
	std::string path = get_env ("PATH"), bin = join (z, "bin");
	if (path.find (bin) == std::string::npos) set_env ("PATH", bin + sep + path);
	set_env ("ZCCCFG", join (z, "lib/config") + "/");
	set_env ("Z80_OZFILES", join (z, "lib") + "/");
	return z;
}

/* ====================================================================== */
/* The dialog                                                              */
/* ====================================================================== */

static void browse_cb (Fl_Widget *w, void *data) {
	Fl_Input *in = (Fl_Input *) data;
	Fl_Native_File_Chooser fc;
	fc.type (Fl_Native_File_Chooser::BROWSE_DIRECTORY);
	fc.title (tr ("settings.choose_folder"));
	if (in->value () [0]) fc.directory (in->value ());
	if (fc.show () == 0) in->value (fc.filename ());
}

bool settings_dialog () {
	Fl_Double_Window win (580, 290, tr ("settings.title"));
	win.set_modal ();
	int y = 16, lw = 160;
	Fl_Choice lang (lw, y, 200, 26, tr ("settings.language"));
	auto langs = i18n_languages ();
	for (size_t i = 0; i < langs.size (); i ++) {
		lang.add (langs [i].second.c_str ());
		if (langs [i].first == S.language) lang.value ((int) i);
	}
	y += 36;
	Fl_Choice theme (lw, y, 200, 26, tr ("settings.theme"));
	theme.add (tr ("settings.light"));
	theme.add (tr ("settings.dark"));
	theme.value (S.dark ? 1 : 0);
	y += 36;
	Fl_Spinner font (lw, y, 80, 26, tr ("settings.font_size"));
	font.range (8, 32); font.value (S.font_size);
	y += 36;
	Fl_Input z88 (lw, y, 260, 26, tr ("settings.z88dk"));
	z88.value (S.z88dk.c_str ());
	Fl_Button zb (lw + 266, y, 80, 26, tr ("settings.browse"));
	zb.callback (browse_cb, &z88);
	y += 30;
	Fl_Box zh (lw, y, 410, 20, tr ("settings.z88dk_help"));
	zh.labelsize (12); zh.align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	y += 28;
	Fl_Input tot (lw, y, 260, 26, tr ("settings.totete"));
	tot.value (S.totete_dir.c_str ());
	Fl_Button tb (lw + 266, y, 80, 26, tr ("settings.browse"));
	tb.callback (browse_cb, &tot);
	y += 30;
	Fl_Box th (lw, y, 410, 20, tr ("settings.totete_help"));
	th.labelsize (12); th.align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	Fl_Return_Button ok (580 - 200, 290 - 40, 90, 28, tr ("button.ok"));
	Fl_Button cancel (580 - 100, 290 - 40, 90, 28, tr ("button.cancel"));
	int result = 0;
	ok.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 1; w->window ()->hide (); }, &result);
	cancel.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 0; w->window ()->hide (); }, &result);
	win.end ();
	win.show ();
	while (win.shown ()) Fl::wait ();
	if (!result) return false;
	if (lang.value () >= 0) S.language = langs [lang.value ()].first;
	S.dark = theme.value () == 1;
	S.font_size = (int) font.value ();
	S.z88dk = z88.value ();
	S.totete_dir = tot.value ();
	settings_save ();
	return true;
}
