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
	S.editor_font = get (p, "editor_font", "");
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
	p.set ("editor_font", S.editor_font.c_str ());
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

/* ====================================================================== */
/* Fonts                                                                   */
/* ====================================================================== */

static int nfonts = -1;
static std::vector<std::string> names;
static std::vector<int> ids;

static void load_fonts () {
	if (nfonts >= 0) return;
	nfonts = Fl::set_fonts (0);
	names.clear (); ids.clear ();
	names.push_back ("Courier (FLTK)"); ids.push_back (FL_COURIER);
	names.push_back ("Screen (FLTK)"); ids.push_back (FL_SCREEN);
	for (int i = FL_FREE_FONT; i < nfonts; i ++) {
		int attr = 0;
		const char *n = Fl::get_font_name ((Fl_Font) i, &attr);
		if (!n || attr) continue;
		bool dup = false;
		for (auto &x : names) if (x == n) dup = true;
		if (!dup) { names.push_back (n); ids.push_back (i); }
	}
}

const std::vector<std::string> &font_names () { load_fonts (); return names; }

int editor_font () {
	if (S.editor_font.empty () || S.editor_font == "Courier (FLTK)") return FL_COURIER;
	if (S.editor_font == "Screen (FLTK)") return FL_SCREEN;
	load_fonts ();
	for (size_t i = 0; i < names.size (); i ++) if (names [i] == S.editor_font) return ids [i];
	return FL_COURIER;
}

int editor_font_bold () {
	int f = editor_font ();
	if (f == FL_COURIER) return FL_COURIER_BOLD;
	if (f == FL_SCREEN) return FL_SCREEN_BOLD;
	/* the same family, bold, if there is one */
	load_fonts ();
	std::string want = S.editor_font;
	for (int i = FL_FREE_FONT; i < nfonts; i ++) {
		int attr = 0;
		const char *n = Fl::get_font_name ((Fl_Font) i, &attr);
		if (n && attr == FL_BOLD && want == n) return i;
	}
	return f;
}

std::string z88dk_setup () {
	/* the setting, else the package's env/z88dk, else the environment;
	   the tools make a config for that folder (TOTETE_Z88DK) */
	std::string z = S.z88dk;
	if (z.empty ()) {
		std::string t = totete_dir ();
		if (!t.empty () && dir_exists (join (t, "env/z88dk/bin"))) z = join (t, "env/z88dk");
		else if (!get_env ("ZCCCFG").empty ()) return "environment";
		else return "";
	}
	if (!dir_exists (join (z, "bin")) || !file_exists (join (z, "lib/config/zx.cfg"))) return "";
	set_env ("TOTETE_Z88DK", z);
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
	Fl_Double_Window win (580, 306, tr ("settings.title"));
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
	Fl_Choice face (lw, y, 260, 26, tr ("settings.font"));
	{
		const auto &fn = font_names ();
		for (size_t i = 0; i < fn.size (); i ++) {
			std::string l;
			for (char c : fn [i]) { if (c == '/' || c == '&' || c == '_' || c == '\\') l += '\\'; l += c; }
			face.add (l.c_str ());
			if (fn [i] == S.editor_font) face.value ((int) i);
		}
		if (face.value () < 0) face.value (0);
	}
	Fl_Spinner font (lw + 266, y, 70, 26);
	font.range (8, 32); font.value (S.font_size);
	font.tooltip (tr ("settings.font_size"));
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
	Fl_Return_Button ok (580 - 200, 306 - 40, 90, 28, tr ("button.ok"));
	Fl_Button cancel (580 - 100, 306 - 40, 90, 28, tr ("button.cancel"));
	int result = 0;
	ok.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 1; w->window ()->hide (); }, &result);
	cancel.callback ([] (Fl_Widget *w, void *r) { *(int *) r = 0; w->window ()->hide (); }, &result);
	win.end ();
	if (Fl_Window *m = Fl::first_window ()) if (m != &win) win.position (m->x () + (m->w () - win.w ()) / 2, m->y () + (m->h () - win.h ()) / 3);
	win.show ();
	while (win.shown ()) Fl::wait ();
	if (!result) return false;
	if (lang.value () >= 0) S.language = langs [lang.value ()].first;
	S.dark = theme.value () == 1;
	S.font_size = (int) font.value ();
	if (face.value () >= 0) S.editor_font = font_names () [face.value ()];
	S.z88dk = z88.value ();
	S.totete_dir = tot.value ();
	settings_save ();
	return true;
}
