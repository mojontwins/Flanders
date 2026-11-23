/*
 * TOTETE starter - ending.h
 * ending_won () after WIN GAME, ending_over () when the lives or the
 * energy run out (or GAME OVER). Then the title again.
 */

unsigned char *en_won = "WELL DONE!";
unsigned char *en_over = "GAME OVER";

void ending_won (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_area ();
	t_row = 10; t_col = 11; t_attr = 0x46; sp_s = en_won; type_text ();
	sfx_play_wait (SFX_WIN);
	wait_key ();
}

void ending_over (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_area ();
	t_row = 10; t_col = 11; t_attr = 0x42; sp_s = en_over; type_text ();
	wf_n = 50; wait_frames ();
	wait_key ();
}
