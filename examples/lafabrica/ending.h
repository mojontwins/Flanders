/*
 * LA FABRICA - ending.h
 * ending_won () after WIN GAME, ending_over () when the lives run out.
 * Then the title again.
 */

unsigned char *en_won1 = "THE WATCH, THE CROWN,";
unsigned char *en_won2 = "THE DIAMOND AND THE DEEDS:";
unsigned char *en_won3 = "THE FACTORY STOPS.";
unsigned char *en_won4 = "THE CITY SLEEPS AT LAST.";
unsigned char *en_won5 = "WELL DONE, PHANTOMAS!";
unsigned char *en_over = "GAME OVER";

void ending_won (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_area ();
	t_row = 5; t_col = 5; t_attr = 0x46; sp_s = en_won1; type_text ();
	t_row = 7; t_col = 3; sp_s = en_won2; type_text ();
	t_row = 10; t_col = 7; t_attr = 0x45; sp_s = en_won3; type_text ();
	t_row = 12; t_col = 4; sp_s = en_won4; type_text ();
	t_row = 16; t_col = 5; t_attr = 0x47; sp_s = en_won5; type_text ();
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
