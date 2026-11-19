/*
 * TOTETE Studio - settings.h
 * The program's settings (FLTK's preferences file, per user) and the
 * Settings dialog.
 */
#pragma once
#include <string>
#include <vector>

struct Settings {
	std::string language = "en";
	bool dark = false;
	std::string z88dk;                  // z88dk's folder (bin/, lib/)
	std::string totete_dir;             // engine/ and examples/ (empty: find it)
	int font_size = 14;                 // the editors' text
	std::string editor_font;            // its name (empty: FLTK's Courier)
	std::vector<std::string> recent;    // projects, the last first
	int win_x = -1, win_y = -1, win_w = 1100, win_h = 720;
};

Settings &settings ();
void settings_load ();
void settings_save ();
void settings_add_recent (const std::string &dir);

/* the editors' font, and a bold one for keywords */
int editor_font ();
int editor_font_bold ();
/* the fonts there are, with no style (cached) */
const std::vector<std::string> &font_names ();

/* the dialog; true if OK was pressed (the settings changed and saved) */
bool settings_dialog ();

/* PATH, ZCCCFG and Z80_OZFILES for z88dk's folder; "" if it looks wrong */
std::string z88dk_setup ();
