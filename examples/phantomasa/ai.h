/* made by design/build.py from design/ai.txt: weights of the actions
   (wait approach retreat punch crouch ckick jump jumpin jumpback) for distance x her state */
unsigned char ai_w [] = {
	0, 0, 1, 5, 2, 3, 0, 1, 0,
	1, 0, 2, 0, 0, 3, 0, 4, 0,
	0, 0, 1, 7, 1, 0, 0, 0, 0,
	0, 0, 0, 3, 2, 3, 0, 0, 1,
	1, 6, 0, 0, 0, 0, 0, 3, 0,
	1, 2, 0, 0, 0, 0, 0, 5, 0,
	3, 0, 1, 0, 2, 0, 0, 0, 0,
	0, 4, 0, 0, 0, 0, 0, 2, 0,
	1, 8, 0, 0, 0, 0, 0, 1, 0,
	0, 6, 0, 0, 0, 0, 0, 2, 0,
	2, 3, 0, 0, 0, 0, 0, 0, 0,
	0, 6, 0, 0, 0, 0, 0, 0, 0,
};
unsigned char ai_react [] = { 7, 5, 3 };
