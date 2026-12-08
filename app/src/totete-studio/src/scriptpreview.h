/*
 * TOTETE Studio - scriptpreview.h
 * Beside the script (gfx/script.txt): the room the cursor is in, as the
 * section or the clause says (ENTERING SCREEN n, PRESS FIRE AT n, IF NPANT
 * = n / IF PANT = name; n a number or a room's name), with its number and
 * name. The mouse over it shows the cell and the pixel; a click puts the
 * cell's "X, Y" at the cursor (pixels on a WARP TO / IN_X / IN_Y line;
 * Shift: the other one).
 */
#pragma once
#include "rooms.h"
#include "mapfile.h"
#include <FL/Fl_Widget.H>
#include <functional>
#include <string>
#include <vector>

class ScriptPreview : public Fl_Widget {
	std::string dir;
	MapFile map;
	RoomSet rooms;
	long long stamp = -1;               // map.txt + rooms.txt + tiles.png times
	std::vector<unsigned char> rgb, big;
	int room = -1, z = 1, hx = -1, hy = -1, px = 0, py = 0;
	int ox = 0, oy = 0;
	bool refresh_data ();
public:
	std::function<void (const std::string &text)> insert;   // a click: the text for the cursor
	std::function<bool ()> pixels_here;                     // the cursor's line wants pixels
	ScriptPreview (int x, int y, int w, int h, const std::string &project_dir);
	static int width_for (int editor_w) { return editor_w >= 1000 ? 2 * 256 + 16 : 256 + 16; }
	/* the room for the cursor's line: script text and the line (from 1) */
	void follow (const char *text, int line);
	void draw () override;
	int handle (int e) override;
	void gfx_changed () { stamp = -1; follow_again (); }
private:
	void follow_again () { redraw (); }
	int resolve (const std::string &w) const;
};
