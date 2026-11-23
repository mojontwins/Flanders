/*
 * TOTETE starter (CPC) - config.h
 * The game's settings. The tools read the numbers here too (one #define
 * per line, a number or a "string").
 */

#define TARGET_CPC      1            // an Amstrad CPC game (set when it was made)
#define GAME_NAME       "STARTER"    // the name on the tape (16 letters)

/* the player */
#define PLAYER_MODE     1            // 1 Phantomas (high and long jumps), 2 free
#define TURN_FIRST      1            // mode 1: the other way only turns first
#define JUMP_HEIGHT     34           // mode 2: the jump, pixels up
#define JUMP_LENGTH     48           // mode 2: pixels across
#define AIR_CONTROL     0            // 1: left / right steer in the air
#define AIR_SPEED       1            // ... pixels a frame
#define FALL_KILLS      0            // a fall this many pixels kills (0 never)
#define WALK_SPEED      2
#define FLY_SPEED       2

/* damage */
#define DAMAGE_MODE     1            // 1 lives, 2 energy
#define LIVES           5
#define ON_HIT          1            // lives: 1 back where you came in, 2 flicker where you are
#define FLICKER_FRAMES  50
#define ENERGY          99           // energy: what you start with
#define ENERGY_DRAIN    2            // ... and lose a frame while hurt

/* the baddies */
#define MAX_ENEMIES     3            // in a room, 1-7

/* keys (and the joystick) */
#define KEY_LEFT        'o'
#define KEY_RIGHT       'p'
#define KEY_JUMP        'q'
#define KEY_JUMP2       'a'          // mode 1 the long jump; flying: down
#define KEY_FIRE        ' '

/* looks */
#define BORDER_COLOUR   0            // a pen (0-15)
