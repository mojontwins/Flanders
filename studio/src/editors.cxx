/*
 * TOTETE Studio - editors.cxx
 */
#include "editors.h"
#include "theme.h"
#include "i18n.h"
#include "files.h"
#include "settings.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/fl_ask.H>
#include <regex>
#include <cstring>

/* ====================================================================== */
/* Text                                                                    */
/* ====================================================================== */

TextEditor::TextEditor (int x, int y, int w, int h, const std::string &p) : Editor (x, y, w, h), path (p) {
	buf = new Fl_Text_Buffer ();
	ed = new Fl_Text_Editor (x, y, w, h);
	ed->buffer (buf);
	ed->linenumber_width (48);
	ed->linenumber_align (FL_ALIGN_RIGHT);
	resizable (ed);
	end ();
	reload ();
	theme_changed ();
}

TextEditor::~TextEditor () {
	buf->remove_modify_callback (modify_cb, this);
	ed->buffer (0);
	delete buf;
}

void TextEditor::modify_cb (int, int ins, int del, int, const char *, void *data) {
	TextEditor *t = (TextEditor *) data;
	if ((ins || del) && !t->modified) {
		t->modified = true;
		if (t->on_change) t->on_change (t);
	}
}

void TextEditor::reload () {
	std::string s;
	read_file (path, s);
	if (hooked) buf->remove_modify_callback (modify_cb, this);
	buf->text (s.c_str ());
	buf->add_modify_callback (modify_cb, this);
	hooked = true;
	modified = false;
	if (on_change) on_change (this);
}

bool TextEditor::save () {
	if (!modified) return true;
	char *t = buf->text ();
	bool ok = write_file (path, t);
	free (t);
	if (!ok) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	if (on_change) on_change (this);
	return true;
}

void TextEditor::theme_changed () {
	const Theme &T = theme ();
	ed->color (T.text_bg, T.sel);
	ed->textcolor (T.text_fg);
	ed->cursor_color (T.text_fg);
	ed->linenumber_bgcolor (T.line_bg);
	ed->linenumber_fgcolor (T.out_dim);
	ed->textfont (FL_COURIER);
	ed->textsize (settings ().font_size);
	ed->linenumber_size (settings ().font_size - 2);
	ed->redraw ();
}

void TextEditor::goto_line (int line) {
	int pos = buf->skip_lines (0, line - 1);
	ed->insert_position (pos);
	ed->scroll (line > 5 ? line - 5 : 1, 0);
	ed->take_focus ();
}

/* ====================================================================== */
/* Images (until the pixel editor of phase 7)                              */
/* ====================================================================== */

class ImageView::Canvas : public Fl_Widget {
public:
	Fl_Image *img = 0;
	int zoom = 2;
	Canvas (int x, int y) : Fl_Widget (x, y, 16, 16) {}
	~Canvas () { delete img; }
	void load (const std::string &path) {
		delete img;
		img = 0;
		Fl_PNG_Image png (path.c_str ());
		if (png.fail ()) { size (16, 16); return; }
		img = png.copy (png.w () * zoom, png.h () * zoom);
		size (img->w () + 2, img->h () + 2);
	}
	void draw () override {
		fl_color (theme ().canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		if (img) img->draw (x () + 1, y () + 1);
		/* the 8x8 grid */
		if (img) {
			fl_color (theme ().canvas_grid);
			for (int i = 0; i <= img->w (); i += 8 * zoom) fl_yxline (x () + 1 + i, y () + 1, y () + img->h ());
			for (int j = 0; j <= img->h (); j += 8 * zoom) fl_xyline (x () + 1, y () + 1 + j, x () + img->w ());
		}
	}
};

ImageView::ImageView (int x, int y, int w, int h, const std::string &p) : Editor (x, y, w, h), path (p) {
	Fl_Group *bar = new Fl_Group (x, y, w, 34);
	Fl_Button *o = new Fl_Button (x + 6, y + 4, 200, 26);
	o->callback ([] (Fl_Widget *, void *d) { open_with_system (((ImageView *) d)->path); }, this);
	Fl_Button *r = new Fl_Button (x + 212, y + 4, 120, 26);
	r->callback ([] (Fl_Widget *, void *d) { ((ImageView *) d)->reload (); }, this);
	Fl_Box *n = new Fl_Box (x + 340, y + 4, w - 346, 26);
	n->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	n->labelsize (12);
	bar->resizable (n);
	bar->end ();
	b_open = o; b_reload = r; note = n;
	Fl_Scroll *sc = new Fl_Scroll (x, y + 34, w, h - 34);
	canvas = new Canvas (x + 8, y + 42);
	sc->end ();
	resizable (sc);
	end ();
	relabel ();
	reload ();
}

void ImageView::reload () { canvas->load (path); canvas->parent ()->redraw (); }
void ImageView::theme_changed () { redraw (); }
void ImageView::relabel () {
	b_open->label (tr ("image.open_system"));
	b_reload->label (tr ("image.reload"));
	note->label (tr ("image.note"));
}

/* ====================================================================== */
/* Editors still to come                                                   */
/* ====================================================================== */

ComingSoon::ComingSoon (int x, int y, int w, int h, const std::string &k, int ph) : Editor (x, y, w, h), key (k), phase (ph) {
	Fl_Box *m = new Fl_Box (x + 20, y + 20, w - 40, 120);
	m->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	Fl_Button *b = new Fl_Button (x + 20, y + 150, 220, 28);
	b->callback ([] (Fl_Widget *, void *d) { ComingSoon *c = (ComingSoon *) d; if (c->open_text) c->open_text (); }, this);
	Fl_Box *rest = new Fl_Box (x, y + 190, w, h - 190);
	resizable (rest);
	end ();
	msg = m; btn = b;
	relabel ();
}

void ComingSoon::relabel () {
	static std::string text;
	text = trf ("soon.text", tr (key.c_str ()), std::to_string (phase));
	msg->copy_label (text.c_str ());
	btn->label (tr ("soon.edit_text"));
}

/* ====================================================================== */
/* Build output                                                            */
/* ====================================================================== */

static Fl_Text_Display::Style_Table_Entry styles [5];

OutputView::OutputView (int x, int y, int w, int h) : Fl_Text_Display (x, y, w, h) {
	text = new Fl_Text_Buffer ();
	style = new Fl_Text_Buffer ();
	buffer (text);
	theme_changed ();
}

void OutputView::theme_changed () {
	const Theme &T = theme ();
	Fl_Color c [5] = { T.out_info, T.out_warn, T.out_error, T.out_ok, T.out_dim };
	for (int i = 0; i < 5; i ++) {
		styles [i].color = c [i];
		styles [i].font = (i == 2 || i == 3) ? FL_COURIER_BOLD : FL_COURIER;
		styles [i].size = settings ().font_size - 1;
		styles [i].attr = 0;
	}
	highlight_data (style, styles, 5, 'A', 0, 0);
	color (T.text_bg, T.sel);
	textsize (settings ().font_size - 1);
	redraw ();
}

void OutputView::clear () { text->text (""); style->text (""); }

void OutputView::add (int kind, const std::string &line) {
	std::string l = line + "\n";
	text->append (l.c_str ());
	style->append (std::string (l.size (), (char) ('A' + kind)).c_str ());
	scroll (text->count_lines (0, text->length ()), 0);
}

/* "file:line:" or sccz80's "file" L:line */
static bool location (const std::string &l, std::string &file, int &line) {
	static const std::regex a ("\"([^\"]+)\" L:([0-9]+)");
	static const std::regex b ("^((?:[A-Za-z]:)?[^:]+):([0-9]+):");
	std::smatch m;
	if (std::regex_search (l, m, a) || std::regex_search (l, m, b)) {
		file = m [1]; line = std::stoi (m [2]);
		return true;
	}
	return false;
}

int OutputView::handle (int e) {
	if (e == FL_PUSH && Fl::event_clicks () && Fl::event_button () == FL_LEFT_MOUSE) {
		int pos = xy_to_position (Fl::event_x (), Fl::event_y ());
		char *l = text->line_text (pos);
		std::string s = l, file;
		free (l);
		int line;
		if (location (s, file, line) && on_open) {
			if (!file_exists (file)) file = join (base_dir, file);
			if (!file_exists (file)) file = join (join (base_dir, "gfx"), base_name (file));
			if (file_exists (file)) on_open (file, line);
		}
		return 1;
	}
	return Fl_Text_Display::handle (e);
}
