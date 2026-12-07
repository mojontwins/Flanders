/*
 * PHANTOMASA - hud.h
 * Rows 22-23, as in 1993: the round's hint on the left (the script
 * writes it), VIDAS on the right of row 23.
 */

unsigned char *hud_lives_s = "VIDAS:";

/* rows 22-23 blank, then the lives */
void hud_draw (void) {
	t_attr = 0x07;
	for (t_row = 22; t_row < 24; ++ t_row)
		for (t_col = 0; t_col < 32; ++ t_col) {
			#asm
					xor a
					call pr_raw
			#endasm
		}
	t_row = 23; t_col = 24; t_attr = 0x04; sp_s = hud_lives_s; print_str ();
	hud_life ();
}

void hud_life (void) {
	t_row = 23; t_col = 30; t_num = life; t_attr = 0x04; print_num2 ();
}
