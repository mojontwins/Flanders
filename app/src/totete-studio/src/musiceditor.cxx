/*
 * TOTETE Studio - musiceditor.cxx
 */
#include "musiceditor.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "settings.h"
#include "vendor/audio.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Check_Button.H>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <algorithm>

#define RATE 44100
#define MAX_UNDO 64

static double now () {
	using namespace std::chrono;
	return duration<double> (steady_clock::now ().time_since_epoch ()).count ();
}

/* ====================================================================== */
/* The pattern grid                                                        */
/* ====================================================================== */

class TrackerGrid : public Fl_Widget {
	MusicEditor *ed;
public:
	TrackerGrid (int x, int y, int w, int h, MusicEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	int row_h () const { return settings ().font_size + 6; }
	int vis () const { return std::max (1, (h () - row_h () - 8) / row_h ()); }
	int col_x (int ch) const { return x () + 8 + 5 * cw () + ch * 7 * cw (); }
	int cw () const { fl_font (editor_font (), settings ().font_size); return (int) fl_width ("0"); }
	void show_cursor () {
		int v = vis ();
		if (ed->scroll > ed->cur_row) ed->scroll = ed->cur_row;
		if (ed->scroll < ed->cur_row - v + 1) ed->scroll = ed->cur_row - v + 1;
		ed->scroll = std::max (0, std::min (ed->scroll, ed->pat ().rows - v));
		if (ed->scroll < 0) ed->scroll = 0;
	}
	void draw () override {
		const Theme &T = theme ();
		fl_push_clip (x (), y (), w (), h ());
		fl_color (T.text_bg);
		fl_rectf (x (), y (), w (), h ());
		int rh = row_h (), fs = settings ().font_size;
		fl_font (editor_font (), fs);
		int c = cw ();
		Pattern &p = ed->pat ();
		/* the heading */
		fl_color (T.out_dim);
		char b [64];
		snprintf (b, sizeof b, "%02d", ed->cur_pat);
		fl_draw (b, x () + 8, y () + 4 + rh - 6);
		fl_draw ("A", col_x (0), y () + 4 + rh - 6);
		fl_draw ("B", col_x (1), y () + 4 + rh - 6);
		const RowPos *pl = (ed->playing && ed->play_idx >= 0) ? &ed->play_rows [ed->play_idx] : 0;
		int v = vis ();
		for (int i = 0; i < v; i ++) {
			int r = ed->scroll + i;
			if (r >= p.rows) break;
			int Y = y () + 4 + rh * (i + 1);
			if (pl && pl->pat == ed->cur_pat && pl->row == r) { fl_color (T.sel); fl_rectf (x (), Y, w (), rh); }
			else if (r % 4 == 0) { fl_color (T.line_bg); fl_rectf (x (), Y, w (), rh); }
			if (r == ed->cur_row) {
				fl_color (Fl::focus () == this ? T.out_info : T.out_dim);
				fl_rect (col_x (ed->cur_ch) - 3, Y, 3 * c + 6, rh);
				fl_rect (col_x (ed->cur_ch) - 2, Y + 1, 3 * c + 4, rh - 2);
			}
			fl_color (r % 4 == 0 ? T.syn_number : T.out_dim);
			snprintf (b, sizeof b, "%02d", r);
			fl_draw (b, x () + 8, Y + rh - 5);
			for (int ch = 0; ch < 2; ch ++) {
				char nb [4];
				int code = p.n [r][ch];
				note_name (code, nb);
				fl_color (code == N_HOLD ? T.out_dim : code == N_OFF ? T.syn_comment : T.text_fg);
				fl_draw (nb, col_x (ch), Y + rh - 5);
				/* a bar: the pitch */
				if (code >= N_FIRST) {
					int bx = col_x (ch) + 4 * c, bw = 2 * c;
					fl_color (ch ? T.syn_string : T.syn_keyword);
					fl_rectf (bx, Y + 3, std::max (2, bw * (code - N_FIRST) / NOTES), rh - 6);
				}
			}
		}
		fl_pop_clip ();
	}
	int handle (int e) override {
		switch (e) {
		case FL_FOCUS: case FL_UNFOCUS: redraw (); return 1;
		case FL_PUSH: {
			take_focus ();
			int rh = row_h (), r = ed->scroll + (Fl::event_y () - y () - 4) / rh - 1;
			if (r >= 0 && r < ed->pat ().rows) ed->cur_row = r;
			ed->cur_ch = Fl::event_x () >= col_x (1) - 3 ? 1 : 0;
			redraw ();
			return 1;
		}
		case FL_MOUSEWHEEL:
			ed->scroll += Fl::event_dy () * 3;
			ed->scroll = std::max (0, std::min (ed->scroll, ed->pat ().rows - vis ()));
			redraw ();
			return 1;
		case FL_KEYBOARD:
			if (ed->key (Fl::event_key (), Fl::event_state ())) { show_cursor (); redraw (); return 1; }
			return 0;
		}
		return Fl_Widget::handle (e);
	}
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

MusicEditor::MusicEditor (int x, int y, int w, int h, const std::string &p) : Editor (x, y, w, h), path (p) {
	song.reset (new Song);
	song_init (song.get ());
	build (x, y, w, h);
	end ();
	relabel ();
	reload ();
}

MusicEditor::~MusicEditor () {
	Fl::remove_timeout (tick, this);
	audio_stop ();
	free (play_rows);
}

void MusicEditor::build (int x, int y, int w, int h) {
	const int PW = 330;
	auto btn = [] (int x, int y, int w, const char *l, Fl_Callback *cb, void *d) {
		Fl_Button *b = new Fl_Button (x, y, w, 24, l);
		b->callback (cb, d);
		b->labelsize (12);
		return b;
	};
	grid = new TrackerGrid (x + 6, y + 6, w - PW - 18, h - 12, this);
	grid->box (FL_FLAT_BOX);
	none = new Fl_Group (x + 6, y + 6, w - PW - 18, h - 12);
	none_msg = new Fl_Box (x + 30, y + 40, w - PW - 70, 60);
	none_msg->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	b_create = btn (x + 30, y + 110, 180, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->create_song (); }, this);
	none->end ();
	int px = x + w - PW - 6, py = y + 6;
	panel = new Fl_Group (px, y, PW, h);
	l_song = new Fl_Box (px, py, PW, 20);
	l_song->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_song->labelfont (FL_HELVETICA_BOLD);
	py += 22;
	auto spin = [&] (int X, const char *l, int lo, int hi) {
		Fl_Spinner *s = new Fl_Spinner (X, py + 16, 56, 24);
		s->range (lo, hi);
		s->align (FL_ALIGN_TOP_LEFT);
		s->labelsize (11);
		s->callback ([] (Fl_Widget *w, void *d) {
			MusicEditor *e = (MusicEditor *) d;
			Fl_Spinner *s = (Fl_Spinner *) w;
			int v = (int) s->value ();
			if (s == e->s_speed && v != e->song->speed) { e->snapshot (); e->song->speed = v; e->changed (); }
			else if (s == e->s_loop && v != e->song->loopto) { e->snapshot (); e->song->loopto = std::min (v, e->song->nord - 1); e->changed (); }
			else if (s == e->s_oct) e->octave = v;
			else if (s == e->s_step) e->edit_step = v;
			else if (s == e->s_rows) e->set_rows (v);
			e->refresh ();
		}, this);
		(void) l;
		return s;
	};
	s_speed = spin (px, "", 1, 50);
	s_loop = spin (px + 64, "", 0, MAX_ORD - 1);
	s_oct = spin (px + 128, "", 1, 6);
	s_step = spin (px + 192, "", 0, 16);
	s_rows = spin (px + 256, "", 1, MAX_ROWS);
	py += 48;
	int lh = (h - 380) / 2;
	if (lh < 80) lh = 80;
	l_pats = new Fl_Box (px, py, PW, 20);
	l_pats->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_pats->labelfont (FL_HELVETICA_BOLD);
	py += 20;
	pats = new Fl_Hold_Browser (px, py, PW - 90, lh);
	pats->textfont (FL_COURIER); pats->textsize (12);
	pats->callback ([] (Fl_Widget *, void *d) {
		MusicEditor *e = (MusicEditor *) d;
		if (e->pats->value () > 0) { e->cur_pat = e->pats->value () - 1; e->clamp (); e->refresh (); }
	}, this);
	b_pnew = btn (px + PW - 84, py, 84, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->new_pattern (false); }, this);
	b_pclone = btn (px + PW - 84, py + 28, 84, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->new_pattern (true); }, this);
	b_pdel = btn (px + PW - 84, py + 56, 84, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->delete_pattern (); }, this);
	py += lh + 6;
	l_ord = new Fl_Box (px, py, PW, 20);
	l_ord->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); l_ord->labelfont (FL_HELVETICA_BOLD);
	py += 20;
	ord = new Fl_Hold_Browser (px, py, PW - 90, lh);
	ord->textfont (FL_COURIER); ord->textsize (12);
	ord->callback ([] (Fl_Widget *, void *d) {
		MusicEditor *e = (MusicEditor *) d;
		if (e->ord->value () > 0) { e->cur_ord = e->ord->value () - 1; e->cur_pat = e->song->ord [e->cur_ord]; e->clamp (); e->refresh (); }
	}, this);
	b_oins = btn (px + PW - 84, py, 84, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->order_insert (); }, this);
	b_odel = btn (px + PW - 84, py + 28, 84, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->order_delete (); }, this);
	b_oup = btn (px + PW - 84, py + 56, 40, "@8->", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->order_move (-1); }, this);
	b_odown = btn (px + PW - 40, py + 56, 40, "@2->", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->order_move (1); }, this);
	b_oset = btn (px + PW - 84, py + 84, 84, "", [] (Fl_Widget *, void *d) {
		MusicEditor *e = (MusicEditor *) d;
		if (e->song->ord [e->cur_ord] == e->cur_pat) return;
		e->snapshot (); e->song->ord [e->cur_ord] = (uint8_t) e->cur_pat; e->changed (); e->refresh ();
	}, this);
	b_oloop = btn (px + PW - 84, py + 112, 84, "", [] (Fl_Widget *, void *d) {
		MusicEditor *e = (MusicEditor *) d;
		if (e->song->loopto == e->cur_ord) return;
		e->snapshot (); e->song->loopto = e->cur_ord; e->changed (); e->refresh ();
	}, this);
	py += lh + 8;
	b_song = btn (px, py, 78, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->play (-1, 0); }, this);
	b_pat = btn (px + 82, py, 78, "", [] (Fl_Widget *, void *d) { MusicEditor *e = (MusicEditor *) d; e->play (e->cur_pat, 0); }, this);
	b_from = btn (px + 164, py, 82, "", [] (Fl_Widget *, void *d) { MusicEditor *e = (MusicEditor *) d; e->play (-1, e->cur_ord); }, this);
	b_stop = btn (px + 250, py, 80, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->stop (); }, this);
	py += 28;
	k_loop = new Fl_Check_Button (px, py, 100, 22); k_loop->value (1); k_loop->labelsize (12);
	k_follow = new Fl_Check_Button (px + 110, py, 100, 22); k_follow->value (1); k_follow->labelsize (12);
	b_remove = btn (px + 230, py, 100, "", [] (Fl_Widget *, void *d) { ((MusicEditor *) d)->remove_song (); }, this);
	py += 26;
	info = new Fl_Box (px, py, PW, 20);
	info->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); info->labelsize (12);
	py += 22;
	keys = new Fl_Box (px, py, PW, y + h - py - 4);
	keys->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP | FL_ALIGN_CLIP); keys->labelsize (11);
	panel->resizable (keys);
	panel->end ();
	resizable (grid);
}

/* ---------------------------------------------------------------------- */

void MusicEditor::reload () {
	stop ();
	char msg [300];
	exists = file_exists (path);
	song_init (song.get ());
	if (exists && song_load (song.get (), path.c_str (), msg, sizeof msg)) {
		fl_alert ("%s: %s", path.c_str (), msg);
		song_init (song.get ());
	}
	head.clear ();
	for (const std::string &l : read_lines (path)) { if (l.empty () || l [0] != '#') break; head.push_back (l); }
	undo_s.clear (); redo_s.clear ();
	modified = false;
	clamp ();
	refresh ();
	if (on_change) on_change (this);
}

bool MusicEditor::save () {
	if (!modified) return true;
	if (song_export_txt (song.get (), path.c_str ())) {
		fl_alert ("%s", trf ("msg.cant_write", path).c_str ());
		return false;
	}
	/* the file's own comments at the top stay */
	if (!head.empty ()) {
		std::vector<std::string> ls = read_lines (path);
		size_t i = 0;
		while (i < ls.size () && !ls [i].empty () && ls [i][0] == '#') i ++;
		std::string t;
		for (auto &h : head) t += h + "\n";
		for (; i < ls.size (); i ++) t += ls [i] + "\n";
		write_file (path, t);
	}
	modified = false;
	exists = true;
	if (on_change) on_change (this);
	return true;
}

void MusicEditor::create_song () {
	song_init (song.get ());
	song->speed = 6;
	exists = true;
	modified = true;
	save ();
	refresh ();
	grid->take_focus ();
}

void MusicEditor::remove_song () {
	if (!exists) return;
	if (fl_choice ("%s", tr ("button.cancel"), tr ("music.remove"), 0, tr ("music.ask_remove")) != 1) return;
	stop ();
	std::remove (path.c_str ());
	exists = false;
	modified = false;
	undo_s.clear (); redo_s.clear ();
	if (on_change) on_change (this);
	refresh ();
}

void MusicEditor::clamp () {
	Song &s = *song;
	if (cur_pat >= s.npat) cur_pat = s.npat - 1;
	if (cur_pat < 0) cur_pat = 0;
	if (cur_row >= pat ().rows) cur_row = pat ().rows - 1;
	if (cur_row < 0) cur_row = 0;
	if (cur_ord >= s.nord) cur_ord = s.nord - 1;
	if (cur_ord < 0) cur_ord = 0;
	if (s.loopto >= s.nord) s.loopto = s.nord - 1;
}

/* the song -> the panel */
void MusicEditor::refresh () {
	if (exists) { grid->show (); none->hide (); panel->activate (); }
	else { grid->hide (); none->show (); panel->deactivate (); }
	Song &s = *song;
	s_speed->value (s.speed);
	s_loop->value (s.loopto);
	s_oct->value (octave);
	s_step->value (edit_step);
	s_rows->value (pat ().rows);
	int ptop = pats->topline (), otop = ord->topline ();
	pats->clear ();
	for (int i = 0; i < s.npat; i ++) {
		bool used = false;
		for (int j = 0; j < s.nord; j ++) if (s.ord [j] == i) used = true;
		char b [64];
		snprintf (b, sizeof b, "%02d  %3d %s", i, s.pat [i].rows, used ? "" : tr ("music.unused"));
		pats->add (b);
	}
	pats->select (cur_pat + 1);
	pats->topline (ptop);
	ord->clear ();
	for (int j = 0; j < s.nord; j ++) {
		char b [64];
		snprintf (b, sizeof b, "%3d: %02d %s", j, s.ord [j], j == s.loopto ? tr ("music.loop_mark") : "");
		ord->add (b);
	}
	ord->select (cur_ord + 1);
	ord->topline (otop);
	if (!pats->displayed (cur_pat + 1)) pats->middleline (cur_pat + 1);
	if (!ord->displayed (cur_ord + 1)) ord->middleline (cur_ord + 1);
	int rows = 0;
	for (int i = 0; i < s.nord; i ++) rows += s.pat [s.ord [i]].rows;
	static std::string inf;
	char b [160];
	snprintf (b, sizeof b, tr ("music.info"), (int) song_encode (&s, NULL, 0), rows * s.speed / 50.0);
	inf = b;
	info->label (inf.c_str ());
	grid->redraw ();
	redraw ();
}

void MusicEditor::changed () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
}

void MusicEditor::snapshot () {
	if (undo_s.size () == MAX_UNDO) undo_s.erase (undo_s.begin ());
	undo_s.emplace_back (new Song (*song));
	redo_s.clear ();
}

void MusicEditor::undo () {
	if (undo_s.empty ()) return;
	redo_s.emplace_back (new Song (*song));
	*song = *undo_s.back ();
	undo_s.pop_back ();
	clamp (); changed (); refresh ();
}

void MusicEditor::redo () {
	if (redo_s.empty ()) return;
	undo_s.emplace_back (new Song (*song));
	*song = *redo_s.back ();
	redo_s.pop_back ();
	clamp (); changed (); refresh ();
}

/* ---------------------------------------------------------------------- */

void MusicEditor::preview (int code, int ch) {
	if (playing || code < N_FIRST) return;
	static Song t;
	song_init (&t);
	t.speed = 10;
	t.pat [0].rows = 1;
	t.pat [0].n [0][ch] = (uint8_t) code;
	t.pat [0].n [0][!ch] = N_OFF;
	int16_t *smp; RowPos *rp; int nr;
	size_t n = song_render (&t, 0, -1, 0, 2, RATE, &smp, &rp, &nr);
	char msg [200];
	audio_start (smp, n, RATE, msg, sizeof msg);
	free (smp); free (rp);
}

void MusicEditor::set_note (int code) {
	snapshot ();
	pat ().n [cur_row][cur_ch] = (uint8_t) code;
	changed ();
	preview (code, cur_ch);
	cur_row += edit_step;
	if (cur_row >= pat ().rows) cur_row = pat ().rows - 1;
}

void MusicEditor::transpose (int d) {
	int c = pat ().n [cur_row][cur_ch];
	if (c < N_FIRST) return;
	c += d;
	if (c < N_FIRST || c >= N_FIRST + NOTES) return;
	snapshot ();
	pat ().n [cur_row][cur_ch] = (uint8_t) c;
	changed ();
	preview (c, cur_ch);
}

void MusicEditor::set_rows (int rows) {
	if (rows < 1 || rows > MAX_ROWS || rows == pat ().rows) return;
	snapshot ();
	for (int r = pat ().rows; r < rows; r ++) pat ().n [r][0] = pat ().n [r][1] = N_HOLD;
	pat ().rows = rows;
	changed (); clamp ();
}

void MusicEditor::new_pattern (bool clone) {
	Song &s = *song;
	if (s.npat >= MAX_PAT) { fl_beep (); return; }
	snapshot ();
	if (clone) s.pat [s.npat] = pat ();
	else pattern_clear (&s.pat [s.npat], pat ().rows);
	cur_pat = s.npat ++;
	cur_row = scroll = 0;
	changed (); refresh ();
}

void MusicEditor::delete_pattern () {
	Song &s = *song;
	if (s.npat == 1) { fl_beep (); return; }
	for (int j = 0; j < s.nord; j ++) if (s.ord [j] == cur_pat) { fl_alert ("%s", tr ("music.pat_used")); return; }
	snapshot ();
	for (int i = cur_pat; i < s.npat - 1; i ++) s.pat [i] = s.pat [i + 1];
	s.npat --;
	for (int j = 0; j < s.nord; j ++) if (s.ord [j] > cur_pat) s.ord [j] --;
	changed (); clamp (); refresh ();
}

void MusicEditor::order_insert () {
	Song &s = *song;
	if (s.nord >= MAX_ORD) return;
	snapshot ();
	for (int i = s.nord; i > cur_ord + 1; i --) s.ord [i] = s.ord [i - 1];
	s.ord [cur_ord + 1] = (uint8_t) cur_pat;
	s.nord ++;
	if (s.loopto > cur_ord) s.loopto ++;
	cur_ord ++;
	changed (); refresh ();
}

void MusicEditor::order_delete () {
	Song &s = *song;
	if (s.nord == 1) { fl_beep (); return; }
	snapshot ();
	for (int i = cur_ord; i < s.nord - 1; i ++) s.ord [i] = s.ord [i + 1];
	s.nord --;
	if (s.loopto > cur_ord || s.loopto >= s.nord) s.loopto = s.loopto ? s.loopto - 1 : 0;
	clamp ();
	cur_pat = s.ord [cur_ord];
	changed (); clamp (); refresh ();
}

void MusicEditor::order_move (int d) {
	Song &s = *song;
	int j = cur_ord + d;
	if (j < 0 || j >= s.nord) return;
	snapshot ();
	std::swap (s.ord [cur_ord], s.ord [j]);
	if (s.loopto == cur_ord) s.loopto = j; else if (s.loopto == j) s.loopto = cur_ord;
	cur_ord = j;
	changed (); refresh ();
}

/* ---------------------------------------------------------------------- */

void MusicEditor::stop () {
	audio_stop ();
	Fl::remove_timeout (tick, this);
	if (playing) { playing = false; play_idx = -1; grid->redraw (); }
}

void MusicEditor::play (int only_pat, int from_ord) {
	stop ();
	free (play_rows); play_rows = 0;
	int16_t *smp;
	play_n = song_render (song.get (), from_ord, only_pat, k_loop->value (), k_loop->value () ? 180 : 600, RATE, &smp, &play_rows, &play_nrows);
	char msg [200];
	if (audio_start (smp, play_n, RATE, msg, sizeof msg)) {
		free (smp);
		static std::string m;
		m = msg;
		info->label (m.c_str ());
		return;
	}
	free (smp);
	playing = true;
	play_t0 = now ();
	Fl::add_timeout (0.03, tick, this);
}

/* where the playback is: the row lit, the view following it */
void MusicEditor::tick (void *d) {
	MusicEditor *e = (MusicEditor *) d;
	if (!e->playing) return;
	size_t s = (size_t) ((now () - e->play_t0) * RATE);
	if (s >= e->play_n || !e->play_nrows) { e->playing = false; e->play_idx = -1; e->grid->redraw (); return; }
	int lo = 0, hi = e->play_nrows - 1;
	while (lo < hi) {
		int mid = (lo + hi + 1) / 2;
		if (e->play_rows [mid].sample <= s) lo = mid; else hi = mid - 1;
	}
	if (lo != e->play_idx) {
		e->play_idx = lo;
		const RowPos &r = e->play_rows [lo];
		if (e->k_follow->value ()) {
			bool moved = e->cur_pat != r.pat || (r.ord >= 0 && e->cur_ord != r.ord);
			e->cur_pat = r.pat;
			if (r.ord >= 0) e->cur_ord = r.ord;
			e->clamp ();
			e->scroll = std::max (0, std::min (r.row - e->grid->vis () / 2, e->pat ().rows - e->grid->vis ()));
			if (moved) e->refresh ();
		}
		e->grid->redraw ();
	}
	Fl::repeat_timeout (0.03, tick, d);
}

/* ---------------------------------------------------------------------- */

static int piano (int k) {
	static const char *low = "zsxdcvgbhnjm", *high = "q2w3er5t6y7ui9o0p";
	const char *p;
	if (k < 32 || k > 126) return -1;
	if ((p = strchr (low, k))) return (int) (p - low);
	if ((p = strchr (high, k))) return 12 + (int) (p - high);
	return -1;
}

bool MusicEditor::key (int k, int state) {
	if (!exists) return false;
	bool ctrl = state & FL_CTRL, shift = state & FL_SHIFT;
	Song &s = *song;
	if (ctrl) {
		switch (k) {
		case 'z': if (shift) redo (); else undo (); return true;
		case 'y': redo (); return true;
		case 'c': clip.reset (new Pattern (pat ())); return true;
		case 'v': if (clip) { snapshot (); pat () = *clip; changed (); clamp (); refresh (); } return true;
		case FL_Left: if (cur_pat > 0) cur_pat --; clamp (); refresh (); return true;
		case FL_Right: if (cur_pat + 1 < s.npat) cur_pat ++; clamp (); refresh (); return true;
		case FL_Up: transpose (shift ? 12 : 1); return true;
		case FL_Down: transpose (shift ? -12 : -1); return true;
		case FL_Delete: order_delete (); return true;
		case FL_Page_Up: if (cur_ord > 0) { cur_ord --; cur_pat = s.ord [cur_ord]; clamp (); refresh (); } return true;
		case FL_Page_Down: if (cur_ord + 1 < s.nord) { cur_ord ++; cur_pat = s.ord [cur_ord]; clamp (); refresh (); } return true;
		}
		return false;          /* Ctrl+S and the rest: the menus */
	}
	if (state & FL_ALT) return false;
	switch (k) {
	case FL_F + 5: play (-1, 0); return true;
	case FL_F + 6: play (cur_pat, 0); return true;
	case FL_F + 7: play (-1, cur_ord); return true;
	case FL_F + 8: case FL_Escape: stop (); return true;
	case ' ': if (playing) stop (); else play (cur_pat, 0); return true;
	case FL_Up: cur_row --; if (cur_row < 0) cur_row = pat ().rows - 1; return true;
	case FL_Down: cur_row ++; if (cur_row >= pat ().rows) cur_row = 0; return true;
	case FL_Left: case FL_Right: case FL_Tab: cur_ch = !cur_ch; return true;
	case FL_Page_Up: cur_row = std::max (0, cur_row - 16); return true;
	case FL_Page_Down: cur_row = std::min (pat ().rows - 1, cur_row + 16); return true;
	case FL_Home: cur_row = 0; return true;
	case FL_End: cur_row = pat ().rows - 1; return true;
	case FL_Insert: order_insert (); return true;
	case FL_Delete: case FL_BackSpace: set_note (N_HOLD); return true;
	}
	const char *t = Fl::event_text ();
	int ch = (t && t [0] && !t [1]) ? t [0] : k;
	if (ch == '1') { set_note (N_OFF); return true; }
	if (ch == '+' || ch == '=') { if (octave < 6) octave ++; s_oct->value (octave); return true; }
	if (ch == '-') { if (octave > 1) octave --; s_oct->value (octave); return true; }
	int n = piano (tolower (k < 256 ? k : 0));
	if (n >= 0) {
		int code = N_FIRST + (octave - 1) * 12 + n;
		if (code < N_FIRST + NOTES) set_note (code);
		return true;
	}
	return false;
}

/* tests: keys as text, {F5} {Up} {Down} {Ins} {Esc} for the others */
void MusicEditor::test_keys (const std::string &s) {
	for (size_t i = 0; i < s.size (); i ++) {
		int k = (unsigned char) s [i];
		if (s [i] == '{') {
			size_t j = s.find ('}', i);
			std::string n = s.substr (i + 1, j - i - 1);
			i = j;
			k = n == "Up" ? FL_Up : n == "Down" ? FL_Down : n == "Ins" ? FL_Insert : n == "Esc" ? FL_Escape :
			    n == "F5" ? FL_F + 5 : n == "Right" ? FL_Right : 0;
		}
		key (k, 0);
	}
	grid->show_cursor ();
	refresh ();
}

void MusicEditor::relabel () {
	l_song->label (tr ("music.song"));
	s_speed->label (tr ("music.speed")); s_speed->tooltip (tr ("music.speed_tip"));
	s_loop->label (tr ("music.loopto"));
	s_oct->label (tr ("music.octave"));
	s_step->label (tr ("music.step"));
	s_rows->label (tr ("music.rows"));
	l_pats->label (tr ("music.patterns"));
	l_ord->label (tr ("music.order"));
	b_pnew->label (tr ("music.new")); b_pclone->label (tr ("music.clone")); b_pdel->label (tr ("music.delete"));
	b_oins->label (tr ("music.insert")); b_odel->label (tr ("music.delete")); b_oset->label (tr ("music.set"));
	b_oset->tooltip (tr ("music.set_tip"));
	b_oloop->label (tr ("music.loop_here"));
	b_song->label (tr ("music.play_song")); b_pat->label (tr ("music.play_pat")); b_from->label (tr ("music.play_from"));
	b_stop->label (tr ("music.stop"));
	k_loop->label (tr ("music.loop")); k_follow->label (tr ("music.follow"));
	b_remove->label (tr ("music.remove"));
	keys->label (tr ("music.keys"));
	none_msg->label (tr ("music.none"));
	b_create->label (tr ("music.create"));
	refresh ();
}

void MusicEditor::theme_changed () { redraw (); }
