/* every key of the keyboard: is it in the font, and does text_bits() draw it in every size the App writes in? Usage: test_keys font.ttf */
#define main app_main
#include "../ui.c"
#undef main
int main(int argc, char **argv)
{
	int p, s, r, c, k, bad = 0, n = 0;
	static const int sizes[] = { 30, 18, 20, 22, 24, 26, 28, 32, 34, 36 };	/* 30: the keys and the field */
	font_data = read_file(argv[1], NULL);
	if (!font_data || !stbtt_InitFont(&font, font_data, 0))
		return 2;
	for (p = 0; p < KB_PAGES; p++)
		for (s = 0; s < 2; s++)
			for (r = 0; r < KB_ROWS; r++)
				for (c = 0; c < KB_COLS; c++) {
					const char *t = kb_pages[p][s][r][c];
					const unsigned char *u = (const unsigned char *)t;
					int code = utf8_next(&u);
					n++;
					if (stbtt_FindGlyphIndex(&font, code) == 0) {
						printf("NOT IN THE FONT page %d shift %d: %s\n", p, s, t);
						bad++;
						continue;
					}
					for (k = 0; k < 10; k++) {
						int w, h, left_out;
						free(text_bits(t, sizes[k], &w, &h, &left_out));
						if (left_out) {
							printf("LEFT OUT at %d px, page %d shift %d: %s\n", sizes[k], p, s, t);
							bad++;
						}
					}
				}
	printf("%d keys, %d wrong\n", n, bad);
	return bad != 0;
}
