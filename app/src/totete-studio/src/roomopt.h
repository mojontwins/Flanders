/*
 * TOTETE Studio - roomopt.h
 * Optimise a room's drawing: the same cells (tile and colour, over its
 * backdrop) with objects that take fewer bytes in the game (char 5, rect
 * and zigzag 7, pattern 7 or 5 when it is one copy). It draws big shapes
 * first and the details over them, with the tiles, zigzags and patterns
 * the room (and its backdrop) already use. Objects of tile 255 (invisible
 * walls) stay, at the end, when nothing drawn after them covers them.
 */
#pragma once
#include "rooms.h"
#include <vector>

/* the bytes the objects take in the game */
int room_objects_bytes (const std::vector<RoomObj> &o);

/* room `room` of `set` optimised into `out`; false (out untouched) if it
   can't be made smaller */
bool room_optimise (const RoomSet &set, int room, std::vector<RoomObj> &out);
