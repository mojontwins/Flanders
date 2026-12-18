/*
 * TOTETE Studio - configform.cxx
 */
#include "configform.h"
#include "i18n.h"
#include "theme.h"
#include "files.h"
#include "settings.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <regex>
#include <sstream>
#include <cstring>

/* ====================================================================== */
/* config.def                                                              */
/* ====================================================================== */

/* the next word: bare, or key="value" (\" inside), or 'c' */
static bool next_word (const std::string &l, size_t &i, std::string &w) {
	w.clear ();
	while (i < l.size () && (l [i] == ' ' || l [i] == '\t')) i ++;
	if (i >= l.size () || l [i] == '#') return false;
	while (i < l.size () && l [i] != ' ' && l [i] != '\t') {
		if (l [i] == '"') {
			i ++;
			while (i < l.size () && l [i] != '"') { if (l [i] == '\\' && i + 1 < l.size ()) i ++; w += l [i ++]; }
			if (i < l.size ()) i ++;
		} else if (l [i] == '\'' && i + 2 < l.size () && l [i + 2] == '\'') { w += l.substr (i, 3); i += 3; }
		else w += l [i ++];
	}
	return true;
}

std::vector<CfgOption> read_config_def (const std::string &path) {
	std::vector<CfgOption> v;
	std::string section;
	for (const std::string &l : read_lines (path)) {
		size_t a = l.find_first_not_of (" \t");
		if (a == std::string::npos || l [a] == '#') continue;
		if (l [a] == '[') { size_t e = l.find (']', a); section = l.substr (a + 1, e == std::string::npos ? std::string::npos : e - a - 1); continue; }
		CfgOption o;
		size_t i = 0;
		std::string w;
		o.section = section;
		if (!next_word (l, i, o.name) || !next_word (l, i, o.type)) continue;
		if (o.type == "bool") o.max = 1;
		if (o.type == "ink") o.max = 127;
		if (o.type == "colour") o.max = 7;
		while (next_word (l, i, w)) {
			size_t eq = w.find ('=');
			if (eq == std::string::npos) continue;
			std::string k = w.substr (0, eq), val = w.substr (eq + 1);
			if (k == "default") o.def = val;
			else if (k == "min") o.min = atoi (val.c_str ());
			else if (k == "max") o.max = atoi (val.c_str ());
			else if (k == "values") o.values = val;
			else if (k == "label") o.label = val;
			else if (k == "help") o.help = val;
			else if (k == "if") o.cond = val;
			else if (k == "only") o.only = val;
			else if (k == "none") o.none = atoi (val.c_str ()) != 0;
			else if (k.rfind ("label_", 0) == 0) o.label_l [k.substr (6)] = val;
			else if (k.rfind ("help_", 0) == 0) o.help_l [k.substr (5)] = val;
			else if (k.rfind ("values_", 0) == 0) o.values_l [k.substr (7)] = val;
		}
		v.push_back (o);
	}
	return v;
}

static std::string in_lang (const std::string &base, const std::map<std::string, std::string> &m) {
	auto it = m.find (i18n_code ());
	return it == m.end () ? base : it->second;
}

/* "1:Label|2:Label" -> (1, Label)... */
static std::vector<std::pair<int, std::string>> choices (const std::string &s) {
	std::vector<std::pair<int, std::string>> v;
	std::stringstream in (s);
	std::string item;
	while (std::getline (in, item, '|')) {
		size_t c = item.find (':');
		v.push_back ({ atoi (item.c_str ()), c == std::string::npos ? item : item.substr (c + 1) });
	}
	return v;
}

static int to_int (const std::string &s) {
	if (s.size () == 3 && s [0] == '\'') return (unsigned char) s [1];
	if (s.size () > 2 && s [0] == '0' && (s [1] == 'x' || s [1] == 'X')) return (int) strtol (s.c_str () + 2, 0, 16);
	if (!s.empty () && s [0] == '$') return (int) strtol (s.c_str () + 1, 0, 16);
	return atoi (s.c_str ());
}

/* ====================================================================== */
/* A row of the form                                                       */
/* ====================================================================== */

/* a key: click, then press it */
class KeyButton : public Fl_Button {
public:
	std::string value;                  // 'o', or 0
	bool waiting = false, none = false;
	std::function<void ()> on_set;
	std::string text;
	KeyButton (int x, int y, int w, int h) : Fl_Button (x, y, w, h) {
		callback ([] (Fl_Widget *w, void *) { KeyButton *k = (KeyButton *) w; k->waiting = true; k->show_value (); k->take_focus (); });
	}
	void show_value () {
		if (waiting) text = tr ("config.press_key");
		else if (value == "0" || value.empty ()) text = tr ("config.no_key");
		else if (value == "' '") text = tr ("config.space");
		else if (value.size () == 3) text = std::string (1, (char) toupper ((unsigned char) value [1]));
		else text = value;
		copy_label (text.c_str ());
		redraw ();
	}
	int handle (int e) override {
		if (waiting && e == FL_KEYBOARD) {
			int k = Fl::event_key ();
			if (k == FL_Escape) { waiting = false; show_value (); return 1; }
			if ((k == FL_BackSpace || k == FL_Delete) && none) value = "0";
			else if (k == ' ' || (k >= 'a' && k <= 'z') || (k >= '0' && k <= '9')) value = std::string ("'") + (char) k + "'";
			else return 1;
			waiting = false;
			show_value ();
			if (on_set) on_set ();
			return 1;
		}
		if (e == FL_UNFOCUS && waiting) { waiting = false; show_value (); }
		return Fl_Button::handle (e);
	}
};

struct ConfigEditor::Row {
	ConfigEditor *ed;
	CfgOption *o;
	Fl_Box *label, *help;
	std::vector<Fl_Widget *> w;         // the controls
	std::string slabel, shelp;
	bool in_file = false;
	Row (ConfigEditor *e, CfgOption *op) : ed (e), o (op) {}

	static void cb (Fl_Widget *, void *d) { Row *r = (Row *) d; r->ed->changed (r); }

	void create (int X, int Y) {
		label = new Fl_Box (X, Y, 340, 26);       /* (long Spanish labels fit) */
		label->align (FL_ALIGN_RIGHT | FL_ALIGN_INSIDE);
		int cx = X + 348;
		const std::string &t = o->type;
		if (t == "number" || t == "attr_num") {
			Fl_Spinner *s = new Fl_Spinner (cx, Y, 90, 26);
			s->range (o->min, o->max); s->step (1);
			s->callback (cb, this); s->when (FL_WHEN_CHANGED);
			w.push_back (s);
		} else if (t == "bool") {
			Fl_Check_Button *c = new Fl_Check_Button (cx, Y, 26, 26);
			c->callback (cb, this);
			w.push_back (c);
		} else if (t == "choice") {
			Fl_Choice *c = new Fl_Choice (cx, Y, 330, 26);
			c->callback (cb, this);
			w.push_back (c);
		} else if (t == "key") {
			KeyButton *k = new KeyButton (cx, Y, 120, 26);
			k->none = o->none;
			k->on_set = [this] () { ed->changed (this); };
			w.push_back (k);
		} else if (t == "string") {
			Fl_Input *in = new Fl_Input (cx, Y, 160, 26);
			if (o->max) in->maximum_size (o->max);
			in->callback (cb, this); in->when (FL_WHEN_CHANGED);
			w.push_back (in);
		} else if (t == "ink" || t == "colour") {
			Fl_Choice *c = new Fl_Choice (cx, Y, 120, 26);
			c->callback (cb, this);
			w.push_back (c);
			if (t == "ink") {
				Fl_Check_Button *b = new Fl_Check_Button (cx + 126, Y, 90, 26);
				b->callback (cb, this);
				w.push_back (b);
			}
		} else if (t == "attr") {
			Fl_Choice *ink = new Fl_Choice (cx, Y, 110, 26);
			Fl_Choice *paper = new Fl_Choice (cx + 114, Y, 110, 26);
			Fl_Check_Button *br = new Fl_Check_Button (cx + 228, Y, 80, 26);
			Fl_Check_Button *fl = new Fl_Check_Button (cx + 310, Y, 80, 26);
			for (Fl_Widget *x : { (Fl_Widget *) ink, (Fl_Widget *) paper, (Fl_Widget *) br, (Fl_Widget *) fl }) { x->callback (cb, this); w.push_back (x); }
		}
		help = new Fl_Box (cx, Y + 26, 640, 18);
		help->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
		help->labelsize (11);
	}

	void relabel () {
		slabel = in_lang (o->label.empty () ? o->name : o->label, o->label_l) + ":";
		shelp = in_lang (o->help, o->help_l);
		if (!in_file) shelp = shelp.empty () ? std::string (tr ("config.default")) : shelp + "  " + tr ("config.default");
		label->copy_label (slabel.c_str ());
		help->copy_label (shelp.c_str ());
		label->tooltip (o->name.c_str ());
		const std::string &t = o->type;
		if (t == "choice") {
			Fl_Choice *c = (Fl_Choice *) w [0];
			int v = c->value ();
			c->clear ();
			for (auto &ch : choices (in_lang (o->values, o->values_l))) {
				std::string s = ch.second;
				for (size_t i = 0; (i = s.find ('/', i)) != std::string::npos; i += 2) s.replace (i, 1, "\\/");
				c->add (s.c_str ());
			}
			c->value (v < 0 ? 0 : v);
		} else if (t == "ink" || t == "colour" || t == "attr") {
			for (size_t i = 0; i < w.size (); i ++) {
				Fl_Choice *c = dynamic_cast<Fl_Choice *> (w [i]);
				if (!c) continue;
				int v = c->value ();
				c->clear ();
				for (int k = 0; k < 8; k ++) c->add (tr (("colour." + std::to_string (k)).c_str ()));
				c->value (v < 0 ? 0 : v);
			}
			if (t == "ink") w [1]->label (tr ("config.bright"));
			if (t == "attr") { w [2]->label (tr ("config.bright")); w [3]->label (tr ("config.flash")); }
		} else if (t == "key") ((KeyButton *) w [0])->show_value ();
	}

	/* the value (as C) into the controls */
	void set (const std::string &v) {
		const std::string &t = o->type;
		int n = to_int (v);
		if (t == "number") ((Fl_Spinner *) w [0])->value (n);
		else if (t == "bool") ((Fl_Check_Button *) w [0])->value (n != 0);
		else if (t == "choice") {
			auto ch = choices (o->values);
			for (size_t i = 0; i < ch.size (); i ++) if (ch [i].first == n) ((Fl_Choice *) w [0])->value ((int) i);
		} else if (t == "key") { ((KeyButton *) w [0])->value = v; ((KeyButton *) w [0])->show_value (); }
		else if (t == "string") {
			std::string s = v.size () >= 2 && v [0] == '"' ? v.substr (1, v.size () - 2) : v;
			((Fl_Input *) w [0])->value (s.c_str ());
		} else if (t == "colour") ((Fl_Choice *) w [0])->value (n & 7);
		else if (t == "ink") { ((Fl_Choice *) w [0])->value (n & 7); ((Fl_Check_Button *) w [1])->value ((n & 64) != 0); }
		else if (t == "attr") {
			((Fl_Choice *) w [0])->value (n & 7);
			((Fl_Choice *) w [1])->value ((n >> 3) & 7);
			((Fl_Check_Button *) w [2])->value ((n & 64) != 0);
			((Fl_Check_Button *) w [3])->value ((n & 128) != 0);
		}
	}

	/* the controls' value, as C */
	std::string get () const {
		const std::string &t = o->type;
		char b [32];
		if (t == "number") return std::to_string ((int) ((Fl_Spinner *) w [0])->value ());
		if (t == "bool") return ((Fl_Check_Button *) w [0])->value () ? "1" : "0";
		if (t == "choice") {
			auto ch = choices (o->values);
			int i = ((Fl_Choice *) w [0])->value ();
			return i >= 0 && i < (int) ch.size () ? std::to_string (ch [i].first) : o->def;
		}
		if (t == "key") return ((KeyButton *) w [0])->value;
		if (t == "string") {
			std::string s;
			for (const char *p = ((Fl_Input *) w [0])->value (); *p; p ++) if (*p != '"' && *p != '\\') s += *p;
			return "\"" + s + "\"";
		}
		if (t == "colour") return std::to_string (((Fl_Choice *) w [0])->value ());
		if (t == "ink") return std::to_string (((Fl_Choice *) w [0])->value () | (((Fl_Check_Button *) w [1])->value () ? 64 : 0));
		if (t == "attr") {
			int v = ((Fl_Choice *) w [0])->value () | (((Fl_Choice *) w [1])->value () << 3) |
			        (((Fl_Check_Button *) w [2])->value () ? 64 : 0) | (((Fl_Check_Button *) w [3])->value () ? 128 : 0);
			snprintf (b, sizeof b, "0x%02X", v);
			return b;
		}
		return o->def;
	}

	void activate (bool on) {
		for (Fl_Widget *x : w) { if (on) x->activate (); else x->deactivate (); }
		if (on) { label->activate (); help->activate (); } else { label->deactivate (); help->deactivate (); }
	}
};

/* ====================================================================== */
/* The form                                                                */
/* ====================================================================== */

ConfigEditor::ConfigEditor (int x, int y, int w, int h, const std::string &cfg, const std::string &def)
	: Editor (x, y, w, h), path (cfg), def_path (def) {
	Fl_Group *top = new Fl_Group (x, y, w, 36);
	Fl_Button *b = new Fl_Button (x + 8, y + 5, 200, 26);
	b->callback ([] (Fl_Widget *, void *d) { ConfigEditor *c = (ConfigEditor *) d; if (c->open_text) c->open_text (); }, this);
	Fl_Box *n = new Fl_Box (x + 216, y + 5, w - 224, 26);
	n->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
	n->labelsize (12);
	top->resizable (n);
	top->end ();
	b_text = b; note = n;
	scroll = new Fl_Scroll (x, y + 36, w, h - 36);
	scroll->type (Fl_Scroll::VERTICAL);
	scroll->end ();
	resizable (scroll);
	end ();
	build ();
	relabel ();                         /* the choices filled before the values go in */
	reload ();
	theme_changed ();
}

ConfigEditor::~ConfigEditor () {
	for (Row *r : rows) delete r;
}

void ConfigEditor::build () {
	opts = read_config_def (def_path);
	scroll->begin ();
	std::string sec = "\x01";
	int X = scroll->x () + 10, Y = scroll->y () + 8;
	bool cpc = project_is_cpc (path.substr (0, path.find_last_of ("/\\") == std::string::npos ? 0 : path.find_last_of ("/\\")));
	for (CfgOption &o : opts) {
		if (!o.only.empty () && o.only != (cpc ? "cpc" : "zx")) continue;
		if (cpc && o.name == "MAX_ENEMIES" && o.max > 7) o.max = 7;   // the CPC's sprites
		if (o.section != sec) {
			sec = o.section;
			Fl_Box *hb = new Fl_Box (X, Y + 6, 400, 24);
			hb->copy_label (sec.c_str ());
			hb->align (FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
			hb->labelfont (FL_HELVETICA_BOLD);
			hb->labelsize (15);
			headings.push_back ({ hb, sec });
			Y += 34;
		}
		Row *r = new Row (this, &o);
		r->create (X, Y);
		rows.push_back (r);
		Y += 48;
	}
	new Fl_Box (X, Y, 10, 16);
	scroll->end ();
}

void ConfigEditor::test_scroll (int y) { scroll->scroll_to (0, y); redraw (); }

void ConfigEditor::reload () {
	lines = read_lines (path);
	values.clear ();
	static const std::regex def ("^\\s*#\\s*define\\s+(\\w+)\\s+('.'|\"[^\"]*\"|[^\\s/]+)");
	for (const std::string &l : lines) {
		std::smatch m;
		if (std::regex_search (l, m, def)) values [m [1]] = m [2];
	}
	for (Row *r : rows) {
		auto it = values.find (r->o->name);
		r->in_file = it != values.end ();
		r->set (r->in_file ? it->second : r->o->def);
	}
	modified = false;
	update_conditions ();
	relabel ();
	if (on_change) on_change (this);
}

void ConfigEditor::changed (Row *) {
	update_conditions ();
	if (!modified) { modified = true; if (on_change) on_change (this); }
}

void ConfigEditor::update_conditions () {
	std::map<std::string, std::string> cur;
	for (Row *r : rows) cur [r->o->name] = r->get ();
	for (Row *r : rows) {
		bool on = true;
		const std::string &c = r->o->cond;
		size_t eq = c.find ("==");
		if (eq != std::string::npos) {
			std::string n = c.substr (0, eq), v = c.substr (eq + 2);
			on = false;                 /* NAME==v or NAME==v1|v2 */
			for (size_t a = 0; cur.count (n) && a <= v.size (); ) {
				size_t b = v.find ('|', a);
				if (b == std::string::npos) b = v.size ();
				if (to_int (cur [n]) == to_int (v.substr (a, b - a))) on = true;
				a = b + 1;
			}
		}
		r->activate (on);
	}
}

bool ConfigEditor::save () {
	if (!modified) return true;
	std::vector<std::string> out = lines;
	std::vector<std::string> added;
	for (Row *r : rows) {
		std::string v = r->get ();
		const std::string &name = r->o->name;
		auto it = values.find (name);
		if (it == values.end ()) {
			if (to_int (v) != to_int (r->o->def) || (r->o->type == "string" && v != r->o->def) || (r->o->type == "key" && v != r->o->def))
				added.push_back ("#define " + name + std::string (name.size () < 16 ? 16 - name.size () : 1, ' ') + v);
			continue;
		}
		if (it->second == v) continue;
		std::regex re ("^(\\s*#\\s*define\\s+" + name + "\\s+)('.'|\"[^\"]*\"|[^\\s/]+)(.*)$");
		for (std::string &l : out) {
			std::smatch m;
			if (std::regex_match (l, m, re)) {
				std::string tail = m [3];
				/* keep a // comment where it was, if the new value fits */
				int grow = (int) v.size () - (int) m [2].length ();
				if (grow > 0 && tail.size () > 1 && tail.compare (0, (size_t) grow, std::string ((size_t) grow, ' ')) == 0 && tail [grow] == ' ')
					tail = tail.substr (grow);
				else if (grow < 0 && tail.find ("//") != std::string::npos) tail = std::string (-grow, ' ') + tail;
				l = m [1].str () + v + tail;
				break;
			}
		}
	}
	if (!added.empty ()) {
		out.push_back ("");
		out.push_back ("/* set in TOTETE Studio */");
		for (auto &a : added) out.push_back (a);
	}
	std::string text;
	for (auto &l : out) text += l + "\n";
	if (!write_file (path, text)) { fl_alert ("%s", trf ("msg.cant_write", path).c_str ()); return false; }
	reload ();
	return true;
}

void ConfigEditor::relabel () {
	b_text->label (tr ("config.edit_text"));
	note->label (tr ("config.note"));
	/* section names: config.section.<Name> in the language file, if there */
	for (auto &h : headings) {
		std::string key = "config.section." + h.second;
		std::string t = tr (key.c_str ());
		h.first->copy_label (t == key ? h.second.c_str () : t.c_str ());
	}
	for (Row *r : rows) r->relabel ();
	redraw ();
}

void ConfigEditor::theme_changed () {
	const Theme &T = theme ();
	for (Row *r : rows) {
		r->help->labelcolor (T.out_dim);
		for (Fl_Widget *x : r->w) {
			if (Fl_Input *in = dynamic_cast<Fl_Input *> (x)) { in->color (T.text_bg); in->textcolor (T.text_fg); }
		}
	}
	redraw ();
}

void ConfigEditor::resize (int X, int Y, int W, int H) {
	Editor::resize (X, Y, W, H);
}

void ConfigEditor::test_set (const std::string &name, const std::string &value) {
	for (Row *r : rows) if (r->o->name == name) { r->set (value); changed (r); }
}
