/*
 * LA FABRICA - hud.h
 * Rows 22-23. The script draws the four treasures (dark until found) at
 * columns 1-11 and the three keys at 14-18; here: the name and the lives.
 */

unsigned char *hud_name = "LA FABRICA";
unsigned char *hud_lives_s = "LIVES";

void hud_draw (void) {
	t_row = 22; t_col = 21; t_attr = 0x46;
	sp_s = hud_name; print_str ();
	t_row = 23; t_col = 21; t_attr = 0x07;
	sp_s = hud_lives_s; print_str ();
	hud_life ();
}

void hud_life (void) {
	t_row = 23; t_col = 29; t_num = life; t_attr = 0x47; print_num2 ();
}
