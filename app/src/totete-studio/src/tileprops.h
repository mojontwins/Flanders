/*
 * TOTETE Studio - tileprops.h
 * gfx/tiles.txt: what some tiles do (conveyors, crumbling, animated) and
 * the tiles kept for the C code. The pixel editor edits it for the tile
 * selected; the room editor shows it over the solid cells (K).
 *
 *   conveyor_left TILE...  conveyor_right TILE...
 *   crumble TILE FRAME...  anim TILE FRAME...  keep TILE | FIRST-LAST
 *   push TILE (a 2x2 block: TILE..TILE+3; one a game)
 *
 * Saving rewrites the file in that order; the comment lines at its top
 * stay, the rest of the comments go.
 */
#pragma once
#include <string>
#include <vector>

struct TileProps {
	enum { NONE = 0, CONV_LEFT = 1, CONV_RIGHT = 2, CRUMBLE = 3, PUSH = 4 };  // PUSH: top left of a 2x2 push block
	int kind [256] = {};                    // NONE, CONV_LEFT, CONV_RIGHT, CRUMBLE, PUSH
	int push_part (int t) const;            // 0-3: which tile of the push block, -1 none
	std::vector<int> crumble [256];         // crumble: its frames
	std::vector<int> anim [256];            // anim: its frames
	std::vector<std::string> keep;          // "152-167", "200"...
	std::vector<std::string> header;        // the comments at the top
	bool load (const std::string &path);    // false: no file (all empty)
	bool save (const std::string &path) const;
	bool any (int t) const { return kind [t] || !anim [t].empty (); }
	static std::vector<int> parse_list (const std::string &s);   // "206 207, 208" -> numbers
	static std::string list_text (const std::vector<int> &v);
};
