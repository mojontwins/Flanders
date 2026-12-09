/*
 * Phantomas: la coleccion - extern.h
 * The script's EXTERN n runs do_extern_action (n).
 *   0  ENTERING GAME: %GAME (flag 0) = the game chosen in the menu, and
 *      the player in that game's ink
 *   1  Luna, the white square: the password, typed (ENTER ends it):
 *      flag 3 (%PASSWORD) = 1 right, 2 wrong
 */

unsigned char *pw_word = "ESTETOSCOPIO";
unsigned char pw_buf [14];
unsigned char *pw_ask = "CLAVE:";
unsigned char *pw_blank = "                ";
/* the keyboard's half-rows (port FEFE, FDFE... 7FFE), 5 keys each */
unsigned char *pw_keys = "#ZXCVASDFGQWERT1234509876POIUY\rLKJH #MNB";
unsigned char pw_k, pw_n, pw_r, pw_b, pw_last;

/* the letter held now (0: none) */
unsigned char pw_read (void) {
	for (pw_r = 0; pw_r < 8; ++ pw_r) {
		pw_b = ~inport (((0xFF ^ (1 << pw_r)) << 8) | 0xFE) & 0x1F;
		for (pw_k = 0; pw_k < 5; ++ pw_k)
			if (pw_b & (1 << pw_k)) return pw_keys [pw_r * 5 + pw_k];
	}
	return 0;
}

void do_extern_action (unsigned char n) {
	if (n == 0) {
		flags [0] = ph_game;
		s_n = 0; s_c = 0x80 | ph_inks [ph_game]; spr_colour ();
	} else if (n == 1) {
		spr_hide_all ();
		t_attr = 0x47;
		for (t_row = 9; t_row < 13; ++ t_row) { t_col = 8; sp_s = pw_blank; print_str (); }
		t_row = 10; t_col = 9; sp_s = pw_ask; print_str ();
		sp_UpdateNow ();
		pw_n = 0; pw_last = 1;
		while (1) {
			wait_frame ();
			pw_k = pw_read ();
			if (pw_k == pw_last) continue;
			pw_last = pw_k;
			if (pw_k == '\r') break;
			if (pw_k < 'A' || pw_k > 'Z' || pw_n == 12) continue;
			pw_buf [pw_n ++] = pw_k; pw_buf [pw_n] = 0;
			t_attr = 0x46; t_row = 11; t_col = 10; sp_s = pw_buf; print_str ();
			sp_UpdateNow ();
		}
		flags [3] = 2;
		pw_buf [pw_n] = 0;
		for (pw_k = 0; pw_word [pw_k] == pw_buf [pw_k]; ++ pw_k)
			if (!pw_word [pw_k]) { flags [3] = 1; break; }
	}
}
