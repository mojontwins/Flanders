/*
 * TOTETE Studio - storyeditor.cxx
 */
#include "storyeditor.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "pixels.h"
#include "builder.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Menu_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_PNG_Image.H>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <set>

/* the words of a line; a "quoted text" is one word (quotes kept) */
static std::vector<std::string> st_words (const std::string &l) {
	std::vector<std::string> w;
	size_t i = 0, n = l.size ();
	while (i < n) {
		while (i < n && (l [i] == ' ' || l [i] == '\t')) i ++;
		if (i >= n || l [i] == '#') break;
		size_t j = i;
		if (l [i] == '"') { j = l.find ('"', i + 1); j = j == std::string::npos ? n : j + 1; }
		else while (j < n && l [j] != ' ' && l [j] != '\t') j ++;
		w.push_back (l.substr (i, j - i));
		i = j;
	}
	return w;
}

static std::string unq (const std::string &s) {
	if (s.size () >= 2 && s [0] == '"' && s.back () == '"') return s.substr (1, s.size () - 2);
	return s;
}

static int ival (const std::vector<std::string> &w, size_t i, int d = 0) {
	return i < w.size () ? atoi (w [i].c_str ()) : d;
}

static std::string trim (const std::string &s) {
	size_t a = s.find_first_not_of (" \t"), b = s.find_last_not_of (" \t\r");
	return a == std::string::npos ? "" : s.substr (a, b - a + 1);
}

/* the steps, for the Add menu and the help line */
static const char *step_tmpl [][2] = {
	{ "cls", "cls: the screen blank" },
	{ "text 10 0 7 \"TEXT\"", "text ROW COL ATTR \"...\": a text at once" },
	{ "type 10 0 7 \"TEXT\"", "type ROW COL ATTR \"...\": typed, a letter every 2 frames" },
	{ "centre 10 7 \"TEXT\"", "centre ROW ATTR \"...\": centred on its row" },
	{ "ctype 10 7 \"TEXT\"", "ctype ROW ATTR \"...\": centred and typed" },
	{ "wait 50", "wait N: N frames (50 a second)" },
	{ "key", "key: until a key is pressed" },
	{ "sound JUMP", "sound NAME: an effect of sound/sfx.txt" },
	{ "draw SCREEN", "draw SCREEN: one of the screens" },
	{ "move FIGURE 10 0 10 20 4", "move FIGURE R0 C0 R1 C1 D: a cell every D frames" },
	{ "stars 100", "stars N: N dots of random colours" },
	{ "flash 10 \"LINE ONE\" 11 \"LINE TWO\"", "flash ROW \"...\" ROW \"...\": the ink cycles until a key" },
	{ "lives 4 0 7", "lives ROW COL ATTR: the lives left" },
	{ "bylives 8 0 7 \"FEW\" \"SOME\" \"MANY\"", "bylives ROW COL ATTR \"0\" \"1\"...: the text of the lives left" },
	{ "stripes 2 167 0", "stripes STEP TILE1 TILE2: rows of 4 TILE1 on flashing papers, 4 TILE2" },
	{ "hud", "hud: the HUD again (hud.h)" },
	{ "border 0", "border N: the border colour" },
	{ "call STORY", "call STORY: another story, and back" },
	{ "flag 0 1", "flag N V: the script's flag N = V" },
};

/* ====================================================================== */
/* The picture                                                             */
/* ====================================================================== */

class StCanvas : public Fl_Widget {
	StoryEditor *ed;
	bool dragging = false;
public:
	int z;                              // 1 or 2 pixels a Spectrum pixel
	StCanvas (int x, int y, int zoom, StoryEditor *e) : Fl_Widget (x, y, 256 * zoom + 32, 192 * zoom + 32), ed (e), z (zoom) {}
	void draw () override {
		unsigned char br, bg, bb;
		zx_colour (ed->border & 7, br, bg, bb);
		fl_color (br, bg, bb);
		fl_rectf (x (), y (), w (), h ());
		static unsigned char px [512 * 384 * 3];
		int W = 256 * z;
		for (int cy = 0; cy < 24; cy ++)
			for (int cx = 0; cx < 32; cx ++) {
				int t = ed->scr.tile [cy][cx], a = ed->scr.attr [cy][cx];
				if (t < 0) { t = 0; a = 7; }
				unsigned char rgb [3];
				for (int yy = 0; yy < 8; yy ++)
					for (int xx = 0; xx < 8; xx ++) {
						ed->tileset.tile_px (t, xx, yy, a, rgb);
						for (int k = 0; k < z * z; k ++) {
							unsigned char *o = px + (((cy * 8 + yy) * z + k / z) * W + (cx * 8 + xx) * z + k % z) * 3;
							o [0] = rgb [0]; o [1] = rgb [1]; o [2] = rgb [2];
						}
					}
			}
		fl_draw_image (px, x () + 16, y () + 16, W, 192 * z, 3);
		if (ed->sel_x0 >= 0) {
			int x0 = std::min (ed->sel_x0, ed->sel_x1), x1 = std::max (ed->sel_x0, ed->sel_x1);
			int y0 = std::min (ed->sel_y0, ed->sel_y1), y1 = std::max (ed->sel_y0, ed->sel_y1);
			fl_color (FL_YELLOW);
			fl_rect (x () + 16 + x0 * 8 * z, y () + 16 + y0 * 8 * z, (x1 - x0 + 1) * 8 * z, (y1 - y0 + 1) * 8 * z);
		}
		if (ed->playing && ed->pl_key) {
			fl_color (FL_WHITE);
			fl_font (FL_HELVETICA, 11);
			fl_draw (tr ("story.click"), x () + 18, y () + h () - 3);
		}
	}
	int qx () const { return std::min (63, std::max (0, (Fl::event_x () - x () - 16) / (4 * z))); }
	int qy () const { return std::min (47, std::max (0, (Fl::event_y () - y () - 16) / (4 * z))); }
	int handle (int e) override {
		int cx = (Fl::event_x () - x () - 16) / (8 * z), cy = (Fl::event_y () - y () - 16) / (8 * z);
		if (Fl::event_x () < x () + 16 || Fl::event_y () < y () + 16) cx = cy = -1;
		bool in = cx >= 0 && cx < 32 && cy >= 0 && cy < 24;
		switch (e) {
		case FL_PUSH:
			if (ed->playing) { ed->pl_key = 0; return 1; }
			if (!in || ed->cur < 0 || ed->items [ed->cur].kind == 0) return 1;
			if (Fl::event_state (FL_CTRL) && ed->items [ed->cur].kind == 1) {
				ed->sel_x0 = ed->sel_x1 = cx; ed->sel_y0 = ed->sel_y1 = cy;
				dragging = true; redraw ();
				return 1;
			}
			if (Fl::event_button () != 3) ed->begin_stroke ();
			if (ed->blocks && ed->items [ed->cur].kind == 1) { ed->paint_block (qx (), qy (), Fl::event_button (), Fl::event_state (FL_SHIFT)); return 1; }
			ed->paint (cx, cy, Fl::event_button (), Fl::event_state (FL_SHIFT));
			return 1;
		case FL_DRAG:
			if (!in) return 1;
			if (dragging) { ed->sel_x1 = cx; ed->sel_y1 = cy; redraw (); return 1; }
			if (ed->cur >= 0 && ed->blocks && ed->items [ed->cur].kind == 1 && Fl::event_button () == 1)
				ed->paint_block (qx (), qy (), 1, Fl::event_state (FL_SHIFT));
			else if (ed->cur >= 0 && ed->items [ed->cur].kind != 0 && Fl::event_button () == 1)
				ed->paint (cx, cy, 1, Fl::event_state (FL_SHIFT));
			return 1;
		case FL_RELEASE:
			if (dragging) { dragging = false; ed->cut_figure (); }
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* the tiles, in the chosen colours */
class StPicker : public Fl_Widget {
	StoryEditor *ed;
public:
	StPicker (int x, int y, StoryEditor *e) : Fl_Widget (x, y, 16 * 17 + 1, 16 * 17 + 1), ed (e) {}
	void draw () override {
		fl_color (theme ().canvas_bg);
		fl_rectf (x (), y (), w (), h ());
		unsigned char px [16 * 16 * 3];
		for (int t = 0; t < 256; t ++) {
			for (int yy = 0; yy < 16; yy ++)
				for (int xx = 0; xx < 16; xx ++) ed->tileset.tile_px (t, xx / 2, yy / 2, ed->attr | 0, px + (yy * 16 + xx) * 3);
			fl_draw_image (px, x () + 1 + (t % 16) * 17, y () + 1 + (t / 16) * 17, 16, 16, 3);
		}
		fl_color (theme ().sel);
		fl_rect (x () + (ed->tile % 16) * 17, y () + (ed->tile / 16) * 17, 18, 18);
	}
	int handle (int e) override {
		if (e == FL_PUSH) {
			int t = ((Fl::event_y () - y ()) / 17) * 16 + (Fl::event_x () - x ()) / 17;
			if (t >= 0 && t < 256) { ed->tile = t; redraw (); }
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The file                                                                */
/* ====================================================================== */

StoryEditor::StoryEditor (int x, int y, int w, int h, const std::string &d) : Editor (x, y, w, h) {
	dir = d;
	path = join (dir, "gfx/stories.txt");
	tileset.load_tiles (join (dir, "gfx/tiles.png"));
	art_dir (join (dir, "gfx"));
	for (const std::string &l : read_lines (join (dir, "config.h"))) {
		config_define (l, "LIVES", lives);
	}
	int lw = 200, zoom = (w >= 200 + 544 + 300 && h >= 470) ? 2 : 1, cw = 256 * zoom + 32;
	list = new Fl_Hold_Browser (x + 6, y + 6, lw, h - 200);
	list->textfont (FL_COURIER);
	list->callback ([] (Fl_Widget *, void *p) { StoryEditor *e = (StoryEditor *) p; e->stop (); e->cur = e->list->value () - 1; e->step = -1; e->show_item (); }, this);
	int by = y + h - 188;
	b_new_story = new Fl_Button (x + 6, by, 98, 24);
	b_new_screen = new Fl_Button (x + 108, by, 98, 24);
	b_ren = new Fl_Button (x + 6, by + 28, 64, 24);
	b_del = new Fl_Button (x + 74, by + 28, 64, 24);
	b_up = new Fl_Button (x + 142, by + 28, 30, 24, "@8->");
	b_down = new Fl_Button (x + 176, by + 28, 30, 24, "@2->");
	b_new_story->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->add_item (0); }, this);
	b_new_screen->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->add_item (1); }, this);
	b_ren->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->rename_item (); }, this);
	b_del->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->delete_item (); }, this);
	b_up->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->move_item (-1); }, this);
	b_down->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->move_item (1); }, this);
	c_title = new Fl_Choice (x + 70, by + 60, 136, 24);
	c_won = new Fl_Choice (x + 70, by + 88, 136, 24);
	c_over = new Fl_Choice (x + 70, by + 116, 136, 24);
	for (Fl_Choice *c : { c_title, c_won, c_over })
		c->callback ([] (Fl_Widget *w, void *p) {
			StoryEditor *e = (StoryEditor *) p;
			Fl_Choice *c = (Fl_Choice *) w;
			std::string v = c->value () <= 0 ? "" : c->text ();
			(c == e->c_title ? e->d_title : c == e->c_won ? e->d_won : e->d_over) = v;
			e->changed ();
		}, this);
	b_check = new Fl_Button (x + 6, by + 148, lw, 26);
	b_check->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->check (); }, this);

	int cx = x + lw + 14;
	canvas = new StCanvas (cx, y + 6, zoom, this);

	int rx = cx + cw + 10, rw = std::max (230, w - (rx - x) - 6);
	steps = new Fl_Hold_Browser (rx, y + 6, rw, h - 180);
	steps->textfont (FL_COURIER);
	steps->callback ([] (Fl_Widget *, void *p) { StoryEditor *e = (StoryEditor *) p; e->stop (); e->step = e->steps->value () - 1; e->show_item (); }, this);
	int sy = y + h - 168;
	m_add = new Fl_Menu_Button (rx, sy, 90, 24);
	for (auto &t : step_tmpl) {
		std::string lab = t [0];
		lab = lab.substr (0, lab.find (' '));
		m_add->add (lab.c_str (), 0, 0, (void *) t [0]);
	}
	m_add->callback ([] (Fl_Widget *w, void *p) {
		Fl_Menu_Button *m = (Fl_Menu_Button *) w;
		const Fl_Menu_Item *it = m->mvalue ();
		if (it) ((StoryEditor *) p)->add_step ((const char *) it->user_data ());
	}, this);
	b_sdel = new Fl_Button (rx + 94, sy, 64, 24);
	b_sup = new Fl_Button (rx + 162, sy, 30, 24, "@8->");
	b_sdown = new Fl_Button (rx + 196, sy, 30, 24, "@2->");
	b_sdel->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->step_op (0); }, this);
	b_sup->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->step_op (1); }, this);
	b_sdown->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->step_op (2); }, this);
	in_step = new Fl_Input (rx, sy + 30, rw - 74, 24);
	b_enter = new Fl_Button (rx + rw - 70, sy + 30, 70, 24, "ENTER");
	b_enter->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->step_edited (); }, this);
	in_step->textfont (FL_COURIER);
	in_step->when (FL_WHEN_ENTER_KEY_ALWAYS);
	in_step->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->step_edited (); }, this);
	l_help = new Fl_Box (rx, sy + 56, rw, 40);
	l_help->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	l_help->labelsize (12);
	b_play = new Fl_Button (rx, sy + 100, 100, 28);
	b_play->callback ([] (Fl_Widget *, void *p) { StoryEditor *e = (StoryEditor *) p; if (e->playing) e->stop (); else e->play (); }, this);
	l_info = new Fl_Box (rx, y + h - 36, rw, 34);       /* what Check said; bad cells */
	l_info->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	l_info->labelsize (12);

	/* a screen: the tiles and colours (in the steps' place) */
	picker = new StPicker (rx, y + 6, this);
	static Fl_Menu_Item inks [] = {
		{ "0 black" }, { "1 blue" }, { "2 red" }, { "3 magenta" }, { "4 green" }, { "5 cyan" }, { "6 yellow" }, { "7 white" }, { 0 } };
	c_ink = new Fl_Choice (rx + 50, y + 290, 110, 24, "INK");
	c_paper = new Fl_Choice (rx + 50, y + 318, 110, 24, "PAPER");
	c_ink->menu (inks); c_paper->menu (inks);
	k_bright = new Fl_Check_Button (rx + 170, y + 290, 100, 24, "BRIGHT");
	k_flash = new Fl_Check_Button (rx + 170, y + 318, 100, 24, "FLASH");
	auto colcb = [] (Fl_Widget *, void *p) {
		StoryEditor *e = (StoryEditor *) p;
		e->attr = e->c_ink->value () + 8 * e->c_paper->value () + (e->k_bright->value () ? 64 : 0) + (e->k_flash->value () ? 128 : 0);
		e->picker->redraw ();
	};
	for (Fl_Widget *wd : { (Fl_Widget *) c_ink, (Fl_Widget *) c_paper, (Fl_Widget *) k_bright, (Fl_Widget *) k_flash }) wd->callback (colcb, this);
	b_png = new Fl_Button (rx, y + 350, 160, 26);
	b_png->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->import_png (); }, this);
	k_blocks = new Fl_Check_Button (rx + 170, y + 350, 120, 26);
	k_blocks->callback ([] (Fl_Widget *, void *p) {
		StoryEditor *e = (StoryEditor *) p;
		e->blocks = e->k_blocks->value () && e->blocks_ready ();
		e->k_blocks->value (e->blocks);
		e->show_item ();
	}, this);
	b_fsize = new Fl_Button (rx, y + 350, 130, 26);
	b_fsize->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->fig_size (); }, this);
	b_fown = new Fl_Button (rx + 136, y + 350, 130, 26);
	b_fown->callback ([] (Fl_Widget *, void *p) { ((StoryEditor *) p)->fig_own (); }, this);
	l_dir = new Fl_Box (rx, y + 382, rw, std::max (40, h - 382 - 40));
	l_dir->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	l_dir->labelsize (12);
	end ();
	resizable (nullptr);
	parse ();
	relabel ();
	fill_list ();
	show_item ();
}

StoryEditor::~StoryEditor () { Fl::remove_timeout (play_cb, this); }

void StoryEditor::parse () {
	head.clear (); items.clear ();
	d_title = d_won = d_over = "";
	std::vector<std::string> pending;
	int state = 0;                      // 1 in a block
	for (const std::string &l : read_lines (path)) {
		auto w = st_words (l);
		if (state) {
			if (!w.empty () && w [0] == "end") { state = 0; continue; }
			items.back ().lines.push_back (trim (l));
			continue;
		}
		if (w.empty ()) { if (items.empty ()) head.push_back (l); else if (!trim (l).empty ()) pending.push_back (l); continue; }
		if ((w [0] == "title" || w [0] == "won" || w [0] == "over") && w.size () == 2) {
			(w [0] == "title" ? d_title : w [0] == "won" ? d_won : d_over) = w [1];
			continue;
		}
		StItem it;
		it.header = trim (l);
		it.name = w.size () > 1 ? w [1] : "?";
		it.pre = pending; pending.clear ();
		if (w [0] == "story") { it.kind = 0; state = 1; }
		else if (w [0] == "screen") { it.kind = 1; state = 1; }
		else if (w [0] == "figure" && w.size () >= 3 && w [2] == "from") it.kind = 3;
		else if (w [0] == "figure") { it.kind = 2; state = 1; }
		else { head.push_back (l); continue; }
		items.push_back (it);
	}
	while (!head.empty () && trim (head.back ()).empty ()) head.pop_back ();
}

std::string StoryEditor::text () const {
	std::string s;
	for (auto &l : head) s += l + "\n";
	if (!head.empty ()) s += "\n";
	if (!d_title.empty ()) s += "title " + d_title + "\n";
	if (!d_won.empty ()) s += "won " + d_won + "\n";
	if (!d_over.empty ()) s += "over " + d_over + "\n";
	if (!d_title.empty () || !d_won.empty () || !d_over.empty ()) s += "\n";
	/* screens and figures before the stories that use them */
	for (int pass = 0; pass < 3; pass ++)
		for (auto &it : items) {
			int k = it.kind == 0 ? 2 : it.kind == 1 ? 0 : 1;
			if (k != pass) continue;
			for (auto &l : it.pre) s += l + "\n";
			s += it.header + "\n";
			if (it.kind == 3) { s += "\n"; continue; }
			for (auto &l : it.lines) s += "  " + l + "\n";
			s += "end\n\n";
		}
	return s;
}

bool StoryEditor::save () {
	if (!write_file (path, text ())) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	if (on_change) on_change (this);
	return true;
}

void StoryEditor::reload () {
	stop ();
	parse ();
	modified = false;
	cur = std::min (cur, (int) items.size () - 1);
	fill_list ();
	show_item ();
	if (on_change) on_change (this);
}

void StoryEditor::gfx_changed () {
	tileset.load_tiles (join (dir, "gfx/tiles.png"));
	refresh ();
	picker->redraw ();
}

void StoryEditor::changed () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
}

int StoryEditor::find (int kind, const std::string &name) const {
	for (size_t i = 0; i < items.size (); i ++)
		if ((kind < 0 || items [i].kind == kind || (kind == 2 && items [i].kind == 3)) && items [i].name == name) return (int) i;
	return -1;
}

void StoryEditor::relabel () {
	b_new_story->label (tr ("story.new_story"));
	b_new_screen->label (tr ("story.new_screen"));
	b_ren->label (tr ("story.rename"));
	b_del->label (tr ("story.delete"));
	c_title->label (tr ("story.title"));
	c_won->label (tr ("story.won"));
	c_over->label (tr ("story.over"));
	b_check->label (tr ("story.check"));
	m_add->label (tr ("story.add"));
	b_sdel->label (tr ("story.delete"));
	b_png->label (tr ("story.png"));
	k_blocks->label (tr ("story.blocks"));
	b_fsize->label (tr ("story.fig_size"));
	b_fown->label (tr ("story.fig_own"));
	l_dir->label (cur >= 0 && items [cur].kind >= 2 ? tr ("story.fig_help") : blocks ? tr ("story.blocks_help") : tr ("story.paint_help"));
	b_play->label (playing ? tr ("story.stop") : tr ("story.play"));
	redraw ();
}

void StoryEditor::theme_changed () { redraw (); }

void StoryEditor::fill_list () {
	list->clear ();
	static const char *mark [] = { "> ", "# ", "* ", "* " };
	for (auto &it : items) list->add ((mark [it.kind] + it.name).c_str ());
	if (cur >= 0 && cur < (int) items.size ()) list->value (cur + 1);
	for (Fl_Choice *c : { c_title, c_won, c_over }) {
		c->clear ();
		c->add (tr ("story.none"));
		for (auto &it : items) if (it.kind == 0) c->add (it.name.c_str ());
	}
	auto pick = [this] (Fl_Choice *c, const std::string &v) {
		c->value (0);
		for (int i = 1; i < c->size () - 1; i ++) if (c->text (i) && v == c->text (i)) c->value (i);
	};
	pick (c_title, d_title); pick (c_won, d_won); pick (c_over, d_over);
}

void StoryEditor::fill_steps () {
	steps->clear ();
	if (cur < 0) return;
	char b [16];
	int n = 1;
	for (auto &l : items [cur].lines) {
		snprintf (b, sizeof b, "%2d ", n ++);
		steps->add ((b + l).c_str ());
	}
	if (step >= 0 && step < steps->size ()) steps->value (step + 1);
}

void StoryEditor::show_item () {
	bool story = cur >= 0 && items [cur].kind == 0;
	bool screen = cur >= 0 && items [cur].kind == 1, fig = cur >= 0 && items [cur].kind >= 2;
	for (Fl_Widget *wd : { (Fl_Widget *) steps, (Fl_Widget *) m_add, (Fl_Widget *) b_sdel, (Fl_Widget *) b_sup, (Fl_Widget *) b_sdown,
	                       (Fl_Widget *) in_step, (Fl_Widget *) b_enter, (Fl_Widget *) l_help, (Fl_Widget *) b_play }) story ? wd->show () : wd->hide ();
	for (Fl_Widget *wd : { (Fl_Widget *) picker, (Fl_Widget *) c_ink, (Fl_Widget *) c_paper, (Fl_Widget *) k_bright,
	                       (Fl_Widget *) k_flash, (Fl_Widget *) l_dir }) screen || fig ? wd->show () : wd->hide ();
	screen ? b_png->show () : b_png->hide ();
	screen ? k_blocks->show () : k_blocks->hide ();
	if (screen && blocks) { picker->hide (); c_paper->hide (); }
	c_ink->label (screen && blocks ? tr ("story.colour") : "INK");
	fig ? b_fsize->show () : b_fsize->hide ();
	fig && items [cur].kind == 3 ? b_fown->show () : b_fown->hide ();
	l_dir->label (fig ? tr ("story.fig_help") : blocks ? tr ("story.blocks_help") : tr ("story.paint_help"));
	if (story) {
		fill_steps ();
		in_step->value (step >= 0 && step < (int) items [cur].lines.size () ? items [cur].lines [step].c_str () : "");
		l_help->copy_label ("");
		if (step >= 0 && step < (int) items [cur].lines.size ()) {
			auto w = st_words (items [cur].lines [step]);
			for (auto &t : step_tmpl) {
				std::string k = t [0];
				if (!w.empty () && k.substr (0, k.find (' ')) == w [0]) l_help->copy_label (t [1]);
			}
		}
	}
	if (screen || fig) {
		c_ink->value (attr & 7); c_paper->value ((attr >> 3) & 7);
		k_bright->value ((attr & 64) ? 1 : 0); k_flash->value ((attr & 128) ? 1 : 0);
	}
	sel_x0 = -1;
	refresh ();
	redraw ();
}

void StoryEditor::select (const std::string &name) {
	int i = find (-1, name);
	if (i < 0) return;
	cur = i; step = -1;
	fill_list ();
	show_item ();
}

/* ====================================================================== */
/* Running the steps (as engine/story.h does)                              */
/* ====================================================================== */

void StoryEditor::put_text (int r, int c, int a, const std::string &s, int n) {
	if (n < 0) n = (int) s.size ();
	for (int i = 0; i < n && i < (int) s.size (); i ++) {
		unsigned char ch = s [i];
		if (c > 31) { c = 0; r ++; }
		if (r > 23) return;
		scr.tile [r][c] = (ch >= 32 && ch < 128) ? ch - 32 : 0;
		scr.attr [r][c] = a;
		c ++;
	}
}

void StoryEditor::png_cells (const std::string &file, StCells &c, bool *bad) {
	Fl_PNG_Image img (join (join (dir, "gfx"), file).c_str ());
	if (img.fail () || img.w () != 256 || img.h () != 192) { if (bad) *bad = true; return; }
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int dep = img.d (), ld = img.ld () ? img.ld () : 256 * dep;
	for (int cy = 0; cy < 24; cy ++)
		for (int cx = 0; cx < 32; cx ++) {
			int q [8][8], cnt [8] = {0}, br = 0;
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) {
					const unsigned char *p = d + (cy * 8 + y) * ld + (cx * 8 + x) * dep;
					int r = p [0], g = dep >= 3 ? p [1] : p [0], b = dep >= 3 ? p [2] : p [0];
					int best = 0, bd = 1 << 30;
					for (int i = 0; i < 16; i ++) {
						unsigned char zr, zg, zb;
						zx_colour (i, zr, zg, zb);
						if (i < 8) { zr = zr ? 205 : 0; zg = zg ? 205 : 0; zb = zb ? 205 : 0; }
						int dd = (r - zr) * (r - zr) + (g - zg) * (g - zg) + (b - zb) * (b - zb);
						if (dd < bd) { bd = dd; best = i; }
					}
					if ((best & 7) && best >= 8) br = 1;
					q [y][x] = best & 7; cnt [best & 7] ++;
				}
			int a = -1, b = -1;
			for (int i = 0; i < 8; i ++) if (cnt [i] && (a < 0 || cnt [i] > cnt [a])) a = i;
			for (int i = 0; i < 8; i ++) if (cnt [i] && i != a && (b < 0 || cnt [i] > cnt [b])) b = i;
			if (b < 0) { if (a) { c.tile [cy][cx] = 0; c.attr [cy][cx] = a * 8 + 64 * br; } continue; }
			int found = -1, ink = 0, pap = 0;
			for (int t = 0; t < 256 && found < 0; t ++)
				for (int k = 0; k < 2 && found < 0; k ++) {
					int in = k ? b : a, pa = k ? a : b;
					bool ok = true;
					for (int y = 0; y < 8 && ok; y ++)
						for (int x = 0; x < 8 && ok; x ++) {
							bool on = tileset.tile_row (t, y) & (128 >> x);
							bool want = q [y][x] != pa;
							if (on != want) ok = false;
						}
					if (ok) { found = t; ink = in; pap = pa; }
				}
			if (found < 0) { if (bad) *bad = true; c.tile [cy][cx] = 0; c.attr [cy][cx] = 2 * 8 + 64; continue; }   // (red: no tile)
			c.tile [cy][cx] = found; c.attr [cy][cx] = ink + 8 * pap + 64 * br;
		}
}

void StoryEditor::screen_cells (const std::string &name, StCells &c, bool *bad) {
	int i = find (1, name);
	if (i < 0) return;
	for (auto &l : items [i].lines) {
		auto w = st_words (l);
		if (w.empty ()) continue;
		if (w [0] == "png" && w.size () == 2) png_cells (w [1], c, bad);
		else if (w [0] == "char" && w.size () == 5) {
			int x = ival (w, 1) & 31, y = std::min (23, ival (w, 2));
			c.tile [y][x] = ival (w, 3) & 255; c.attr [y][x] = ival (w, 4) & 255;
		} else if (w [0] == "rect" && w.size () == 7) {
			for (int y = ival (w, 2); y <= ival (w, 6) && y < 24; y ++)
				for (int x = ival (w, 1); x <= ival (w, 5) && x < 32; x ++) { c.tile [y][x] = ival (w, 3) & 255; c.attr [y][x] = ival (w, 4) & 255; }
		} else if (w [0] == "strip" && w.size () >= 5) {
			int x = ival (w, 1), y = std::min (23, ival (w, 2));
			for (size_t k = 4; k < w.size () && x < 32; k ++, x ++) { c.tile [y][x] = ival (w, k) & 255; c.attr [y][x] = ival (w, 3) & 255; }
		} else if (w [0] == "art" && w.size () == 4) {      /* a piece of block art (gfx/art) */
			const ArtPiece *a = art_get (w [1]);
			int x0 = ival (w, 2), y0 = ival (w, 3);
			if (!a) { if (bad) *bad = true; continue; }
			for (int y = 0; y < a->h && y0 + y < 24; y ++)
				for (int x = 0; x < a->w && x0 + x < 32; x ++) {
					int v = a->cells [y * a->w + x];
					if (v < 0) continue;
					c.tile [y0 + y][x0 + x] = 152 + (v & 15); c.attr [y0 + y][x0 + x] = ArtPiece::attr_of (v);
				}
		}
	}
}

void StoryEditor::figure_cells (const std::string &name, int &w, int &h, std::vector<int> &t, std::vector<int> &a) {
	w = h = 0; t.clear (); a.clear ();
	int i = find (2, name);
	if (i < 0) return;
	auto hw = st_words (items [i].header);
	if (items [i].kind == 3 && hw.size () == 8) {
		StCells c;
		c.clear ();
		screen_cells (hw [3], c);
		int x0 = atoi (hw [4].c_str ()), y0 = atoi (hw [5].c_str ());
		w = atoi (hw [6].c_str ()); h = atoi (hw [7].c_str ());
		for (int y = 0; y < h; y ++)
			for (int x = 0; x < w; x ++) {
				int tt = (y0 + y < 24 && x0 + x < 32) ? c.tile [y0 + y][x0 + x] : -1;
				t.push_back (tt < 0 ? 0 : tt); a.push_back (tt < 0 ? 7 : c.attr [y0 + y][x0 + x]);
			}
		return;
	}
	if (hw.size () < 4) return;
	w = atoi (hw [2].c_str ()); h = atoi (hw [3].c_str ());
	for (auto &l : items [i].lines)
		for (auto &cell : st_words (l)) {
			size_t s = cell.find ('/');
			t.push_back (atoi (cell.c_str ()));
			a.push_back (s == std::string::npos ? 7 : atoi (cell.c_str () + s + 1));
		}
	t.resize (w * h, 0); a.resize (w * h, 7);
}

/* a step at once (as it looks when done) */
void StoryEditor::exec (const std::string &line, int depth, bool instant) {
	auto w = st_words (line);
	if (w.empty ()) return;
	const std::string &c = w [0];
	if (c == "cls") { scr.clear (); return; }
	if ((c == "text" || c == "type") && w.size () == 5) { put_text (ival (w, 1), ival (w, 2), ival (w, 3), unq (w [4])); return; }
	if ((c == "centre" || c == "ctype") && w.size () == 4) {
		std::string s = unq (w [3]);
		put_text (ival (w, 1), s.size () >= 32 ? 0 : 16 - (int) s.size () / 2, ival (w, 2), s);
		return;
	}
	if (c == "draw" && w.size () == 2) {
		StCells s;
		s.clear ();
		screen_cells (w [1], s);
		for (int y = 0; y < 24; y ++) for (int x = 0; x < 32; x ++)
			if (s.tile [y][x] >= 0) { scr.tile [y][x] = s.tile [y][x]; scr.attr [y][x] = s.attr [y][x]; }
		return;
	}
	if (c == "move" && w.size () == 7) {
		int fw, fh;
		std::vector<int> t, a;
		figure_cells (w [1], fw, fh, t, a);
		int r = instant ? ival (w, 4) : pl_mr, col = instant ? ival (w, 5) : pl_mc;
		for (int y = 0; y < fh; y ++)
			for (int x = 0; x < fw; x ++)
				if (r + y < 24 && col + x < 32) { scr.tile [r + y][col + x] = t [y * fw + x]; scr.attr [r + y][col + x] = a [y * fw + x]; }
		return;
	}
	if (c == "stars" && w.size () == 2) {
		unsigned s = 12345;
		for (int i = 0; i < ival (w, 1); i ++) {
			s = s * 1103515245 + 12345; int x = (s >> 16) & 31;
			s = s * 1103515245 + 12345; int y = ((s >> 16) & 15) + ((s >> 20) & 7);
			s = s * 1103515245 + 12345;
			if (y < 24) { scr.tile [y][x] = 14; scr.attr [y][x] = 0x40 | ((s >> 16) & 7); }
		}
		return;
	}
	if (c == "flash" && w.size () == 5) {
		std::string a = unq (w [2]), b = unq (w [4]);
		put_text (ival (w, 1), 16 - (int) a.size () / 2, 0x46, a);
		put_text (ival (w, 3), 16 - (int) b.size () / 2, 0x46, b);
		return;
	}
	if (c == "lives" && w.size () == 4) {
		char b [8];
		snprintf (b, sizeof b, "%02d", lives % 100);
		put_text (ival (w, 1), ival (w, 2), ival (w, 3), b);
		return;
	}
	if (c == "bylives" && w.size () >= 5) {
		int k = std::min ((int) w.size () - 5, lives);
		put_text (ival (w, 1), ival (w, 2), ival (w, 3), unq (w [4 + k]));
		return;
	}
	if (c == "stripes" && w.size () == 4) {
		int step = std::max (1, ival (w, 1)), t1 = ival (w, 2), t2 = ival (w, 3);
		unsigned s = 777;
		for (int y = 0; y < 22; y += step)
			for (int x = 0; x < 32; x += 8) {
				s = s * 1103515245 + 12345;
				int pa = ((s >> 16) % 6) * 8;
				for (int k = 0; k < 4; k ++) { scr.tile [y][x + k] = t1; scr.attr [y][x + k] = pa; }
				for (int k = 4; k < 8; k ++) { scr.tile [y][x + k] = t2; scr.attr [y][x + k] = t2 ? pa : 0; }
			}
		return;
	}
	if (c == "hud") { put_text (23, 0, 0x05, "(HUD)"); return; }
	if (c == "border" && w.size () == 2) { border = ival (w, 1) & 7; return; }
	if (c == "call" && w.size () == 2 && depth < 8) {
		int i = find (0, w [1]);
		if (i >= 0) run_steps (i, (int) items [i].lines.size () - 1, depth + 1);
		return;
	}
}

void StoryEditor::run_steps (int item, int upto, int depth) {
	for (int i = 0; i <= upto && i < (int) items [item].lines.size (); i ++) exec (items [item].lines [i], depth, true);
}

void StoryEditor::refresh () {
	scr.clear ();
	border = 0;
	char info [256] = "";
	if (cur >= 0 && items [cur].kind == 0) {
		run_steps (cur, step < 0 ? (int) items [cur].lines.size () - 1 : step, 0);
	} else if (cur >= 0 && items [cur].kind == 1) {
		bool bad = false;
		screen_cells (items [cur].name, scr, &bad);
		if (bad) snprintf (info, sizeof info, "%s", tr ("story.bad_cells"));
	} else if (cur >= 0) {
		int fw, fh;
		std::vector<int> t, a;
		figure_cells (items [cur].name, fw, fh, t, a);
		for (int y = 0; y < fh && y < 24; y ++)
			for (int x = 0; x < fw && x < 32; x ++) { scr.tile [2 + y][2 + x] = t [y * fw + x]; scr.attr [2 + y][2 + x] = a [y * fw + x]; }
	}
	if (info [0] || l_info->label () == nullptr || !playing) l_info->copy_label (info);
	canvas->redraw ();
}

/* ====================================================================== */
/* Editing                                                                 */
/* ====================================================================== */

static bool good_name (const std::string &n) {
	if (n.empty () || n.size () > 30) return false;
	for (char c : n) if (!isalnum ((unsigned char) c) && c != '_') return false;
	return true;
}

void StoryEditor::add_item (int kind) {
	const char *n = fl_input ("%s", "", tr ("story.ask_name"));
	if (!n) return;
	std::string name = n;
	if (!good_name (name)) { fl_alert ("%s", tr ("story.bad_name")); return; }
	if (find (-1, name) >= 0) { fl_alert ("%s", trf ("story.taken", name).c_str ()); return; }
	StItem it;
	it.kind = kind;
	it.name = name;
	it.header = (kind == 0 ? "story " : "screen ") + name;
	if (kind == 0) it.lines = { "cls", "centre 10 7 \"" + name + "\"", "key" };
	items.push_back (it);
	cur = (int) items.size () - 1; step = -1;
	changed (); fill_list (); show_item ();
}

void StoryEditor::rename_item () {
	if (cur < 0) return;
	const char *n = fl_input ("%s", items [cur].name.c_str (), tr ("story.ask_name"));
	if (!n || items [cur].name == n) return;
	std::string name = n, old = items [cur].name;
	if (!good_name (name)) { fl_alert ("%s", tr ("story.bad_name")); return; }
	if (find (-1, name) >= 0) { fl_alert ("%s", trf ("story.taken", name).c_str ()); return; }
	items [cur].name = name;
	auto hw = st_words (items [cur].header);
	if (hw.size () >= 2) { hw [1] = name; std::string h; for (auto &s : hw) h += (h.empty () ? "" : " ") + s; items [cur].header = h; }
	/* the steps and directives that name it */
	for (auto &it : items) {
		for (auto &l : it.lines) {
			auto w = st_words (l);
			if (w.size () >= 2 && w [1] == old && (w [0] == "draw" || w [0] == "move" || w [0] == "call")) {
				w [1] = name; std::string nl; for (auto &s : w) nl += (nl.empty () ? "" : " ") + s; l = nl;
			}
		}
		if (it.kind == 3) {
			auto w = st_words (it.header);
			if (w.size () == 8 && w [3] == old) { w [3] = name; std::string h; for (auto &s : w) h += (h.empty () ? "" : " ") + s; it.header = h; }
		}
	}
	for (std::string *d : { &d_title, &d_won, &d_over }) if (*d == old) *d = name;
	changed (); fill_list (); show_item ();
}

void StoryEditor::delete_item () {
	if (cur < 0) return;
	if (fl_choice ("%s", tr ("button.cancel"), tr ("story.delete"), 0, trf ("story.ask_delete", items [cur].name).c_str ()) != 1) return;
	for (std::string *d : { &d_title, &d_won, &d_over }) if (*d == items [cur].name) d->clear ();
	items.erase (items.begin () + cur);
	cur = std::min (cur, (int) items.size () - 1); step = -1;
	changed (); fill_list (); show_item ();
}

void StoryEditor::move_item (int d) {
	int j = cur + d;
	if (cur < 0 || j < 0 || j >= (int) items.size ()) return;
	std::swap (items [cur], items [j]);
	cur = j;
	changed (); fill_list ();
}

void StoryEditor::add_step (const char *tmpl) {
	if (cur < 0 || items [cur].kind != 0 || !tmpl) return;
	push_undo (cur);
	auto &ls = items [cur].lines;
	int at = step < 0 ? (int) ls.size () : step + 1;
	ls.insert (ls.begin () + at, tmpl);
	step = at;
	changed (); show_item ();
	Fl::focus (in_step);
}

void StoryEditor::step_op (int op) {
	if (cur < 0 || items [cur].kind != 0 || step < 0 || step >= (int) items [cur].lines.size ()) return;
	auto &ls = items [cur].lines;
	if (op != 0 && (step + (op == 1 ? -1 : 1) < 0 || step + (op == 1 ? -1 : 1) >= (int) ls.size ())) return;
	push_undo (cur);
	if (op == 0) { ls.erase (ls.begin () + step); step = std::min (step, (int) ls.size () - 1); }
	else {
		int j = step + (op == 1 ? -1 : 1);
		if (j < 0 || j >= (int) ls.size ()) return;
		std::swap (ls [step], ls [j]);
		step = j;
	}
	changed (); show_item ();
}

void StoryEditor::step_edited () {
	if (cur < 0 || items [cur].kind != 0 || step < 0 || step >= (int) items [cur].lines.size ()) return;
	std::string v = trim (in_step->value ());
	if (v == items [cur].lines [step]) return;
	push_undo (cur);
	items [cur].lines [step] = v;
	changed (); show_item ();
}

/* the cells of the screen -> its lines: a strip for each stretch of one colour */
void StoryEditor::store_screen () {
	if (cur >= 0 && items [cur].kind == 1) store_cells (cur, scr);
}

void StoryEditor::store_cells (int item, const StCells &scr) {
	if (item < 0 || items [item].kind != 1) return;
	std::vector<std::string> ls;
	for (int y = 0; y < 24; y ++) {
		int x = 0;
		while (x < 32) {
			if (scr.tile [y][x] < 0) { x ++; continue; }
			int a = scr.attr [y][x];
			std::string l = "strip " + std::to_string (x) + " " + std::to_string (y) + " " + std::to_string (a);
			while (x < 32 && scr.tile [y][x] >= 0 && scr.attr [y][x] == a) l += " " + std::to_string (scr.tile [y][x ++]);
			ls.push_back (l);
		}
	}
	items [item].lines = ls;
	changed ();
}

void StoryEditor::paint (int cx, int cy, int button, bool shift) {
	if (cur < 0 || items [cur].kind == 0) return;
	if (button == 3) {                  // take the cell
		if (scr.tile [cy][cx] >= 0) { tile = scr.tile [cy][cx]; attr = scr.attr [cy][cx]; show_item (); picker->redraw (); }
		return;
	}
	if (items [cur].kind >= 2) {        // a figure, drawn at 2, 2
		int fw, fh, fx = cx - 2, fy = cy - 2;
		std::vector<int> t, a;
		figure_cells (items [cur].name, fw, fh, t, a);
		if (fx < 0 || fy < 0 || fx >= fw || fy >= fh) return;
		auto hw = st_words (items [cur].header);
		if (items [cur].kind == 3) {    // cut from a screen: paint the screen
			if (hw.size () != 8) return;
			int src = find (1, hw [3]);
			int x = atoi (hw [4].c_str ()) + fx, y = atoi (hw [5].c_str ()) + fy;
			if (src < 0 || x >= 32 || y >= 24) return;
			StCells c;
			c.clear ();
			screen_cells (hw [3], c);
			if (shift) c.tile [y][x] = -1;
			else { c.tile [y][x] = tile; c.attr [y][x] = attr; }
			store_cells (src, c);
		} else {
			t [fy * fw + fx] = shift ? 0 : tile; a [fy * fw + fx] = shift ? 7 : attr;
			items [cur].lines.clear ();
			for (int y = 0; y < fh; y ++) {
				std::string l;
				for (int x = 0; x < fw; x ++) l += (x ? " " : "") + std::to_string (t [y * fw + x]) + "/" + std::to_string (a [y * fw + x]);
				items [cur].lines.push_back (l);
			}
			changed ();
		}
		refresh ();
		return;
	}
	if (shift) scr.tile [cy][cx] = -1;
	else { scr.tile [cy][cx] = tile; scr.attr [cy][cx] = attr; }
	store_screen ();
	canvas->redraw ();
}

void StoryEditor::cut_figure () {
	if (cur < 0 || items [cur].kind != 1 || sel_x0 < 0) return;
	int x0 = std::min (sel_x0, sel_x1), x1 = std::max (sel_x0, sel_x1), y0 = std::min (sel_y0, sel_y1), y1 = std::max (sel_y0, sel_y1);
	int w = x1 - x0 + 1, h = y1 - y0 + 1;
	if (w * h > 64) { fl_alert ("%s", tr ("story.fig_big")); sel_x0 = -1; canvas->redraw (); return; }
	const char *n = fl_input ("%s", "", tr ("story.ask_figure"));
	sel_x0 = -1;
	canvas->redraw ();
	if (!n) return;
	std::string name = n;
	if (!good_name (name)) { fl_alert ("%s", tr ("story.bad_name")); return; }
	if (find (-1, name) >= 0) { fl_alert ("%s", trf ("story.taken", name).c_str ()); return; }
	StItem it;
	it.kind = 3; it.name = name;
	it.header = "figure " + name + " from " + items [cur].name + " " + std::to_string (x0) + " " + std::to_string (y0) + " " +
	            std::to_string (w) + " " + std::to_string (h);
	items.push_back (it);
	changed (); fill_list ();
}

/* ---- blocks: 4 x 4 pixels with the ROM block graphics ---- */
static unsigned char rom_block_row (int n, int y) {
	return ((n & (y < 4 ? 2 : 8)) ? 0xF0 : 0) | ((n & (y < 4 ? 1 : 4)) ? 0x0F : 0);
}

bool StoryEditor::blocks_ready () {
	std::vector<int> bad;
	bool blank = true;
	for (int n = 0; n < 16; n ++)
		for (int y = 0; y < 8; y ++)
			if (tileset.tile_row (152 + n, y) != rom_block_row (n, y)) {
				bad.push_back (152 + n);
				for (int yy = 0; yy < 8; yy ++) if (tileset.tile_row (152 + n, yy)) blank = false;
				break;
			}
	if (bad.empty ()) return true;
	if (!blank) { fl_alert ("%s", tr ("story.blocks_taken")); return false; }
	if (fl_choice ("%s", tr ("button.cancel"), tr ("story.png_add"), 0, tr ("story.blocks_ask")) != 1) return false;
	Sheet sh;
	std::string tp = join (dir, "gfx/tiles.png");
	if (!sh.load (tp, false)) return false;
	for (int t : bad)
		for (int y = 0; y < 8; y ++)
			for (int x = 0; x < 8; x ++) sh.set_tile_px (t, x, y, rom_block_row (t - 152, y) & (128 >> x));
	if (!sh.save (tp)) { fl_alert ("%s", trf ("msg.cant_write", tp).c_str ()); return false; }
	tileset.load_tiles (tp);
	if (g_file_changed) g_file_changed (tp);
	return true;
}

/* how far apart two Spectrum colours look */
static int colour_dist (int a, int b) {
	unsigned char r1, g1, b1, r2, g2, b2;
	zx_colour (a, r1, g1, b1); zx_colour (b, r2, g2, b2);
	return (r1 - r2) * (r1 - r2) + (g1 - g2) * (g1 - g2) + (b1 - b2) * (b1 - b2);
}

/* a quarter of a cell: bit 1 top left, 0 top right, 3 bottom left, 2
   bottom right (as CHR$ 128-143). A colour the cell has: just the quarter.
   A third one replaces the colour fewer of the other quarters have (a tie:
   the one that looks more like it); BRIGHT is the cell's */
void StoryEditor::paint_block (int qx, int qy, int button, bool shift) {
	if (cur < 0 || items [cur].kind != 1) return;
	int cx = qx / 2, cy = qy / 2;
	int bit = ((qy & 1) ? 4 : 1) << ((qx & 1) ? 0 : 1);
	int t = scr.tile [cy][cx], a = scr.attr [cy][cx];
	int pat = (t >= 152 && t < 168) ? t - 152 : 0;
	if (t < 0) a = 7;                   // nothing yet: black paper
	int ink = a & 7, paper = (a >> 3) & 7, br = a & 64, fl = a & 128;
	if (button == 3) {                  // take the colour
		int c = (pat & bit) ? ink : paper;
		c_ink->value (c); k_bright->value (br ? 1 : 0);
		attr = c + (attr & 0x38) + br + (attr & 128);
		return;
	}
	if (shift) pat &= ~bit;
	else {
		int c = attr & 7;
		if (c != 0) br = attr & 64;
		fl = attr & 128;
		if ((pat & bit) && c == ink) {}
		else if (!(pat & bit) && c == paper) {}
		else if (c == ink) pat |= bit;
		else if (c == paper) pat &= ~bit;
		else {
			int ni = 0, np = 0;
			for (int b = 1; b < 16; b <<= 1) if (b != bit) ((pat & b) ? ni : np) ++;
			bool repl_ink = ni < np || (ni == np && colour_dist (c, ink) < colour_dist (c, paper));
			if (repl_ink) { ink = c; pat |= bit; }
			else { paper = c; pat &= ~bit; }
		}
	}
	if (pat == 15) { pat = 0; paper = ink; }        // all ink: the empty block in paper
	scr.tile [cy][cx] = 152 + pat;
	scr.attr [cy][cx] = ink + 8 * paper + br + fl;
	store_screen ();
	canvas->redraw ();
}

void StoryEditor::test_block (int qx, int qy, int c, int bright) {
	blocks = true; k_blocks->value (1); attr = c + (bright ? 64 : 0);
	begin_stroke (); paint_block (qx, qy, 1, false); show_item ();
}

/* ---- undo ---- */
void StoryEditor::push_undo (int item) {
	if (item < 0) return;
	undo_s.push_back ({ items [item].name, items [item].header, items [item].lines });
	if (undo_s.size () > 200) undo_s.erase (undo_s.begin ());
	redo_s.clear ();
}

void StoryEditor::undo (bool redo) {
	auto &from = redo ? redo_s : undo_s, &to = redo ? undo_s : redo_s;
	while (!from.empty ()) {
		Snap s = from.back ();
		from.pop_back ();
		int i = find (-1, s.name);
		if (i < 0) continue;            // deleted or renamed since
		to.push_back ({ items [i].name, items [i].header, items [i].lines });
		items [i].header = s.header;
		items [i].lines = s.lines;
		if (items [i].kind >= 2) {
			auto w = st_words (s.header);
			items [i].kind = (w.size () >= 3 && w [2] == "from") ? 3 : 2;
		}
		if (cur >= 0 && items [cur].kind == 0) step = std::min (step, (int) items [cur].lines.size () - 1);
		changed ();
		show_item ();
		return;
	}
}

void StoryEditor::begin_stroke () {
	if (cur < 0) return;
	if (items [cur].kind == 3) {
		auto hw = st_words (items [cur].header);
		push_undo (hw.size () == 8 ? find (1, hw [3]) : -1);
	} else push_undo (cur);
}

/* ---- figures ---- */
static void fig_rows (const std::vector<int> &t, const std::vector<int> &a, int w, int h, std::vector<std::string> &out) {
	out.clear ();
	for (int y = 0; y < h; y ++) {
		std::string l;
		for (int x = 0; x < w; x ++) l += (x ? " " : "") + std::to_string (t [y * w + x]) + "/" + std::to_string (a [y * w + x]);
		out.push_back (l);
	}
}

void StoryEditor::fig_size () {
	if (cur < 0 || items [cur].kind < 2) return;
	auto hw = st_words (items [cur].header);
	bool from = items [cur].kind == 3;
	std::string now = from ? hw [4] + " " + hw [5] + " " + hw [6] + " " + hw [7] : hw [2] + " " + hw [3];
	const char *n = fl_input ("%s", now.c_str (), tr (from ? "story.ask_place" : "story.ask_size"));
	if (!n) return;
	auto v = st_words (n);
	if (v.size () != (from ? 4u : 2u)) return;
	int x = 0, y = 0, w, h;
	if (from) { x = atoi (v [0].c_str ()); y = atoi (v [1].c_str ()); w = atoi (v [2].c_str ()); h = atoi (v [3].c_str ()); }
	else { w = atoi (v [0].c_str ()); h = atoi (v [1].c_str ()); }
	if (w < 1 || h < 1 || w * h > 64 || x < 0 || y < 0 || x + w > 32 || y + h > 24) { fl_alert ("%s", tr ("story.fig_big")); return; }
	push_undo (cur);
	if (from) {
		items [cur].header = "figure " + items [cur].name + " from " + hw [3] + " " + std::to_string (x) + " " + std::to_string (y) + " " +
		                     std::to_string (w) + " " + std::to_string (h);
	} else {
		int ow, oh;
		std::vector<int> t, a, nt (w * h, 0), na (w * h, 7);
		figure_cells (items [cur].name, ow, oh, t, a);
		for (int yy = 0; yy < std::min (h, oh); yy ++)
			for (int xx = 0; xx < std::min (w, ow); xx ++) { nt [yy * w + xx] = t [yy * ow + xx]; na [yy * w + xx] = a [yy * ow + xx]; }
		items [cur].header = "figure " + items [cur].name + " " + std::to_string (w) + " " + std::to_string (h);
		fig_rows (nt, na, w, h, items [cur].lines);
	}
	changed ();
	show_item ();
}

void StoryEditor::fig_own () {
	if (cur < 0 || items [cur].kind != 3) return;
	int w, h;
	std::vector<int> t, a;
	figure_cells (items [cur].name, w, h, t, a);
	if (!w || !h) return;
	push_undo (cur);
	items [cur].kind = 2;
	items [cur].header = "figure " + items [cur].name + " " + std::to_string (w) + " " + std::to_string (h);
	fig_rows (t, a, w, h, items [cur].lines);
	changed ();
	show_item ();
}

/* a PNG (256 x 192, two colours a cell) into the screen: each cell one of
   the tiles; cells no tile has go into free (blank) tiles of tiles.png */
void StoryEditor::import_png (const std::string &given) {
	if (cur < 0 || items [cur].kind != 1) return;
	std::string file = given;
	if (file.empty ()) {
		Fl_Native_File_Chooser fc;
		fc.type (Fl_Native_File_Chooser::BROWSE_FILE);
		fc.filter ("PNG\t*.png");
		fc.directory (join (dir, "gfx").c_str ());
		if (fc.show () != 0) return;
		file = fc.filename ();
	}
	Fl_PNG_Image img (file.c_str ());
	if (img.fail () || img.w () != 256 || img.h () != 192) { fl_alert ("%s", tr ("story.png_size")); return; }
	/* the cells, and the bitmaps no tile has */
	const unsigned char *d = (const unsigned char *) img.data () [0];
	int dep = img.d (), ld = img.ld () ? img.ld () : 256 * dep;
	StCells c;
	c.clear ();
	std::vector<std::vector<unsigned char>> fresh;
	std::vector<std::pair<int, int>> fresh_at;
	std::vector<int> fresh_attr;
	for (int cy = 0; cy < 24; cy ++)
		for (int cx = 0; cx < 32; cx ++) {
			int q [8][8], cnt [8] = {0}, br = 0;
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) {
					const unsigned char *p = d + (cy * 8 + y) * ld + (cx * 8 + x) * dep;
					int r = p [0], g = dep >= 3 ? p [1] : p [0], b = dep >= 3 ? p [2] : p [0];
					int best = 0, bd = 1 << 30;
					for (int i = 0; i < 16; i ++) {
						unsigned char zr, zg, zb;
						zx_colour (i, zr, zg, zb);
						if (i < 8) { zr = zr ? 205 : 0; zg = zg ? 205 : 0; zb = zb ? 205 : 0; }
						int dd = (r - zr) * (r - zr) + (g - zg) * (g - zg) + (b - zb) * (b - zb);
						if (dd < bd) { bd = dd; best = i; }
					}
					if ((best & 7) && best >= 8) br = 1;
					q [y][x] = best & 7; cnt [best & 7] ++;
				}
			int a = -1, b = -1;
			for (int i = 0; i < 8; i ++) if (cnt [i] && (a < 0 || cnt [i] > cnt [a])) a = i;
			for (int i = 0; i < 8; i ++) if (cnt [i] && i != a && (b < 0 || cnt [i] > cnt [b])) b = i;
			if (b < 0) { if (a) { c.tile [cy][cx] = 0; c.attr [cy][cx] = a * 8 + 64 * br; } continue; }
			int found = -1, ink = 0, pap = 0;
			for (int t = 0; t < 256 && found < 0; t ++)
				for (int k = 0; k < 2 && found < 0; k ++) {
					int in = k ? b : a, pa = k ? a : b;
					bool ok = true;
					for (int y = 0; y < 8 && ok; y ++)
						for (int x = 0; x < 8 && ok; x ++)
							if (((tileset.tile_row (t, y) & (128 >> x)) != 0) != (q [y][x] != pa)) ok = false;
					if (ok) { found = t; ink = in; pap = pa; }
				}
			if (found >= 0) { c.tile [cy][cx] = found; c.attr [cy][cx] = ink + 8 * pap + 64 * br; continue; }
			int in = a ? a : b, pa = a ? b : a;             // ink: not black
			std::vector<unsigned char> bm (8, 0);
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) if (q [y][x] != pa) bm [y] |= 128 >> x;
			int k = -1;
			for (size_t f = 0; f < fresh.size (); f ++) if (fresh [f] == bm) k = (int) f;
			if (k < 0) { k = (int) fresh.size (); fresh.push_back (bm); }
			fresh_at.push_back ({ cy * 32 + cx, k });
			fresh_attr.push_back (in + 8 * pa + 64 * br);
		}
	if (!fresh.empty ()) {
		/* the free tiles: blank ones (not 0) that no room, screen or figure draws */
		std::set<int> busy;
		RoomSet rs;
		if (rs.load (join (dir, "gfx/rooms.txt"), join (dir, "gfx/tiles.png")))
			for (size_t r = 0; r < rs.rooms.size (); r ++)
				for (auto &o : rs.rooms [r].objects ()) for (int k = 0; k < std::max (1, o.w * o.h) + 1; k ++) busy.insert ((o.code + k) & 255);
		std::vector<int> free;
		for (int t = 255; t >= 64 && free.size () < fresh.size (); t --) {
			bool blank = true;
			for (int y = 0; y < 8; y ++) if (tileset.tile_row (t, y)) blank = false;
			if (blank && !busy.count (t)) free.push_back (t);
		}
		if (free.size () < fresh.size ()) {
			fl_alert ("%s", trf ("story.png_full", std::to_string (fresh.size ()), std::to_string (free.size ())).c_str ());
			return;
		}
		std::sort (free.begin (), free.end ());
		if (given.empty () && fl_choice ("%s", tr ("button.cancel"), tr ("story.png_add"), 0,
		               trf ("story.png_ask", std::to_string (fresh.size ()), std::to_string (free [0]) + "-" + std::to_string (free.back ())).c_str ()) != 1) return;
		Sheet sh;
		std::string tp = join (dir, "gfx/tiles.png");
		if (!sh.load (tp, false)) return;
		for (size_t f = 0; f < fresh.size (); f ++)
			for (int y = 0; y < 8; y ++)
				for (int x = 0; x < 8; x ++) sh.set_tile_px (free [f], x, y, fresh [f][y] & (128 >> x));
		if (!sh.save (tp)) { fl_alert ("%s", trf ("msg.cant_write", tp).c_str ()); return; }
		tileset.load_tiles (tp);
		for (size_t i = 0; i < fresh_at.size (); i ++) {
			int cell = fresh_at [i].first;
			c.tile [cell / 32][cell % 32] = free [fresh_at [i].second];
			c.attr [cell / 32][cell % 32] = fresh_attr [i];
		}
		if (g_file_changed) g_file_changed (tp);
	}
	push_undo (cur);
	scr = c;
	store_screen ();
	refresh ();
	picker->redraw ();
}

/* the stories built by the tools: their bytes (or what is wrong) */
void StoryEditor::check () {
	if (modified && !save ()) return;
	if (build_busy ()) return;
	l_info->copy_label (tr ("story.checking"));
	build_start (dir, BUILD_CONV,
		[this] (int kind, const std::string &t) {
			if (t.find ("stories") != std::string::npos || kind == 2) l_info->copy_label (t.c_str ());
		},
		[this] (const BuildResult &r) {
			if (!r.ok) l_info->copy_label (r.error.c_str ());
			l_info->redraw ();
		});
}

/* ====================================================================== */
/* Playing                                                                 */
/* ====================================================================== */

static int pl_move_left, pl_move_d, pl_move_r1, pl_move_c1;
static std::string pl_line;

void StoryEditor::play () {
	if (cur < 0 || items [cur].kind != 0) return;
	playing = true;
	pl_item = cur; pl_step = 0; pl_wait = 0; pl_char = -1; pl_key = 0;
	pl_move_left = 0;
	pl_stack.clear ();
	scr.clear (); border = 0;
	b_play->label (tr ("story.stop"));
	Fl::add_timeout (0.02, play_cb, this);
	Fl::focus (canvas);
}

void StoryEditor::stop () {
	if (!playing) return;
	playing = false;
	Fl::remove_timeout (play_cb, this);
	b_play->label (tr ("story.play"));
	refresh ();
}

void StoryEditor::play_cb (void *d) {
	StoryEditor *e = (StoryEditor *) d;
	if (!e->playing) return;
	e->play_tick ();
	if (e->playing) Fl::repeat_timeout (0.02, play_cb, d);
}

void StoryEditor::play_tick () {
	for (int guard = 0; guard < 200; guard ++) {
		if (pl_key) { canvas->redraw (); return; }
		if (pl_wait > 0) { pl_wait --; return; }
		if (pl_char >= 0) {                     // typing a letter every 2 frames
			auto w = st_words (pl_line);
			std::string s = unq (w.back ());
			int r, c, a;
			if (w [0] == "type") { r = ival (w, 1); c = ival (w, 2); a = ival (w, 3); }
			else { r = ival (w, 1); a = ival (w, 2); c = s.size () >= 32 ? 0 : 16 - (int) s.size () / 2; }
			pl_char ++;
			put_text (r, c, a, s, pl_char);
			canvas->redraw ();
			if (pl_char >= (int) s.size ()) pl_char = -1;
			else { pl_wait = 1; return; }
			continue;
		}
		if (pl_move_left > 0) {                 // a figure on its way
			auto w = st_words (pl_line);
			int fw, fh;
			std::vector<int> t, a;
			figure_cells (w [1], fw, fh, t, a);
			for (int y = 0; y < fh; y ++) for (int x = 0; x < fw; x ++)
				if (pl_mr + y < 24 && pl_mc + x < 32) { scr.tile [pl_mr + y][pl_mc + x] = 0; scr.attr [pl_mr + y][pl_mc + x] = 7; }
			pl_mr += (pl_move_r1 > pl_mr) - (pl_move_r1 < pl_mr);
			pl_mc += (pl_move_c1 > pl_mc) - (pl_move_c1 < pl_mc);
			exec (pl_line, 0, false);
			canvas->redraw ();
			if (pl_mr == pl_move_r1 && pl_mc == pl_move_c1) pl_move_left = 0;
			pl_wait = pl_move_d;
			return;
		}
		/* the next step */
		if (pl_item < 0 || pl_step >= (int) items [pl_item].lines.size ()) {
			if (pl_stack.empty ()) { stop (); return; }
			pl_item = pl_stack.back ().first; pl_step = pl_stack.back ().second;
			pl_stack.pop_back ();
			continue;
		}
		pl_line = items [pl_item].lines [pl_step ++];
		auto w = st_words (pl_line);
		if (w.empty ()) continue;
		const std::string &c = w [0];
		if (c == "wait") { canvas->redraw (); pl_wait = ival (w, 1); return; }
		if (c == "key") { pl_key = 1; canvas->redraw (); return; }
		if ((c == "type" && w.size () == 5) || (c == "ctype" && w.size () == 4)) { pl_char = 0; continue; }
		if (c == "move" && w.size () == 7) {
			pl_mr = ival (w, 2); pl_mc = ival (w, 3);
			pl_move_r1 = ival (w, 4); pl_move_c1 = ival (w, 5); pl_move_d = ival (w, 6);
			exec (pl_line, 0, false);
			canvas->redraw ();
			pl_move_left = (pl_mr != pl_move_r1 || pl_mc != pl_move_c1) ? 1 : 0;
			pl_wait = pl_move_d;
			return;
		}
		if (c == "call" && w.size () == 2) {
			int i = find (0, w [1]);
			if (i >= 0 && pl_stack.size () < 8) { pl_stack.push_back ({ pl_item, pl_step }); pl_item = i; pl_step = 0; }
			continue;
		}
		exec (pl_line, 0, true);
		if (c == "flash") pl_key = 1;
		canvas->redraw ();
	}
}

int StoryEditor::handle (int e) {
	if (playing && pl_key && (e == FL_KEYDOWN || e == FL_SHORTCUT)) { pl_key = 0; return 1; }
	if ((e == FL_KEYDOWN || e == FL_SHORTCUT) && !playing && Fl::focus () != in_step && (Fl::event_state () & FL_CTRL)) {
		int k = Fl::event_key ();
		if (k == 'z') { undo ((Fl::event_state () & FL_SHIFT) != 0); return 1; }
		if (k == 'y') { undo (true); return 1; }
	}
	if ((e == FL_KEYDOWN || e == FL_SHORTCUT) && Fl::event_key () == ' ' && !playing && Fl::focus () != in_step && cur >= 0 && items [cur].kind == 0) { play (); return 1; }
	return Editor::handle (e);
}
