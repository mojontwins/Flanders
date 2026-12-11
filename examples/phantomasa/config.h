/*
 * PHANTOMASA - config.h
 * The game's settings (TOTETE). The tools read the numbers here too (one
 * #define per line, a number or a "string").
 */

#define GAME_NAME       "PHANTOMASA" // the name on the tape (10 letters)

/* the player: the 1993 game moved a cell a loop, up, down and across */
#define PLAYER_MODE     2            // free jumps
#define PLAYER_INK      7
#define JUMP_HEIGHT     48           // 6 cells up, as in 1993
#define JUMP_LENGTH     0
#define JUMP_RISE       2            // straight up, a cell every 4 frames
#define JUMP_HOVER      1            // a bump does not end the jump
#define AIR_CONTROL     1            // and steering all the way
#define AIR_SPEED       2
#define FALL_SPEED      2            // falls as fast as it rises
#define FALL_KILLS      0
#define WALK_SPEED      2
#define FLY_SPEED       2

/* damage */
#define DAMAGE_MODE     1            // lives
#define LIVES           5
#define ON_HIT          1            // back to the start of the round
#define FLICKER_FRAMES  25
#define ENERGY          99
#define ENERGY_DRAIN    2

/* the baddies (the platforms, the bonus balls) */
#define MAX_ENEMIES     2
#define PLAYER_HIT_X    2
#define PLAYER_HIT_Y    0
#define PLAYER_HIT_W    12
#define PLAYER_HIT_H    16

/* tiles (gfx/tiles.txt) */
#define ANIM_SPEED      6
#define ANIM_MAX        12
#define PUSH_BLOCKS     1
#define PUSH_DELAY      4
#define PUSH_AIR        1            // jumping against a crate pushes it too
#define PUSH_FALL       0            // in 1993 they stayed in the air

/* keys: O P walk, Q jump, H gives up the round (a life) */
#define KEY_LEFT        'o'
#define KEY_RIGHT       'p'
#define KEY_JUMP        'q'
#define KEY_JUMP2       'a'
#define KEY_FIRE        'h'
#define SINCLAIR        1
#define KEMPSTON        1

/* memory */
#define COMPRESS_ROOMS  1
#define MSPRITES        2            // the fight: the fighters are metasprites (engine/msprite.h)

/* looks */
#define BORDER_COLOUR   0
#define TEXT_ATTR       0x47
