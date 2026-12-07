/*
 * PHANTOMASA - ending.h
 * ending_won () after WIN GAME, ending_over () when the lives run out.
 */

unsigned char *en_won1 = "PERFECTO.";
unsigned char *en_won2 = "PHANTOMASA LO HA CONSEGUIDO.";
unsigned char *en_over = "GAME OVER";

void ending_won (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	t_row = 9; t_col = 11; t_attr = 0x46; sp_s = en_won1; type_text ();
	t_row = 11; t_col = 2; t_attr = 0x47; sp_s = en_won2; type_text ();
	sfx_play_wait (SFX_WIN);
	wait_key ();
}

void ending_over (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	t_row = 10; t_col = 11; t_attr = 0x47; sp_s = en_over; type_text ();
	wf_n = 50; wait_frames ();
	wait_key ();
}
