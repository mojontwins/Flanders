/*
 * PHANTOMASA - title.h
 * title () until a key is pressed; then the game starts. The screen is
 * JLCG's design/screens/title.png (a story: design/stories.py).
 */

void title (void) {
	story_play (ST_TITLE);
	#ifdef HAS_TITLE_SONG
		bt_loop (title_song);
	#else
		wait_key ();
	#endif
	rnd_seed = 0x5A3C + frame_ct;
}
