/*
 * Phantomas: la coleccion - extern.h
 * The script's EXTERN n runs do_extern_action (n).
 *   0  ENTERING GAME: %GAME (flag 0) = the game chosen in the menu, and
 *      the player in that game's ink
 */

void do_extern_action (unsigned char n) {
	if (n == 0) {
		flags [0] = ph_game;
		s_n = 0; s_c = 0x80 | ph_inks [ph_game]; spr_colour ();
	}
}
