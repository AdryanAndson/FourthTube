#pragma once
#include <string>
#include "types.hpp"
#include "ui/draw/pixel_atlas.hpp"

// The pixel art look. Everything here is made of flat rectangles and icons from one tiny texture shared with
// `var_square_image`, so the GPU can draw it all in one batch.

#define PIXEL_INK 0xFF38161B // text on the bright colors below
#define PIXEL_CORAL 0xFF4A6BFF
#define PIXEL_MINT 0xFFC3E07F
#define PIXEL_AMBER 0xFF61C8FF
#define PIXEL_VIOLET 0xFFFF8CB4
#define PIXEL_SKY 0xFFE8D38F
#define PIXEL_ROSE 0xFFA38FFF

// called once after the atlas is loaded
void Pixel_init(C2D_Image atlas);

// rectangle with stepped corners
void Pixel_box(u32 color, int x, int y, int width, int height, int step = 2);
// the same with a darker bottom edge, for things that can be pressed
void Pixel_button(u32 color, int x, int y, int width, int height, int step = 2);
// `scale` : 1 -> 12x12, 2 -> 24x24
void Pixel_icon(PixelIcon icon, u32 color, int x, int y, int scale = 1);
// cover the corners of an image so that they look stepped too
void Pixel_corners(u32 color, int x, int y, int width, int height, int step = 2);

// Text made of bitmap glyphs that are never scaled. `c` is a UTF-8 character packed in a u32, `size` as in Draw().
// Only Latin characters are available, the others are drawn by external_font.cpp.
bool Pixel_font_has(u32 c);
float Pixel_font_width(u32 c, float size);
// returns the advance width
float Pixel_font_draw(u32 c, float size, float x, float y, u32 color);

void Pixel_status_bar();
void Pixel_now_playing(const std::string &title, const std::string &author, float progress);

struct PixelPlayerBar {
	bool loading;
	bool playing;
	bool grabbed;
	float progress;
	std::string time;
	std::string duration;
	float bar_x_l;
	float bar_x_r;
	float time_width;
};
void Pixel_player_bar(const PixelPlayerBar &bar, int y, int height);
