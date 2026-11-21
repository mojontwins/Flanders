/*
 * TOTETE starter - hud.h
 * Rows 22-23 are yours. hud_draw () when a game starts; hud_life () each
 * time life changes (lives or energy).
 */

unsigned char *hud_lives_s = "LIVES";

void hud_draw (void) {
	t_row = 22; t_attr = 0x05;
	for (t_col = 0; t_col < 32; ++ t_col) {
		#asm
				ld  a, 95 - 32          ; "_"
				call pr_raw
		#endasm
	}
	t_row = 23; t_col = 24; t_attr = 0x47;
	sp_s = hud_lives_s; print_str ();
	hud_life ();
}

void hud_life (void) {
	t_row = 23; t_col = 30; t_num = life; t_attr = 0x46; print_num2 ();
}
