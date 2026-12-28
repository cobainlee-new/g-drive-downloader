/* pictures to try the App with: make_pictures <folder> */
#include <SDL.h>
#include <SDL_image.h>
#include <stdio.h>
static void make(const char *dir, const char *name, int w, int h, Uint32 a, Uint32 b, int jpeg)
{
	char path[600];
	int x, y;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			int dx = x - w / 2, dy = y - h / 2, ring = dx * dx + dy * dy < h / 3 * (h / 3);
			((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x] = 0xff000000 | (ring ? b : x < w / 20 || x >= w - w / 20 ? 0xffffff : a);
		}
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (jpeg ? IMG_SaveJPG(s, path, 90) : IMG_SavePNG(s, path))
		printf("%s: %s\n", path, SDL_GetError());
	SDL_FreeSurface(s);
}
/* an overlay: sides of a colour, `in` (ARGB) between them */
static void overlay(const char *dir, const char *name, int w, int h, Uint32 in)
{
	char path[600];
	int x, y;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x] = x >= w / 8 && x < w - w / 8 ? in : (x / (w / 32) + y / (h / 18)) % 2 ? 0xffe07020 : 0xff602080;
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (IMG_SavePNG(s, path))
		printf("%s: %s\n", path, SDL_GetError());
	SDL_FreeSurface(s);
}
int main(int argc, char **argv)
{
	const char *d = argv[1];
	make(d, "red.png", 500, 500, 0xb02020, 0xffc040, 0);
	make(d, "green.jpg", 600, 600, 0x208040, 0xe0ffe0, 1);
	make(d, "blue.png", 400, 400, 0x2040b0, 0x80d0ff, 0);
	make(d, "old.jpg", 226, 226, 0x606060, 0xa0a0a0, 1);
	make(d, "default.png", 226, 226, 0x101018, 0x6040c0, 0);
	make(d, "big.jpg", 3000, 2000, 0x802080, 0xffa0ff, 1);
	overlay(d, "frame.png", 1280, 720, 0);
	overlay(d, "solid.png", 1280, 720, 0xff305030);
	overlay(d, "wide.png", 4000, 2250, 0x40ff0000);
	return 0;
}
