/*
 * LA FABRICA - title.h
 * title () until a key is pressed; then the game starts. The name in the
 * Spectrum's block graphics (tiles 152-167, kept by gfx/tiles.txt).
 */

unsigned char ti_logo [] = {
	167, 152, 152, 152, 157, 162, 152, 152, 167, 167, 167, 152, 157, 162, 152, 167, 167, 152, 157, 167, 162, 152, 167, 167, 167, 152, 157, 167, 162, 152, 167, 152, 167, 152, 152, 157, 162, 157, 162, 152, 167, 152, 152, 157, 162, 157, 162, 167, 152, 167, 157, 162, 157, 162, 152, 167, 152, 157, 162, 152, 152, 167, 152, 167, 167, 152, 152, 157, 167, 167, 162, 152, 167, 167, 152, 157, 167, 167, 162, 167, 167, 152, 157, 167, 162, 152, 152, 167, 152, 157, 162, 152, 152, 167, 167, 167, 167, 152, 152, 157, 162, 157, 162, 152, 167, 152, 152, 157, 162, 157, 162, 167, 152, 167, 157, 167, 162, 152, 152, 167, 152, 157, 162, 152, 152, 167, 152, 167, 167, 167, 167, 157, 162, 157, 162, 152, 167, 152, 152, 157, 162, 157, 162, 167, 167, 152, 157, 162, 157, 162, 167, 167, 167, 152, 157, 167, 162, 167, 152, 167
};
unsigned char *ti_sub = "A CITY THAT RUNS ITSELF";
unsigned char *ti_story = "FOUR TREASURES ARE LOST IN|THE AUTOMATIC FACTORY.|BRING THEM BACK, PHANTOMAS.";
unsigned char *ti_keys = "O P  WALK     Q  HIGH JUMP||A    LONG JUMP||SINCLAIR AND KEMPSTON TOO";
unsigned char *ti_press = "PRESS A KEY";

void title (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	gp = ti_logo;
	for (t_row = 2; t_row < 7; ++ t_row)
		for (t_col = 0; t_col < 32; ++ t_col) {
			t_tile = *gp ++;
			t_attr = t_row < 4 ? 0x46 : 0x42;
			put_raw ();
		}
	t_row = 8; t_col = 4; t_attr = 0x05; sp_s = ti_sub; print_str ();
	t_row = 11; t_col = 2; t_attr = 0x07; sp_s = ti_story; print_str ();
	t_row = 15; t_col = 3; t_attr = 0x45; sp_s = ti_keys; print_str ();
	t_row = 21; t_col = 10; t_attr = 0xC6; sp_s = ti_press; print_str ();
	sp_UpdateNow ();
	#ifdef HAS_TITLE_SONG
		bt_loop (title_song);
	#else
		wait_key ();
	#endif
	rnd_seed = 0x5A3C + frame_ct;
}
