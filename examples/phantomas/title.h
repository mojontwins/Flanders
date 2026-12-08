/*
 * Phantomas: la coleccion - title.h
 * The menu: the six games, 1-6, while Phantomas walks along row 19.
 * ph_game (hud.h) is the one chosen; EXTERN 0 (extern.h) hands it to the
 * script.
 */

unsigned char ph_k;
unsigned char *m_lines [] = {
	"LOKO SOFT PRESENTA",
	"P H A N T O M A S",
	"LA COLECCION 1991-1992",
	"O P ANDAR  Q SALTO ALTO",
	"A SALTO LARGO  O 67890 KEMPSTON",
	"REMAKE CON TOTETE"
};

/* the string sp_s centred on row t_row */
void ph_centre (void) {
	gp = sp_s; gi = 0;
	while (*gp ++) ++ gi;
	t_col = 16 - (gi >> 1);
	print_str ();
}

void title (void) {
	spr_hide_all ();
	t_attr = 0x07; cls_all ();
	t_attr = 0x45; t_row = 1; sp_s = m_lines [0]; ph_centre ();
	t_attr = 0x46; t_row = 3; sp_s = m_lines [1]; ph_centre ();
	t_attr = 0x44; t_row = 5; sp_s = m_lines [2]; ph_centre ();
	for (gi = 0; gi < 6; ++ gi) {
		t_row = 7 + (gi << 1); t_col = 5;
		t_attr = 0x47; t_tile = 17 + gi; put_raw ();      /* "1".. */
		t_col = 7; t_attr = 0x05;
		sp_s = ph_names [gi]; print_str ();
	}
	t_attr = 0x03; t_row = 20; sp_s = m_lines [3]; ph_centre ();
	t_row = 21; sp_s = m_lines [4]; ph_centre ();
	t_attr = 0x01; t_row = 23; sp_s = m_lines [5]; ph_centre ();

	/* Phantomas walks along row 19 while you choose */
	s_n = 0; s_c = 0x87; spr_colour ();
	px = 0; pfacing = 0; pframe = 0;
	while (1) {
		wait_frame ();
		++ frame_ct;
		if (pfacing == 0) {
			px += 2; if (px >= 240) pfacing = 6;
		} else {
			px -= 2; if (px == 0) pfacing = 0;
		}
		pframe = (pframe + 1) & 7;
		s_f = pfacing + walk_anim [pframe]; s_x = px; s_y = 144;
		spr_put ();
		sp_UpdateNow ();
		/* keys 1-5: port F7FE bits 0-4; 6: EFFE bit 4 */
		ph_k = ~inport (0xF7FE) & 0x1F;
		if (ph_k) {
			ph_game = 0;
			while (!(ph_k & 1)) { ph_k >>= 1; ++ ph_game; }
			break;
		}
		if (~inport (0xEFFE) & 0x10) { ph_game = 5; break; }
	}
	spr_hide_all ();
	rnd_seed = 0x5A3C + frame_ct;
}
