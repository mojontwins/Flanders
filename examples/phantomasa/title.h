/*
 * PHANTOMASA - title.h
 * title () until a key is pressed; then the game starts.
 */

unsigned char *ti_name = "PHANTOMASA";
unsigned char *ti_by = "LOKO SOFT  1993";
unsigned char *ti_keys = "O P  ANDAR     Q  SALTAR||H    REINTENTAR (UNA VIDA)";
unsigned char *ti_press = "PULSA UNA TECLA";

void title (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	/* the 1993 portrait (tiles 86-93, 2 x 4) */
	t_tile = 86; t_attr = 0x46;
	for (t_row = 3; t_row < 7; ++ t_row)
		for (t_col = 15; t_col < 17; ++ t_col) { put_raw (); ++ t_tile; }
	t_row = 9; t_col = 11; t_attr = 0x46; sp_s = ti_name; print_str ();
	t_row = 11; t_col = 8; t_attr = 0x05; sp_s = ti_by; print_str ();
	t_row = 15; t_col = 3; t_attr = 0x47; sp_s = ti_keys; print_str ();
	t_row = 21; t_col = 8; t_attr = 0xC4; sp_s = ti_press; print_str ();
	sp_UpdateNow ();
	#ifdef HAS_TITLE_SONG
		bt_loop (title_song);
	#else
		wait_key ();
	#endif
	rnd_seed = 0x5A3C + frame_ct;
}
