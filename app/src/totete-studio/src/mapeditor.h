/*
 * TOTETE Studio - mapeditor.h
 * The room graph: the rooms of map.txt as nodes (a picture of each), the
 * exits as links between their sides.
 *   drag a side's handle to another room   an exit that way (one way);
 *                                          with Shift, both ways
 *   drag a room                            move it      click: select it
 *   double click a room                    edit it      DEL: delete
 *   right click                            room menu (start, fly, rename,
 *                                          duplicate, delete) or Add here
 *   wheel, + / -, Home                     zoom, fit     drag empty: pan
 *   Ctrl+Z                                 undo
 * A side has one way out; a room may be reached by several. Saving writes
 * map.txt (and rooms.txt for new rooms); renamed and renumbered rooms are
 * changed in the script too.
 */
#pragma once
#include "editors.h"
#include "mapfile.h"
#include "rooms.h"
#include <map>
#include <functional>

class GraphCanvas;

class MapEditor : public Editor {
	friend class GraphCanvas;
	GraphCanvas *canvas;
	Fl_Widget *b_add, *b_zin, *b_zout, *b_fit, *b_undo, *hint;
	std::string map_path, rooms_path, tiles_path, script_path;
	MapFile map;
	RoomSet rooms;
	bool modified = false, rooms_modified = false;
	std::vector<std::string> loaded_names;          // by number, as loaded
	std::map<std::string, std::string> renamed;     // first name -> now
	struct Snap { std::vector<MapRoom> rooms; std::string start; std::vector<RoomDesign> designs; };
	std::vector<Snap> undo_stack;
	void snapshot ();
	void touch ();                                  // something changed
	void update_script ();
public:
	std::function<void (const std::string &room)> open_room;
	MapEditor (int x, int y, int w, int h, const std::string &project_dir);
	bool dirty () const override { return modified; }
	bool save () override;
	void reload () override;
	bool autosave () const override { return true; }
	void activated () override;
	long long st_map = 0, st_rooms = 0;  // the files as last read or written
	bool fitted = false;
	void gfx_changed () override;
	void relabel () override;
	void theme_changed () override;
	const std::string &file () const override { return map_path; }
	/* actions (the canvas and the menus use them) */
	void add_room (int wx, int wy);
	void delete_room (int i);
	void rename_room (int i);
	void copy_as_backdrop (int i);
	void test_move (const std::string &room, int gx, int gy);
	void optimise_all ();               // every drawing in fewer bytes
	int do_optimise_all ();             // how many it changed (last_optimised: bytes saved)
	int last_optimised = 0;
	bool do_backdrop (int i, const char *name);      // its drawing -> a new backdrop "bg NAME"
	void duplicate_room (int i);
	void set_start (int i);
	void toggle_fly (int i);
	void link (int from, int side, int to, bool both);
	void unlink (int from, int side, bool both);
	void undo ();
	void test_link (const std::string &a, int side, const std::string &b, bool both);
	void test_add () { add_room (40, 200); }
	void do_rename (int i, const char *name);
	void do_delete (int i, bool drawing = false);   // drawing: its design in rooms.txt too
	int find (const std::string &n) const { return map.find (n); }
};
