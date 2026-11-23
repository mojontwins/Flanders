/*
 * TOTETE Studio - sfxeditor.cxx
 */
#include "sfxeditor.h"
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
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <FL/Fl_Input_.H>
extern "C" {
#include "totete.h"
}

#define CPU 3500000.0
#define RATE 44100

static double period_hz (int p, int kind) { return CPU / (2.0 * (21.0 * p + (kind == 1 ? 255 : 215))); }
static double cpc_hz (int p) { return 62500.0 / std::max (1, p); }

static std::vector<std::string> words (const std::string &l) {
	std::vector<std::string> w;
	std::istringstream in (l.substr (0, l.find ('#')));
	std::string s;
	while (in >> s) w.push_back (s);
	return w;
}

/* ====================================================================== */
/* The pitch over time                                                     */
/* ====================================================================== */

class SfxGraph : public Fl_Widget {
	SfxEditor *ed;
public:
	SfxGraph (int x, int y, int w, int h, SfxEditor *e) : Fl_Widget (x, y, w, h), ed (e) {}
	void draw () override {
		const Theme &T = theme ();
		fl_color (T.text_bg);
		fl_rectf (x (), y (), w (), h ());
		fl_color (T.canvas_grid);
		fl_rect (x (), y (), w (), h ());
		if (ed->cur < 0) return;
		const SfxE &f = ed->fx [ed->cur];
		int total = 0;
		for (auto &s : f.steps) total += s.frames;
		if (!total) return;
		double fw = std::min (12.0, (w () - 8) / (double) total);
		int X = x () + 4;
		/* high pitch up: period 1 at the top, 245 at the bottom (CPC: a
		   log scale, 30 to 4095; noise 1-31 up the same way) */
		bool cpc = ed->cpc;
		auto py = [&] (int p) {
			if (cpc) {
				double v = (std::log (std::clamp (p, 30, 4095)) - std::log (30.0)) / (std::log (4095.0) - std::log (30.0));
				return y () + 4 + (int) ((h () - 8) * v);
			}
			return y () + 4 + (int) ((h () - 8) * (p - 1) / 244.0);
		};
		for (auto &s : f.steps) {
			int p = s.period, v = s.vol;
			for (int k = 0; k < s.frames; k ++) {
				int x0 = X + (int) (k * fw);
				if (s.kind == 2 || (cpc && v <= 0)) { fl_color (T.out_dim); fl_xyline (x0, y () + h () - 6, x0 + (int) fw); }
				else {
					fl_color (s.kind == 1 ? T.syn_string : T.syn_keyword);
					int yy = cpc && s.kind == 1 ? y () + 4 + (int) ((h () - 8) * (p - 1) / 30.0) : py (p);
					fl_rectf (x0, yy, std::max (1, (int) fw - 1), cpc ? 1 + v / 3 : 3);
				}
				if (k + 1 < s.frames) {
					p += s.slide;
					p = cpc ? std::clamp (p, 1, s.kind == 1 ? 31 : 4095) : std::clamp (p, 1, 245);
					v = std::clamp (v + s.vslide, 0, 15);
				}
			}
			X += (int) (s.frames * fw);
			fl_color (T.canvas_grid);
			fl_yxline (X, y () + 2, y () + h () - 2);
		}
		fl_color (T.out_dim);
		fl_font (FL_HELVETICA, 11);
		char b [64];
		snprintf (b, sizeof b, "%d frames, %.2f s", total, total / 50.0);
		fl_draw (b, x () + 6, y () + h () - 6);
	}
};

/* ====================================================================== */
/* The editor                                                              */
/* ====================================================================== */

SfxEditor::SfxEditor (int x, int y, int w, int h, const std::string &dir) : Editor (x, y, w, h) {
	this->dir = dir;
	path = join (dir, "sound/sfx.txt");
	req_path = join (dir, "engine/sound/required.txt");
	if (!file_exists (req_path)) req_path = join (totete_dir (), "engine/sound/required.txt");
	cpc = project_is_cpc (dir);
	int lw = 220;
	list = new Fl_Hold_Browser (x + 6, y + 6, lw, h - 76);
	list->textfont (FL_COURIER);
	list->callback ([] (Fl_Widget *, void *d) { SfxEditor *e = (SfxEditor *) d; e->cur = e->list->value () - 1; e->show_effect (); }, this);
	int by = y + h - 64;
	b_add = new Fl_Button (x + 6, by, 70, 26);
	b_dup = new Fl_Button (x + 80, by, 70, 26);
	b_ren = new Fl_Button (x + 154, by, 72, 26);
	b_del = new Fl_Button (x + 6, by + 30, 70, 26);
	b_up = new Fl_Button (x + 80, by + 30, 70, 26, "@8->");
	b_down = new Fl_Button (x + 154, by + 30, 72, 26, "@2->");
	b_add->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->add_effect (false); }, this);
	b_dup->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->add_effect (true); }, this);
	b_ren->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->rename_effect (); }, this);
	b_del->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->delete_effect (); }, this);
	b_up->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->move_effect (-1); }, this);
	b_down->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->move_effect (1); }, this);
	int rx = x + lw + 16, rw = w - lw - 22;
	Fl_Group *right = new Fl_Group (rx, y, rw, h);
	l_name = new Fl_Box (rx, y + 6, 220, 26);
	l_name->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	l_name->labelfont (FL_HELVETICA_BOLD);
	l_name->labelsize (16);
	s_prio = new Fl_Spinner (rx + 300, y + 6, 60, 26);
	s_prio->range (0, 255);
	s_prio->callback ([] (Fl_Widget *, void *d) {
		SfxEditor *e = (SfxEditor *) d;
		if (e->cur < 0) return;
		e->fx [e->cur].prio = (int) e->s_prio->value ();
		e->changed ();
	}, this);
	b_play = new Fl_Button (rx + 370, y + 6, 100, 26);
	b_play->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->play (); }, this);
	s_idle = new Fl_Spinner (rx + 560, y + 6, 60, 26);
	s_idle->range (5, 100); s_idle->step (5); s_idle->value (50);
	graph = new SfxGraph (rx, y + 40, rw, 120, this);
	l_head = new Fl_Box (rx, y + 166, rw, 20);
	l_head->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	l_head->labelsize (12);
	steps = new Fl_Scroll (rx, y + 188, rw, h - 188 - 70);
	steps->type (Fl_Scroll::VERTICAL);
	steps->end ();
	b_addstep = new Fl_Button (rx, y + h - 64, 120, 26);
	b_addstep->callback ([] (Fl_Widget *, void *d) { ((SfxEditor *) d)->add_step (); }, this);
	l_info = new Fl_Box (rx + 130, y + h - 64, rw - 130, 56);
	l_info->align (FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
	l_info->labelsize (12);
	right->resizable (steps);
	right->end ();
	resizable (right);
	end ();
	relabel ();
	reload ();
}

SfxEditor::~SfxEditor () { audio_stop (); }

void SfxEditor::parse () {
	head.clear (); fx.clear ();
	SfxE *c = 0;
	for (const std::string &l : read_lines (path)) {
		auto w = words (l);
		if (w.empty ()) { if (fx.empty ()) head.push_back (l); continue; }
		if (w [0] == "sfx" && w.size () >= 2) {
			fx.push_back (SfxE ());
			c = &fx.back ();
			c->name = w [1];
			for (char &ch : c->name) ch = isalnum ((unsigned char) ch) ? (char) toupper ((unsigned char) ch) : '_';
			c->prio = w.size () > 2 ? atoi (w [2].c_str ()) : 0;
			continue;
		}
		if (c && (w [0] == "tone" || w [0] == "noise" || w [0] == "rest")) {
			SfxStepE s;
			s.kind = w [0] == "tone" ? 0 : w [0] == "noise" ? 1 : 2;
			s.frames = w.size () > 1 ? std::clamp (atoi (w [1].c_str ()), 1, 255) : 1;
			if (cpc) {
				if (s.kind == 1 && w.size () > 2) s.period = std::clamp (atoi (w [2].c_str ()), 1, 31);
				else if (s.kind == 0 && w.size () > 2) s.period = std::max (1, cpc_pitch (w [2].c_str ()));
				for (size_t j = 3; j < w.size (); j ++) {
					const std::string &t = w [j];
					if (t.size () > 1 && (t [0] == 'v' || t [0] == 'V') && (t [1] == 's' || t [1] == 'S')) s.vslide = std::clamp (atoi (t.c_str () + 2), -15, 15);
					else if (!t.empty () && (t [0] == 'v' || t [0] == 'V')) s.vol = std::clamp (atoi (t.c_str () + 1), 0, 15);
					else s.slide = std::clamp (atoi (t.c_str ()), -128, 127);
				}
			} else {
				if (s.kind != 2 && w.size () > 2) s.period = std::max (1, sfx_pitch (w [2].c_str ()));
				if (s.kind != 2 && w.size () > 3) s.slide = std::clamp (atoi (w [3].c_str ()), -128, 127);
			}
			c->steps.push_back (s);
			continue;
		}
		if (fx.empty ()) head.push_back (l);
	}
	required.clear ();
	for (const std::string &l : read_lines (req_path)) { auto w = words (l); if (!w.empty ()) required.push_back (w [0]); }
}

void SfxEditor::reload () {
	audio_stop ();
	parse ();
	modified = false;
	cur = fx.empty () ? -1 : std::min (std::max (cur, 0), (int) fx.size () - 1);
	fill_list ();
	show_effect ();
	if (on_change) on_change (this);
}

bool SfxEditor::save () {
	if (!modified) return true;
	std::string t;
	for (auto &l : head) t += l + "\n";
	if (!head.empty () && !head.back ().empty ()) t += "\n";
	for (auto &f : fx) {
		t += "sfx " + f.name + " " + std::to_string (f.prio) + "\n";
		for (auto &s : f.steps) {
			if (s.kind == 2) t += "\trest " + std::to_string (s.frames) + "\n";
			else {
				t += std::string ("\t") + (s.kind == 1 ? "noise " : "tone ") + std::to_string (s.frames) + (cpc && s.kind == 1 ? " " : " p") + std::to_string (s.period);
				if (s.slide) t += " " + std::to_string (s.slide);
				if (cpc && s.vol != 15) t += " v" + std::to_string (s.vol);
				if (cpc && s.vslide) t += " vs" + std::to_string (s.vslide);
				t += "\n";
			}
		}
		t += "\n";
	}
	while (t.size () > 1 && t [t.size () - 1] == '\n' && t [t.size () - 2] == '\n') t.pop_back ();
	if (!write_file (path, t)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	modified = false;
	if (on_change) on_change (this);
	if (g_file_changed) g_file_changed (path);     /* the tree lists the effects */
	return true;
}

void SfxEditor::changed () {
	if (!modified) { modified = true; if (on_change) on_change (this); }
	graph->redraw ();
}

void SfxEditor::fill_list () {
	list->clear ();
	for (size_t i = 0; i < fx.size (); i ++) {
		bool req = std::find (required.begin (), required.end (), fx [i].name) != required.end ();
		char b [80];
		snprintf (b, sizeof b, "%2d %s%s", (int) i, fx [i].name.c_str (), req ? " *" : "");
		list->add (b);
	}
	if (cur >= 0) list->select (cur + 1);
}

void SfxEditor::select (const std::string &name) {
	for (size_t i = 0; i < fx.size (); i ++) if (fx [i].name == name) { cur = (int) i; list->select (cur + 1); show_effect (); }
}

void SfxEditor::show_effect () {
	static std::string nm;
	nm = cur >= 0 ? "SFX_" + fx [cur].name : std::string ("");
	l_name->label (nm.c_str ());
	if (cur >= 0) s_prio->value (fx [cur].prio);
	build_rows ();
	graph->redraw ();
	redraw ();
}

static SfxEditor *owner (Fl_Widget *w) {
	for (Fl_Widget *p = w->parent (); p; p = p->parent ()) if (SfxEditor *e = dynamic_cast<SfxEditor *> (p)) return e;
	return 0;
}

/* the steps: a row of controls each */
void SfxEditor::build_rows () {
	steps->clear ();
	rows.clear ();
	if (cur < 0) return;
	steps->begin ();
	int X = steps->x () + 4, Y = steps->y () + 4;
	static const struct { int x, w; const char *key; } cols [] = {
		{ 0, 90, "sfx.col_kind" }, { 96, 64, "sfx.col_frames" }, { 166, 70, "sfx.col_period" }, { 240, 80, "sfx.col_pitch" }, { 324, 64, "sfx.col_slide" },
		{ 392, 56, "sfx.col_vol" }, { 452, 60, "sfx.col_vslide" } };
	for (auto &c : cols) {
		if (!cpc && c.x >= 392) continue;
		Fl_Box *b = new Fl_Box (X + c.x, Y, c.w, 18, tr (c.key));
		b->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
		b->labelsize (12);
	}
	Y += 20;
	for (size_t i = 0; i < fx [cur].steps.size (); i ++) {
		const SfxStepE &s = fx [cur].steps [i];
		std::vector<Fl_Widget *> r;
		Fl_Choice *k = new Fl_Choice (X, Y, 90, 24);
		k->add (tr ("sfx.tone")); k->add (tr ("sfx.noise")); k->add (tr ("sfx.rest"));
		k->value (s.kind);
		Fl_Spinner *fr = new Fl_Spinner (X + 96, Y, 64, 24); fr->range (1, 255); fr->value (s.frames);
		Fl_Spinner *pe = new Fl_Spinner (X + 166, Y, 70, 24);
		pe->range (1, cpc ? (s.kind == 1 ? 31 : 4095) : 245); pe->value (s.period);
		Fl_Box *hz = new Fl_Box (X + 240, Y, 80, 24);
		hz->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE); hz->labelsize (12);
		Fl_Spinner *sl = new Fl_Spinner (X + 324, Y, 64, 24); sl->range (-128, 127); sl->value (s.slide);
		int bx = cpc ? 520 : 396;
		Fl_Spinner *vo = 0, *vs = 0;
		if (cpc) {
			vo = new Fl_Spinner (X + 392, Y, 56, 24); vo->range (0, 15); vo->value (s.vol);
			vs = new Fl_Spinner (X + 452, Y, 60, 24); vs->range (-15, 15); vs->value (s.vslide);
		}
		Fl_Button *d = new Fl_Button (X + bx, Y, 26, 24, "@1+");
		Fl_Button *u = new Fl_Button (X + bx + 28, Y, 26, 24, "@8->");
		Fl_Button *dn = new Fl_Button (X + bx + 56, Y, 26, 24, "@2->");
		r = { k, fr, pe, hz, sl, d, u, dn };
		if (cpc) { r.push_back (vo); r.push_back (vs); vo->user_data ((void *) (intptr_t) i); vs->user_data ((void *) (intptr_t) i); }
		for (int j = 0; j < 8; j ++) {
			if (j == 3) continue;
			r [j]->user_data ((void *) (intptr_t) i);
		}
		auto ch = [] (Fl_Widget *w, void *) {
			SfxEditor *e = owner (w);
			e->step_changed ((int) (intptr_t) w->user_data ());
		};
		for (Fl_Widget *w : { (Fl_Widget *) k, (Fl_Widget *) fr, (Fl_Widget *) pe, (Fl_Widget *) sl }) w->callback (ch);
		if (cpc) { vo->callback (ch); vs->callback (ch); if (s.kind == 2) { vo->deactivate (); vs->deactivate (); } }
		d->callback ([] (Fl_Widget *w, void *) { owner (w)->step_op ((int) (intptr_t) w->user_data (), 0); });
		u->callback ([] (Fl_Widget *w, void *) { owner (w)->step_op ((int) (intptr_t) w->user_data (), 1); });
		dn->callback ([] (Fl_Widget *w, void *) { owner (w)->step_op ((int) (intptr_t) w->user_data (), 2); });
		/* user_data is the row: the callbacks find the editor through the parents */
		if (s.kind == 2) { pe->deactivate (); sl->deactivate (); }
		char b [32];
		snprintf (b, sizeof b, "%.0f Hz", cpc ? cpc_hz (s.period) : period_hz (s.period, s.kind));
		hz->copy_label (s.kind == 2 || (cpc && s.kind == 1) ? "" : b);
		rows.push_back (r);
		Y += 28;
	}
	steps->end ();
	steps->redraw ();
}

void SfxEditor::step_changed (int i) {
	if (cur < 0 || i < 0 || i >= (int) rows.size ()) return;
	SfxStepE &s = fx [cur].steps [i];
	auto &r = rows [i];
	s.kind = ((Fl_Choice *) r [0])->value ();
	s.frames = (int) ((Fl_Spinner *) r [1])->value ();
	s.period = (int) ((Fl_Spinner *) r [2])->value ();
	s.slide = (int) ((Fl_Spinner *) r [4])->value ();
	if (cpc && r.size () > 9) {
		s.vol = (int) ((Fl_Spinner *) r [8])->value ();
		s.vslide = (int) ((Fl_Spinner *) r [9])->value ();
		((Fl_Spinner *) r [2])->range (1, s.kind == 1 ? 31 : 4095);
		if (s.kind == 1 && s.period > 31) { s.period = 8; ((Fl_Spinner *) r [2])->value (8); }
		if (s.kind == 2) { r [8]->deactivate (); r [9]->deactivate (); } else { r [8]->activate (); r [9]->activate (); }
	}
	char b [32];
	snprintf (b, sizeof b, "%.0f Hz", cpc ? cpc_hz (s.period) : period_hz (s.period, s.kind));
	r [3]->copy_label (s.kind == 2 || (cpc && s.kind == 1) ? "" : b);
	if (s.kind == 2) { r [2]->deactivate (); r [4]->deactivate (); } else { r [2]->activate (); r [4]->activate (); }
	changed ();
}

void SfxEditor::step_op (int i, int op) {
	if (cur < 0) return;
	auto &v = fx [cur].steps;
	if (op == 0) { if (v.size () > 1) v.erase (v.begin () + i); else { fl_beep (); return; } }
	else if (op == 1 && i > 0) std::swap (v [i], v [i - 1]);
	else if (op == 2 && i + 1 < (int) v.size ()) std::swap (v [i], v [i + 1]);
	else return;
	build_rows ();
	changed ();
}

void SfxEditor::add_step () {
	if (cur < 0) return;
	SfxStepE s;
	if (!fx [cur].steps.empty ()) s = fx [cur].steps.back ();
	fx [cur].steps.push_back (s);
	build_rows ();
	changed ();
}

void SfxEditor::add_effect (bool copy) {
	const char *n = fl_input ("%s", copy && cur >= 0 ? (fx [cur].name + "_2").c_str () : "NEW", tr ("sfx.ask_name"));
	if (!n || !*n) return;
	SfxE f;
	if (copy && cur >= 0) f = fx [cur];
	else { SfxStepE st; if (cpc) st.period = 200; f.steps.push_back (st); }
	f.name = n;
	for (char &c : f.name) c = isalnum ((unsigned char) c) ? (char) toupper ((unsigned char) c) : '_';
	for (auto &x : fx) if (x.name == f.name) { fl_alert ("%s", trf ("sfx.taken", f.name).c_str ()); return; }
	fx.push_back (f);
	cur = (int) fx.size () - 1;
	fill_list ();
	show_effect ();
	changed ();
}

void SfxEditor::rename_effect () {
	if (cur < 0) return;
	const char *n = fl_input ("%s", fx [cur].name.c_str (), tr ("sfx.ask_name"));
	if (!n || !*n) return;
	std::string s = n;
	for (char &c : s) c = isalnum ((unsigned char) c) ? (char) toupper ((unsigned char) c) : '_';
	for (auto &x : fx) if (x.name == s) return;
	if (std::find (required.begin (), required.end (), fx [cur].name) != required.end ()) {
		fl_alert ("%s", trf ("sfx.required", fx [cur].name).c_str ());
		return;
	}
	fx [cur].name = s;
	fill_list ();
	show_effect ();
	changed ();
}

void SfxEditor::delete_effect () {
	if (cur < 0) return;
	if (std::find (required.begin (), required.end (), fx [cur].name) != required.end ()) {
		fl_alert ("%s", trf ("sfx.required", fx [cur].name).c_str ());
		return;
	}
	if (fl_choice ("%s", tr ("button.cancel"), tr ("sfx.delete"), 0, trf ("sfx.ask_delete", fx [cur].name).c_str ()) != 1) return;
	fx.erase (fx.begin () + cur);
	cur = std::min (cur, (int) fx.size () - 1);
	fill_list ();
	show_effect ();
	changed ();
}

void SfxEditor::move_effect (int d) {
	int j = cur + d;
	if (cur < 0 || j < 0 || j >= (int) fx.size ()) return;
	std::swap (fx [cur], fx [j]);
	cur = j;
	fill_list ();
	changed ();
}

/* the effect as the Spectrum plays it (the tools' preview), out loud */
void SfxEditor::play () {
	if (cur < 0) return;
	static Sfx s;
	memset (&s, 0, sizeof s);
	const SfxE &f = fx [cur];
	snprintf (s.name, sizeof s.name, "%s", f.name.c_str ());
	s.prio = f.prio;
	for (auto &st : f.steps) {
		if (s.nsteps == MAX_SFX_STEPS) break;
		SfxStep &o = s.step [s.nsteps ++];
		o.frames = st.frames; o.period = st.kind == 2 ? 1 : st.period; o.slide = st.slide;
		o.flags = st.kind == 1 ? 1 : st.kind == 2 ? 2 : 0;
		o.vol = st.vol; o.vslide = st.vslide;
	}
	if (!s.nsteps) return;
	if (cpc) {                              /* the CPC's sound chip */
		unsigned char *pc;
		int n = sfx_render_ay (&s, RATE, &pc);
		std::vector<int16_t> pcm (n);
		for (int i = 0; i < n; i ++) pcm [i] = (int16_t) ((pc [i] - 128) * 256);
		free (pc);
		char msg [200];
		if (audio_start (pcm.data (), pcm.size (), RATE, msg, sizeof msg)) {
			static std::string m;
			m = msg;
			l_info->label (m.c_str ());
		}
		return;
	}
	unsigned char *lv;
	/* the game's minimum slice, from config.h */
	int slice = 0;
	for (const std::string &l : read_lines (join (dir, "config.h"))) {
		auto w = words (l);
		if (w.size () >= 3 && w [0] == "#define" && w [1] == "SFX_MIN_SLICE") slice = atoi (w [2].c_str ());
	}
	int n = sfx_render (&s, (int) s_idle->value (), slice, 2, RATE, &lv);
	std::vector<int16_t> pcm (n);
	for (int i = 0; i < n; i ++) pcm [i] = lv [i] ? 9000 : -9000;
	free (lv);
	char msg [200];
	if (audio_start (pcm.data (), pcm.size (), RATE, msg, sizeof msg)) {
		static std::string m;
		m = msg;
		l_info->label (m.c_str ());
	}
}

int SfxEditor::handle (int e) {
	if (e == FL_KEYBOARD && Fl::event_key () == ' ' && !dynamic_cast<Fl_Input_ *> (Fl::focus ())) { play (); return 1; }
	return Editor::handle (e);
}

void SfxEditor::relabel () {
	b_add->label (tr ("sfx.add")); b_dup->label (tr ("sfx.dup")); b_ren->label (tr ("sfx.rename"));
	b_del->label (tr ("sfx.delete"));
	b_play->label (tr ("sfx.play"));
	b_addstep->label (tr ("sfx.add_step"));
	s_prio->label (tr ("sfx.prio"));
	s_idle->label (tr ("sfx.idle"));
	s_idle->tooltip (tr ("sfx.idle_tip"));
	if (cpc) s_idle->hide ();
	l_head->label (tr ("sfx.steps"));
	static std::string info;
	info = trf (cpc ? "sfx.info_cpc" : "sfx.info", audio_backend ());
	l_info->label (info.c_str ());
	if (cur >= 0) build_rows ();
	redraw ();
}

void SfxEditor::theme_changed () { redraw (); }
