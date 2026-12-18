/*
 * TOTETE Studio - configform.h
 * The configuration form: made from the engine's config.def (each
 * option's type, range, default, label, help, and when it matters), it
 * reads and writes config.h, changing only the values: comments, order
 * and the game's own defines stay as they are. An option config.h doesn't
 * have is added when it is set to something else than its default.
 * config.def's label_es= / help_es= / values_es= give the Spanish texts
 * (any language code works the same way).
 */
#pragma once
#include "editors.h"
#include <vector>
#include <map>

struct CfgOption {
	std::string section, name, type, def, values, label, help, cond, only;   // only: zx, cpc
	std::map<std::string, std::string> label_l, help_l, values_l;   // by language
	int min = 0, max = 255;
	bool none = false;
};

std::vector<CfgOption> read_config_def (const std::string &path);

class Fl_Scroll;
class ConfigEditor : public Editor {
	struct Row;
	std::vector<CfgOption> opts;
	std::vector<Row *> rows;
	std::vector<std::pair<Fl_Widget *, std::string>> headings;
	std::vector<std::string> lines;     // config.h
	std::map<std::string, std::string> values;    // NAME -> value as written in C
	std::string path, def_path;
	Fl_Scroll *scroll;
	Fl_Widget *b_text, *note;
	bool modified = false;
	void build ();
	void layout ();
	void update_conditions ();
	void changed (Row *r);
	friend struct Row;
public:
	void test_scroll (int y);           // --test: configscroll:Y
	std::function<void ()> open_text;
	ConfigEditor (int x, int y, int w, int h, const std::string &config_h, const std::string &config_def);
	~ConfigEditor ();
	bool dirty () const override { return modified; }
	bool autosave () const override { return true; }    // (the room editor reads MAX_ENEMIES from it)
	bool save () override;
	void reload () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return path; }
	void resize (int x, int y, int w, int h) override;
	void test_set (const std::string &name, const std::string &value);
};
