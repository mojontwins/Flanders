/*
 * TOTETE Studio - mapfile.h
 * gfx/map.txt as a model the graph editor changes: the rooms in order
 * (their number), each with its name, the room of rooms.txt it draws
 * ("uses"), its four exits (rooms, -1 none), fly, where the graph shows
 * it ("at X Y"), and the lines after it (its baddies, comments), kept as
 * they are. The start line and the lines before the first room are kept
 * too. Written back, every room line is "room N NAME L R U D [fly]
 * [uses DESIGN] at X Y".
 */
#pragma once
#include <string>
#include <vector>

enum { EX_L, EX_R, EX_U, EX_D };

struct MapRoom {
	std::string name, design;           // design "" = its own name
	int ex [4] = { -1, -1, -1, -1 };    // map indexes
	bool fly = false;
	int gx = 0, gy = 0;
	bool has_pos = false;
	std::vector<std::string> lines;     // baddies, comments: as they are
	const std::string &draws () const { return design.empty () ? name : design; }
};

class MapFile {
	std::vector<std::string> head;      // before the first room (not the start line)
public:
	std::vector<MapRoom> rooms;
	std::string start;                  // a room's name
	int start_x = 16, start_y = 16;
	std::string path, error;
	bool load (const std::string &path);
	bool save () const;
	int find (const std::string &name) const;
	void remove (int i);                // and every exit to it; later rooms move down
	std::string new_name (const std::string &base) const;
	void layout_missing ();             // rooms without "at": placed by their exits
};

int opposite (int side);
