/*
 * TOTETE demo - title.h
 * title () until a key is pressed; then the game starts.
 */

unsigned char *ti_name = "T O T E T E";
unsigned char *ti_keys = "O P MOVE   Q A JUMP|SPACE ACTION";
unsigned char *ti_press = "PRESS A KEY";

void title (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	t_row = 6; t_col = 10; t_attr = 0x46; sp_s = ti_name; print_str ();
	t_row = 12; t_col = 6; t_attr = 0x07; sp_s = ti_keys; print_str ();
	t_row = 18; t_col = 10; t_attr = 0x45; sp_s = ti_press; print_str ();
	sp_UpdateNow ();
	wait_key ();
	rnd_seed = 0x5A3C + frame_ct;
}
