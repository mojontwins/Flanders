/*
 * TOTETE Studio - helpwin.cxx
 */
#include "helpwin.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "settings.h"
#include <FL/Fl.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Help_View.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Box.H>
#include <FL/fl_ask.H>

static Fl_Double_Window *win;
static Fl_Help_View *view;
static Fl_Button *b_contents, *b_browser, *b_close;
static std::string loaded;              // file + language + theme it shows

std::string manual_path () {
	std::string d = join (totete_dir (), "docs");
	std::string p = join (d, "manual-" + settings ().language + ".html");
	if (!file_exists (p)) p = join (d, "manual-en.html");
	return file_exists (p) ? p : "";
}

static std::string hex (Fl_Color c) {
	unsigned char r, g, b;
	Fl::get_color (c, r, g, b);
	char s [8];
	snprintf (s, sizeof s, "#%02x%02x%02x", r, g, b);
	return s;
}

void show_manual (const std::string &section) {
	std::string path = manual_path ();
	if (path.empty ()) { fl_alert ("%s", tr ("help.missing")); return; }
	if (!win) {
		win = new Fl_Double_Window (760, 640);
		view = new Fl_Help_View (0, 0, 760, 600);
		Fl_Group *bar = new Fl_Group (0, 600, 760, 40);
		b_contents = new Fl_Button (8, 607, 120, 26);
		b_contents->callback ([] (Fl_Widget *, void *) { view->topline ("contents"); });
		b_browser = new Fl_Button (136, 607, 160, 26);
		b_browser->callback ([] (Fl_Widget *, void *) { open_with_system (manual_path ()); });
		Fl_Box *sp = new Fl_Box (300, 607, 330, 26);
		b_close = new Fl_Button (632, 607, 120, 26);
		b_close->callback ([] (Fl_Widget *, void *) { win->hide (); });
		bar->resizable (sp);
		bar->end ();
		win->resizable (view);
		win->end ();
		win->size_range (400, 300);
	}
	win->label (tr ("help.title"));
	b_contents->label (tr ("help.contents"));
	b_browser->label (tr ("help.browser"));
	b_close->label (tr ("button.close"));
	const Theme &T = theme ();
	std::string key = path + (settings ().dark ? ":d" : ":l");
	if (key != loaded) {
		std::string html;
		read_file (path, html);
		brand (html);
		std::string body = "<body bgcolor=\"" + hex (T.text_bg) + "\" text=\"" + hex (T.text_fg) +
		                   "\" link=\"" + hex (T.out_info) + "\">";
		size_t b = html.find ("<body>");
		if (b != std::string::npos) html.replace (b, 6, body);
		view->color (T.text_bg);
		view->textcolor (T.text_fg);
		view->textfont (FL_HELVETICA);
		view->textsize (settings ().font_size);
		view->value (html.c_str ());
		loaded = key;
	}
	view->topline (section.empty () ? "contents" : section.c_str ());
	win->show ();
}
