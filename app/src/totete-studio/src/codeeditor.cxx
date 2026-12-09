/*
 * TOTETE Studio - codeeditor.cxx
 */
#include "codeeditor.h"
#include "scriptpreview.h"
#include <filesystem>

static std::string fs_parent (const std::string &p) { return std::filesystem::path (p).parent_path ().string (); }
static std::string fs_name (const std::string &p) { return std::filesystem::path (p).filename ().string (); }
#include "symbols.h"
#include "theme.h"
#include "settings.h"
#include "i18n.h"
#include "files.h"
#include <FL/Fl.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Menu_Window.H>
#include <FL/Fl_Select_Browser.H>
#include <FL/Fl_Menu_Item.H>
#include <regex>
#include <cstring>
#include <algorithm>

std::function<void (const std::string &, int)> g_open_location;
std::function<void (int, const std::string &)> g_output;
std::function<void ()> g_output_clear;
std::map<std::string, std::set<int>> &build_errors () { static std::map<std::string, std::set<int>> m; return m; }

#define BAR_H 34

static bool idc (char c) { return isalnum ((unsigned char) c) || c == '_'; }

/* ====================================================================== */
/* Completion popup                                                        */
/* ====================================================================== */

class CompletionPopup : public Fl_Menu_Window {
public:
	Fl_Select_Browser *list;
	CodeText *ed;
	CompletionPopup (CodeText *e) : Fl_Menu_Window (260, 180), ed (e) {
		clear_border ();
		set_menu_window ();
		list = new Fl_Select_Browser (0, 0, 260, 180);
		list->textfont (editor_font ());
		list->callback ([] (Fl_Widget *, void *d) {
			if (Fl::event_clicks ()) ((CompletionPopup *) d)->accept ();
		}, this);
		end ();
	}
	void fill (const std::vector<std::string> &v) {
		list->clear ();
		for (auto &s : v) list->add (s.c_str ());
		list->value (1);
		list->textsize (settings ().font_size);
		list->textfont (editor_font ());
		list->color (theme ().text_bg, theme ().sel);
		list->textcolor (theme ().text_fg);
	}
	void accept () {
		int i = list->value ();
		if (i > 0) {
			std::string w = list->text (i), pre = ed->word_before_cursor ();
			if (w.size () > pre.size ()) ed->insert (w.substr (pre.size ()).c_str ());
		}
		hide ();
	}
	void move (int d) {
		int i = list->value () + d;
		if (i >= 1 && i <= list->size ()) { list->value (i); list->middleline (i); }
	}
};

static std::vector<std::string> candidates (const std::string &pre, HlLang lang) {
	std::vector<std::string> v = project_index ().complete (pre);
	for (const std::string &k : hl_keywords (lang))
		if (k.size () > pre.size () && k.compare (0, pre.size (), pre) == 0) v.push_back (k);
	std::sort (v.begin (), v.end ());
	v.erase (std::unique (v.begin (), v.end ()), v.end ());
	return v;
}

/* ====================================================================== */
/* The text                                                                */
/* ====================================================================== */

std::string CodeText::word_at (int pos, int *start) const {
	Fl_Text_Buffer *b = buffer ();
	int a = pos, e = pos, n = b->length ();
	while (a > 0 && idc (b->char_at (a - 1))) a --;
	while (e < n && idc (b->char_at (e))) e ++;
	if (start) *start = a;
	if (e <= a) return "";
	char *t = b->text_range (a, e);
	std::string s = t;
	free (t);
	return s;
}

std::string CodeText::word_before_cursor () const {
	Fl_Text_Buffer *b = buffer ();
	int e = insert_position (), a = e;
	while (a > 0 && idc (b->char_at (a - 1))) a --;
	char *t = b->text_range (a, e);
	std::string s = t;
	free (t);
	return s;
}

int CodeText::handle (int e) {
	int k = Fl::event_key (), st = Fl::event_state ();
	bool ctrl = (st & (FL_CTRL | FL_COMMAND)) != 0, shift = (st & FL_SHIFT) != 0;
	if (e == FL_KEYBOARD) {
		if (popup && popup->shown ()) {
			if (k == FL_Escape) { popup->hide (); return 1; }
			if (k == FL_Up) { popup->move (-1); return 1; }
			if (k == FL_Down) { popup->move (1); return 1; }
			if (k == FL_Page_Up) { popup->move (-8); return 1; }
			if (k == FL_Page_Down) { popup->move (8); return 1; }
			if (k == FL_Enter || k == FL_KP_Enter || k == FL_Tab) { popup->accept (); return 1; }
		}
		if (ctrl && k == ' ') { owner->complete (); return 1; }
		if (ctrl && k == 'f') { owner->show_find (false); return 1; }
		if (ctrl && k == 'h') { owner->show_find (true); return 1; }
		if (ctrl && k == 'g') { owner->ask_line (); return 1; }
		if (k == FL_F + 3) { owner->find (!shift); return 1; }
		if (k == FL_F + 12) { owner->go_to_definition (word_at (insert_position ())); return 1; }
		if (k == FL_Escape && owner->bar->visible ()) { owner->hide_find (); return 1; }
		if ((k == FL_Enter || k == FL_KP_Enter) && !ctrl) {
			/* the new line starts as indented as this one */
			Fl_Text_Buffer *b = buffer ();
			int ls = b->line_start (insert_position ()), i = ls;
			std::string ind;
			while (i < insert_position () && (b->char_at (i) == ' ' || b->char_at (i) == '\t')) ind += (char) b->char_at (i ++);
			if (buffer ()->selected ()) kf_delete (0, this);
			insert (("\n" + ind).c_str ());
			show_insert_position ();
			return 1;
		}
		int r = Fl_Text_Editor::handle (e);
		/* the popup follows what is typed */
		if (popup && popup->shown ()) {
			std::string pre = word_before_cursor ();
			std::vector<std::string> v = pre.empty () ? std::vector<std::string> () : candidates (pre, owner->lang);
			if (v.empty ()) popup->hide ();
			else popup->fill (v);
		}
		return r;
	}
	if (e == FL_PUSH && Fl::event_button () == FL_RIGHT_MOUSE) {
		take_focus ();
		int pos = xy_to_position (Fl::event_x (), Fl::event_y (), CURSOR_POS);
		if (!buffer ()->selected () || pos < buffer ()->primary_selection ()->start () || pos > buffer ()->primary_selection ()->end ())
			insert_position (pos);
		owner->context_menu ();
		return 1;
	}
	if (e == FL_PUSH && popup && popup->shown ()) popup->hide ();
	if (e == FL_UNFOCUS && popup && popup->shown () && !Fl::belowmouse ()) popup->hide ();
	return Fl_Text_Editor::handle (e);
}

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

CodeEditor::CodeEditor (int x, int y, int w, int h, const std::string &p) : Editor (x, y, w, h), path (p) {
	lang = hl_lang_for (p);
	buf = new Fl_Text_Buffer ();
	sbuf = new Fl_Text_Buffer ();
	buf->tab_distance (4);
	ed = new CodeText (x, y, w, h - BAR_H, this);
	ed->buffer (buf);
	ed->linenumber_width (52);
	ed->linenumber_align (FL_ALIGN_RIGHT);
	ed->highlight_data (sbuf, hl_table (), ST_COUNT, 'A', 0, 0);
	bar = new Fl_Group (x, y + h - BAR_H, w, BAR_H);
	in_find = new Fl_Input (0, 0, 10, 24);
	in_repl = new Fl_Input (0, 0, 10, 24);
	t_regex = new Fl_Toggle_Button (0, 0, 10, 24, ".*");
	t_case = new Fl_Toggle_Button (0, 0, 10, 24, "Aa");
	t_word = new Fl_Toggle_Button (0, 0, 10, 24, "W");
	b_prev = new Fl_Button (0, 0, 10, 24, "@<");
	b_next = new Fl_Button (0, 0, 10, 24, "@>");
	b_repl = new Fl_Button (0, 0, 10, 24);
	b_all = new Fl_Button (0, 0, 10, 24);
	b_proj = new Fl_Button (0, 0, 10, 24);
	b_info = new Fl_Box (0, 0, 10, 24);
	b_close = new Fl_Button (0, 0, 10, 24, "@1+");
	b_info->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	b_info->labelsize (12);
	bar->end ();
	bar->hide ();
	in_find->when (FL_WHEN_ENTER_KEY_ALWAYS);
	in_find->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->find (!(Fl::event_state () & FL_SHIFT)); }, this);
	in_repl->when (FL_WHEN_ENTER_KEY_ALWAYS);
	in_repl->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->replace_one (); }, this);
	b_next->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->find (true); }, this);
	b_prev->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->find (false); }, this);
	b_repl->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->replace_one (); }, this);
	b_all->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->replace_all (); }, this);
	b_proj->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->find_in_project (); }, this);
	b_close->callback ([] (Fl_Widget *, void *d) { ((CodeEditor *) d)->hide_find (); }, this);
	resizable (ed);
	end ();
	/* the script: the room beside it */
	{
		std::string g = fs_parent (p);
		if (fs_name (p) == "script.txt" && fs_name (g) == "gfx") {
			begin ();
			spv = new ScriptPreview (x + w - ScriptPreview::width_for (w), y, ScriptPreview::width_for (w), h - BAR_H, fs_parent (g));
			end ();
			spv->insert = [this] (const std::string &t) {
				ed->insert (t.c_str ());
				ed->take_focus ();
			};
			spv->pixels_here = [this] () {
				int pos = ed->insert_position ();
				char *l = buf->line_text (pos);
				std::string u = l ? l : "";
				free (l);
				for (char &c : u) c = (char) toupper ((unsigned char) c);
				return u.find ("WARP") != std::string::npos || u.find ("IN_X") != std::string::npos || u.find ("IN_Y") != std::string::npos;
			};
		}
	}
	ed->popup = new CompletionPopup (ed);
	relabel ();
	reload ();
	theme_changed ();
	errors_changed ();
}

CodeEditor::~CodeEditor () {
	Fl::remove_timeout (restyle_cb, this);
	if (hooked) buf->remove_modify_callback (modify_cb, this);
	ed->buffer (0);
	ed->highlight_data (0, 0, 0, 'A', 0, 0);
	delete ed->popup;
	delete buf;
	delete sbuf;
}

void CodeEditor::modify_cb (int pos, int ins, int del, int, const char *, void *data) {
	CodeEditor *c = (CodeEditor *) data;
	if (!ins && !del) return;
	/* keep the style buffer in step at once, the same edit with the style
	   of the text before it (the rest keeps its colours, so nothing
	   flashes); the colours are worked out again a moment later */
	if (del) c->sbuf->remove (pos, pos + del);
	if (ins) {
		char st = pos > 0 && pos <= c->sbuf->length () ? c->sbuf->byte_at (pos - 1) : (char) ST_PLAIN;
		if (st < 'A' || st >= 'A' + ST_COUNT) st = (char) ST_PLAIN;
		std::string s (ins, st);
		c->sbuf->insert (pos, s.c_str ());
	}
	int n = c->buf->length ();
	if (c->sbuf->length () != n) {
		std::string s (n, (char) ST_PLAIN);
		c->sbuf->text (s.c_str ());
	}
	Fl::remove_timeout (restyle_cb, c);
	Fl::add_timeout (0.12, restyle_cb, c);
	c->spv_line = -1;
	if (!c->modified) {
		c->modified = true;
		if (c->on_change) c->on_change (c);
	}
}

void CodeEditor::restyle_cb (void *d) { ((CodeEditor *) d)->restyle (); }

void CodeEditor::restyle () {
	int n = buf->length ();
	char *t = buf->text ();
	std::string s (n, (char) ST_PLAIN);
	hl_style (lang, t, n, &s [0]);
	/* the build's errors: their lines */
	for (int line : err_lines) {
		int a = buf->skip_lines (0, line - 1), e = buf->line_end (a);
		if (line <= 0 || a >= n) continue;
		for (int i = a; i < e; i ++) s [i] = ST_ERROR;
	}
	free (t);
	/* only what changed: the first and last styles that differ */
	char *old = sbuf->text ();
	int on = sbuf->length ();
	if (on != n) { sbuf->text (s.c_str ()); ed->redisplay_range (0, n); free (old); return; }
	int a = 0, b = n;
	while (a < n && old [a] == s [a]) a ++;
	while (b > a && old [b - 1] == s [b - 1]) b --;
	free (old);
	if (a < b) {
		sbuf->replace (a, b, s.substr (a, b - a).c_str ());
		ed->redisplay_range (a, b);
	}
}

void CodeEditor::reload () {
	std::string s;
	read_file (path, s);
	if (hooked && !modified) {          /* the same text (it saved it): keep the cursor */
		char *t = buf->text ();
		bool same = s == t;
		free (t);
		if (same) return;
	}
	if (hooked) buf->remove_modify_callback (modify_cb, this);
	buf->text (s.c_str ());
	buf->add_modify_callback (modify_cb, this);
	hooked = true;
	modified = false;
	restyle ();
	follow_cursor (true);
	if (on_change) on_change (this);
}

bool CodeEditor::save () {
	if (!modified) return true;
	char *t = buf->text ();
	bool ok = write_file (path, t);
	free (t);
	if (!ok) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	/* errors are stale once the file changes */
	build_errors ().erase (path);
	errors_changed ();
	if (on_change) on_change (this);
	if (g_file_changed) g_file_changed (path);     /* others that read it (sprites.txt...) */
	return true;
}

void CodeEditor::theme_changed () {
	const Theme &T = theme ();
	hl_table_update ();
	ed->color (T.text_bg, T.sel);
	ed->textcolor (T.text_fg);
	ed->cursor_color (T.text_fg);
	ed->linenumber_bgcolor (T.line_bg);
	ed->linenumber_fgcolor (T.out_dim);
	ed->textfont (editor_font ());
	ed->textsize (settings ().font_size);
	ed->linenumber_size (settings ().font_size - 2);
	ed->highlight_data (sbuf, hl_table (), ST_COUNT, 'A', 0, 0);
	for (Fl_Widget *w : { (Fl_Widget *) in_find, (Fl_Widget *) in_repl }) {
		w->color (T.text_bg, T.sel);
		((Fl_Input *) w)->textcolor (T.text_fg);
		((Fl_Input *) w)->cursor_color (T.text_fg);
	}
	redraw ();
}

void CodeEditor::relabel () {
	in_find->label (0);
	in_find->tooltip (tr ("find.find_tip"));
	in_repl->tooltip (tr ("find.replace_tip"));
	t_regex->tooltip (tr ("find.regex"));
	t_case->tooltip (tr ("find.case"));
	t_word->tooltip (tr ("find.word"));
	b_prev->tooltip (tr ("find.prev"));
	b_next->tooltip (tr ("find.next"));
	b_repl->label (tr ("find.replace"));
	b_all->label (tr ("find.replace_all"));
	b_proj->label (tr ("find.in_project"));
	b_close->tooltip (tr ("find.close"));
	layout_bar ();
}

void CodeEditor::layout_bar () {
	int X = bar->x () + 6, Y = bar->y () + 5, W = bar->w ();
	fl_font (FL_HELVETICA, 14);
	auto bw = [] (Fl_Widget *b) { return (int) fl_width (b->label () ? b->label () : "") + 20; };
	int fixed = 3 * 32 + 2 * 30 + bw (b_repl) + bw (b_all) + bw (b_proj) + 30 + 16 * 2 + 8 * 4;
	int room = W - fixed, info = room > 2 * 240 + 160 ? 160 : room > 2 * 140 + 100 ? 100 : 0;
	int iw = std::max (100, (room - info) / 2);
	in_find->resize (X, Y, iw, 24); X += iw + 4;
	t_regex->resize (X, Y, 30, 24); X += 32;
	t_case->resize (X, Y, 30, 24); X += 32;
	t_word->resize (X, Y, 30, 24); X += 32;
	b_prev->resize (X, Y, 28, 24); X += 30;
	b_next->resize (X, Y, 28, 24); X += 30 + 8;
	in_repl->resize (X, Y, iw, 24); X += iw + 4;
	b_repl->resize (X, Y, bw (b_repl), 24); X += bw (b_repl) + 4;
	b_all->resize (X, Y, bw (b_all), 24); X += bw (b_all) + 8;
	b_proj->resize (X, Y, bw (b_proj), 24); X += bw (b_proj) + 8;
	int left = bar->x () + W - 34 - X;
	b_info->resize (X, Y, std::max (0, left), 24);
	b_close->resize (bar->x () + W - 30, Y, 24, 24);
	bar->init_sizes ();
	bar->redraw ();
}

void CodeEditor::resize (int X, int Y, int W, int H) {
	Fl_Group::resize (X, Y, W, H);
	int bh = bar->visible () ? BAR_H : 0;
	int pw = spv ? ScriptPreview::width_for (W) : 0;
	ed->resize (X, Y, W - pw, H - bh);
	if (spv) spv->resize (X + W - pw, Y, pw, H - bh);
	bar->resize (X, Y + H - BAR_H, W, BAR_H);
	layout_bar ();
}

void CodeEditor::goto_line (int line) {
	int pos = buf->skip_lines (0, line - 1);
	ed->insert_position (pos);
	buf->select (pos, buf->line_end (pos));
	ed->scroll (line > 5 ? line - 5 : 1, 0);
	ed->take_focus ();
	follow_cursor ();
}

void CodeEditor::ask_line () {
	const char *s = fl_input ("%s", "", tr ("edit.goto_line"));
	if (s && atoi (s) > 0) goto_line (atoi (s));
}

void CodeEditor::errors_changed () {
	auto &m = build_errors ();
	auto it = m.find (path);
	err_lines = it == m.end () ? std::set<int> () : it->second;
	restyle ();
}

int CodeEditor::handle (int e) {
	int r = Editor::handle (e);
	if (spv && (e == FL_KEYBOARD || e == FL_SHORTCUT || e == FL_PUSH || e == FL_RELEASE || e == FL_DRAG)) follow_cursor ();
	return r;
}

/* the preview follows the cursor's line */
void CodeEditor::follow_cursor (bool force) {
	if (!spv) return;
	int line = buf->count_lines (0, ed->insert_position ()) + 1;
	if (!force && line == spv_line) return;
	spv_line = line;
	char *t = buf->text ();
	spv->follow (t, line);
	free (t);
}

void CodeEditor::gfx_changed () {
	if (spv) { spv->gfx_changed (); follow_cursor (true); }
}

void CodeEditor::test_preview_click (int cx, int cy, bool shift) {
	if (!spv || !spv->insert) return;
	bool pix = spv->pixels_here && spv->pixels_here ();
	if (shift) pix = !pix;
	char b [32];
	if (pix) snprintf (b, sizeof b, "%d, %d", cx * 8, cy * 8);
	else snprintf (b, sizeof b, "%d, %d", cx, cy);
	spv->insert (b);
}

/* ====================================================================== */
/* Completion, definitions, the context menu                               */
/* ====================================================================== */

void CodeEditor::complete () {
	std::string pre = ed->word_before_cursor ();
	if (pre.empty ()) return;
	std::vector<std::string> v = candidates (pre, lang);
	if (v.empty ()) { fl_beep (); return; }
	if (v.size () == 1) { ed->insert (v [0].substr (pre.size ()).c_str ()); return; }
	int X, Y;
	ed->position_to_xy (ed->insert_position (), &X, &Y);
	Fl_Window *top = ed->top_window ();
	int wx = 0, wy = 0;
	for (Fl_Widget *w = ed; w && w != top; w = w->parent ()) {}
	wx = top->x () + X; wy = top->y () + Y + settings ().font_size + 6;
	ed->popup->fill (v);
	ed->popup->resize (wx, wy, 280, std::min (200, (int) v.size () * (settings ().font_size + 4) + 6));
	ed->popup->list->resize (0, 0, ed->popup->w (), ed->popup->h ());
	ed->popup->show ();
	ed->take_focus ();
}

void CodeEditor::go_to_definition (const std::string &word) {
	if (word.empty ()) return;
	auto v = project_index ().find (word);
	if (v.empty ()) { show_find (false); show_info (trf ("edit.no_definition", word)); return; }
	if (v.size () == 1 || !g_output) { if (g_open_location) g_open_location (v [0]->file, v [0]->line); return; }
	/* several: listed in the output (double click one), the first opened */
	if (g_output_clear) g_output_clear ();
	g_output (4, trf ("edit.definitions", word));
	for (auto *s : v) g_output (0, s->file + ":" + std::to_string (s->line) + ": " + s->kind + " " + s->name);
	if (g_open_location) g_open_location (v [0]->file, v [0]->line);
}

void CodeEditor::context_menu () {
	std::string w = ed->word_at (ed->insert_position ());
	std::string gl = w.empty () ? "" : trf ("edit.go_definition", w);
	std::string fl = w.empty () ? "" : trf ("edit.find_project", w);
	Fl_Menu_Item items [] = {
		{ gl.empty () ? tr ("edit.go_definition_none") : gl.c_str (), 0, 0, 0, gl.empty () ? FL_MENU_INACTIVE : 0 },
		{ fl.empty () ? tr ("edit.find_project_none") : fl.c_str (), 0, 0, 0, (fl.empty () ? FL_MENU_INACTIVE : 0) | FL_MENU_DIVIDER },
		{ tr ("edit.cut"), FL_CTRL + 'x', 0, 0, 0 },
		{ tr ("edit.copy"), FL_CTRL + 'c', 0, 0, 0 },
		{ tr ("edit.paste"), FL_CTRL + 'v', 0, 0, FL_MENU_DIVIDER },
		{ tr ("edit.find"), FL_CTRL + 'f', 0, 0, 0 },
		{ tr ("edit.goto_line"), FL_CTRL + 'g', 0, 0, 0 },
		{ 0 }
	};
	const Fl_Menu_Item *m = items->popup (Fl::event_x (), Fl::event_y ());
	if (!m) return;
	int i = (int) (m - items);
	switch (i) {
	case 0: go_to_definition (w); break;
	case 1: show_find (false); in_find->value (w.c_str ()); t_word->value (1); t_regex->value (0); find_in_project (); break;
	case 2: Fl_Text_Editor::kf_cut (0, ed); break;
	case 3: Fl_Text_Editor::kf_copy (0, ed); break;
	case 4: Fl_Text_Editor::kf_paste (0, ed); break;
	case 5: show_find (false); break;
	case 6: ask_line (); break;
	}
}

/* ====================================================================== */
/* Find and replace                                                        */
/* ====================================================================== */

void CodeEditor::show_find (bool replace) {
	if (!bar->visible ()) {
		bar->show ();
		resize (x (), y (), w (), h ());
	}
	/* the selection (one line) is what to look for */
	if (buf->selected ()) {
		char *s = buf->selection_text ();
		if (s && !strchr (s, '\n') && *s) in_find->value (s);
		free (s);
	}
	show_info ("");
	Fl_Input *f = replace ? in_repl : in_find;
	f->take_focus ();
	f->insert_position (0, f->size ());
}

void CodeEditor::hide_find () {
	bar->hide ();
	resize (x (), y (), w (), h ());
	ed->take_focus ();
}

void CodeEditor::show_info (const std::string &s) {
	b_info->copy_label (s.c_str ());
	bar->redraw ();
}

bool CodeEditor::match_pattern (std::string &rx, bool &ok) const {
	std::string f = in_find->value ();
	ok = !f.empty ();
	if (!ok) return false;
	if (t_regex->value ()) rx = f;
	else {
		rx.clear ();
		for (char c : f) { if (strchr ("\\^$.|?*+()[]{}", c)) rx += '\\'; rx += c; }
	}
	if (t_word->value ()) rx = "\\b(?:" + rx + ")\\b";
	return true;
}

static bool make_regex (const std::string &rx, bool icase, std::regex &out, std::string &err) {
	try {
		auto fl = std::regex::ECMAScript | std::regex::multiline;
		if (icase) fl |= std::regex::icase;
		out = std::regex (rx, fl);
		return true;
	} catch (const std::regex_error &e) {
		err = e.what ();
		return false;
	}
}

bool CodeEditor::find (bool forward, bool quiet) {
	std::string rx, err;
	bool ok;
	if (!match_pattern (rx, ok)) { show_find (false); return false; }
	std::regex re;
	if (!make_regex (rx, !t_case->value (), re, err)) { show_info (trf ("find.bad_regex", err)); return false; }
	char *t = buf->text ();
	std::string s = t;
	free (t);
	int cur = ed->insert_position ();
	int a = -1, e = -1, count = 0;
	std::vector<std::pair<int, int>> all;
	for (std::sregex_iterator it (s.begin (), s.end (), re), end; it != end; ++ it) {
		if (it->length (0) == 0) continue;
		all.push_back ({ (int) it->position (0), (int) (it->position (0) + it->length (0)) });
	}
	count = (int) all.size ();
	if (!count) { show_info (tr ("find.none")); fl_beep (); return false; }
	if (forward) {
		for (auto &m : all) if (m.first >= cur && !(buf->selected () && m.first == buf->primary_selection ()->start () && m.second == cur)) { a = m.first; e = m.second; break; }
		if (a < 0) { a = all [0].first; e = all [0].second; }
	} else {
		int sel = buf->selected () ? buf->primary_selection ()->start () : cur;
		for (auto it = all.rbegin (); it != all.rend (); ++ it) if (it->first < sel) { a = it->first; e = it->second; break; }
		if (a < 0) { a = all.back ().first; e = all.back ().second; }
	}
	int idx = 0;
	for (int i = 0; i < count; i ++) if (all [i].first == a) idx = i + 1;
	buf->select (a, e);
	ed->insert_position (e);
	ed->show_insert_position ();
	if (!quiet) show_info (trf ("find.count", std::to_string (idx), std::to_string (count)));
	return true;
}

void CodeEditor::replace_one () {
	std::string rx, err;
	bool ok;
	if (!match_pattern (rx, ok)) return;
	std::regex re;
	if (!make_regex (rx, !t_case->value (), re, err)) { show_info (trf ("find.bad_regex", err)); return; }
	if (buf->selected ()) {
		char *s = buf->selection_text ();
		std::string sel = s;
		free (s);
		std::smatch m;
		if (std::regex_match (sel, m, re)) {
			std::string with = t_regex->value () ? m.format (in_repl->value ()) : std::string (in_repl->value ());
			int a = buf->primary_selection ()->start ();
			buf->replace_selection (with.c_str ());
			ed->insert_position (a + (int) with.size ());
		}
	}
	find (true);
}

void CodeEditor::replace_all () {
	std::string rx, err;
	bool ok;
	if (!match_pattern (rx, ok)) return;
	std::regex re;
	if (!make_regex (rx, !t_case->value (), re, err)) { show_info (trf ("find.bad_regex", err)); return; }
	char *t = buf->text ();
	std::string s = t;
	free (t);
	int n = (int) std::distance (std::sregex_iterator (s.begin (), s.end (), re), std::sregex_iterator ());
	if (!n) { show_info (tr ("find.none")); return; }
	std::string with = in_repl->value ();
	if (!t_regex->value ()) {               /* literal: a $ is a $ */
		std::string e;
		for (char c : with) { if (c == '$') e += '$'; e += c; }
		with = e;
	}
	std::string out = std::regex_replace (s, re, with);
	int pos = ed->insert_position ();
	buf->replace (0, buf->length (), out.c_str ());
	ed->insert_position (std::min (pos, buf->length ()));
	show_info (trf ("find.replaced", std::to_string (n)));
}

void CodeEditor::find_in_project () {
	std::string rx, err;
	bool ok;
	if (!match_pattern (rx, ok) || !g_output) return;
	std::regex re;
	if (!make_regex (rx, !t_case->value (), re, err)) { show_info (trf ("find.bad_regex", err)); return; }
	if (g_output_clear) g_output_clear ();
	g_output (4, trf ("find.searching", in_find->value ()));
	int n = 0, files = 0;
	for (const std::string &f : project_index ().files ()) {
		int line = 0;
		bool any = false;
		for (const std::string &l : read_lines (f)) {
			line ++;
			if (std::regex_search (l, re)) {
				std::string t = l;
				size_t a = t.find_first_not_of (" \t");
				g_output (0, f + ":" + std::to_string (line) + ": " + (a == std::string::npos ? "" : t.substr (a)));
				n ++;
				any = true;
			}
		}
		if (any) files ++;
	}
	g_output (n ? 3 : 1, trf ("find.found_in", std::to_string (n), std::to_string (files)));
	show_info (trf ("find.found_in", std::to_string (n), std::to_string (files)));
}

void CodeEditor::test_find (const std::string &rx, bool project) {
	show_find (false);
	in_find->value (rx.c_str ());
	t_regex->value (1);
	if (project) find_in_project (); else find (true);
}
