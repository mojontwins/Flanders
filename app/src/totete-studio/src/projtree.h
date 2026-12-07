/*
 * TOTETE Studio - projtree.h
 * What a project folder holds, as the tree shows it: each entry is an
 * Item (what it is, its file, and which part of the file).
 */
#pragma once
#include <string>
#include <vector>
#include <memory>

enum ItemKind {
	IK_FOLDER,          // a heading: opens nothing
	IK_CONFIG,          // config.h (the form: phase 3; text for now)
	IK_MAP,             // the room graph of map.txt (phase 4)
	IK_ROOM,            // a room of map.txt (the room editor: phase 5)
	IK_BACKDROP,        // a "bg ..." room of rooms.txt
	IK_IMAGE,           // tiles.png, sprites.png (the pixel editor: phase 7)
	IK_SFX,             // an effect of sound/sfx.txt (phase 6)
	IK_MUSIC,           // sound/title.txt (phase 6)
	IK_STORY,           // gfx/stories.txt: a story, a screen, a figure (storyeditor.h)
	IK_TEXT             // any text file: the text editor
};

struct Item {
	ItemKind kind;
	std::string label;  // shown in the tree (not translated: names from files)
	std::string path;   // the file it lives in
	std::string arg;    // the room, effect... in that file
	int number = -1;    // a room's number in map.txt
};

struct ProjectTree {
	std::string dir, name;
	bool cpc = false;                   // an Amstrad CPC game
	std::vector<std::unique_ptr<Item>> items;
	/* the tree, as paths for Fl_Tree: "Map/Rooms/03 cave" -> item */
	std::vector<std::pair<std::string, Item *>> entries;
	void scan (const std::string &dir);
};

/* the text file behind an item (config.h, map.txt...) */
std::string item_text_file (const Item &it);
