/*
 * Phantomas: la coleccion - hud.h
 * Rows 22-23: a line, the game's name and the lives. (hud.h comes first
 * of the game's files: the games' names and inks are here.)
 */

unsigned char ph_game;                  /* the game chosen in the menu, 0-5 */
unsigned char *ph_names [] = {
	"EN EL PAIS BRUJIL",
	"EN LA LUNA",
	"CINCO (VERSION 1)",
	"CINCO (VERSION 2)",
	"INFINITO (VERSION 1)",
	"INFINITO (VERSION 3)",
};
unsigned char ph_inks [] = { 1, 7, 5, 7, 7, 7 };

unsigned char *hud_vidas = "VIDAS";

void hud_draw (void) {
	t_row = 22; t_attr = 0x05;
	for (t_col = 0; t_col < 32; ++ t_col) {
		#asm
				ld  a, 95 - 32          ; "_"
				call pr_raw
		#endasm
	}
	t_row = 23; t_col = 0; t_attr = 0x46;
	sp_s = ph_names [ph_game]; print_str ();
	t_row = 23; t_col = 24; t_attr = 0x47;
	sp_s = hud_vidas; print_str ();
	hud_life ();
}

void hud_life (void) {
	t_row = 23; t_col = 30; t_num = life; t_attr = 0x46; print_num2 ();
}
