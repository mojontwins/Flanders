/*
 * LA FABRICA - config.h
 * The game's settings (TOTETE). The tools read the numbers here too (one
 * #define per line, a number or a "string").
 */

#define GAME_NAME       "LA FABRICA" // the name on the tape (10 letters)

/* the player */
#define PLAYER_MODE     1            // 1 Phantomas (high and long jumps), 2 free
#define PLAYER_INK      7            // its ink (+ 64 BRIGHT)
#define TURN_FIRST      1            // mode 1: the other way only turns first
#define JUMP_HEIGHT     34
#define JUMP_LENGTH     48
#define AIR_CONTROL     0
#define AIR_SPEED       1
#define FALL_KILLS      0            // the shaft is a long way down: falls never kill
#define WALK_SPEED      2
#define FLY_SPEED       2

/* damage */
#define DAMAGE_MODE     1            // 1 lives, 2 energy
#define LIVES           9
#define ON_HIT          1            // back where you came into the room
#define FLICKER_FRAMES  50
#define ENERGY          99
#define ENERGY_DRAIN    2

/* the baddies */
#define MAX_ENEMIES     4

/* tiles (gfx/tiles.txt) */
#define CONVEYOR_SPEED  1
#define CRUMBLE_FRAMES  6
#define ANIM_SPEED      4
#define ANIM_MAX        40

/* keys (Sinclair and Kempston too, if 1) */
#define KEY_LEFT        'o'
#define KEY_RIGHT       'p'
#define KEY_JUMP        'q'
#define KEY_JUMP2       'a'
#define KEY_FIRE        ' '
#define SINCLAIR        1
#define KEMPSTON        1

/* memory */
#define COMPRESS_ROOMS  1

/* looks */
#define BORDER_COLOUR   0
#define TEXT_ATTR       0x47

/* set in TOTETE Studio */
#define PLAYER_HIT_X    4
#define PLAYER_HIT_Y    4
#define PLAYER_HIT_W    12
#define PLAYER_HIT_H    12

/* set in TOTETE Studio */
#define BADDIE_HIT_X    4
#define BADDIE_HIT_Y    4
#define BADDIE_HIT_W    12
#define BADDIE_HIT_H    12
