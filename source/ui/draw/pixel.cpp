#include "headers.hpp"
#include "ui/colors.hpp"
#include "ui/draw/pixel.hpp"
#include <cstdio>

static C2D_Image icon_image[sizeof(PIXEL_ICON_POS) / sizeof(PIXEL_ICON_POS[0])];
static Tex3DS_SubTexture icon_subtex[sizeof(PIXEL_ICON_POS) / sizeof(PIXEL_ICON_POS[0])];
static Tex3DS_SubTexture solid_subtex;

static Tex3DS_SubTexture atlas_region(int x, int y, int width, int height) {
	Tex3DS_SubTexture res;
	res.width = width;
	res.height = height;
	res.left = (float)x / PIXEL_ATLAS_WIDTH;
	res.right = (float)(x + width) / PIXEL_ATLAS_WIDTH;
	res.top = 1.0f - (float)y / PIXEL_ATLAS_HEIGHT;
	res.bottom = 1.0f - (float)(y + height) / PIXEL_ATLAS_HEIGHT;
	return res;
}
void Pixel_init(C2D_Image atlas) {
	C3D_TexSetFilter(atlas.tex, GPU_NEAREST, GPU_NEAREST);
	solid_subtex = atlas_region(4, 4, 4, 4);
	var_square_image[0].tex = atlas.tex;
	var_square_image[0].subtex = &solid_subtex;
	for (size_t i = 0; i < sizeof(PIXEL_ICON_POS) / sizeof(PIXEL_ICON_POS[0]); i++) {
		icon_subtex[i] = atlas_region(PIXEL_ICON_POS[i][0], PIXEL_ICON_POS[i][1], PIXEL_ICON_SIZE, PIXEL_ICON_SIZE);
		icon_image[i].tex = atlas.tex;
		icon_image[i].subtex = &icon_subtex[i];
	}
}

static inline void rect(u32 color, int x, int y, int width, int height) {
	if (width > 0 && height > 0) {
		Draw_texture(var_square_image[0], color, x, y, width, height);
	}
}
void Pixel_box(u32 color, int x, int y, int width, int height, int step) {
	rect(color, x + step, y, width - step * 2, height);
	rect(color, x, y + step, step, height - step * 2);
	rect(color, x + width - step, y + step, step, height - step * 2);
}
void Pixel_button(u32 color, int x, int y, int width, int height, int step) {
	Pixel_box(color, x, y, width, height, step);
	rect(0x38000000, x + step, y + height - 2, width - step * 2, 2);
	rect(0x20FFFFFF, x + step, y, width - step * 2, 1);
}
void Pixel_icon(PixelIcon icon, u32 color, int x, int y, int scale) {
	Draw_texture(icon_image[(int)icon], color, x, y, PIXEL_ICON_SIZE * scale, PIXEL_ICON_SIZE * scale);
}
void Pixel_big_icon(PixelBigIcon icon, u32 color, int x, int y) {
	Tex3DS_SubTexture subtex =
	    atlas_region(PIXEL_BIG_ICON_X((int)icon), PIXEL_BIG_ICON_Y, PIXEL_BIG_ICON_SIZE, PIXEL_BIG_ICON_SIZE);
	C2D_Image image = {var_square_image[0].tex, &subtex};
	Draw_texture(image, color, x, y, PIXEL_BIG_ICON_SIZE, PIXEL_BIG_ICON_SIZE);
}
void Pixel_corners(u32 color, int x, int y, int width, int height, int step) {
	rect(color, x, y, step, step);
	rect(color, x + width - step, y, step, step);
	rect(color, x, y + height - step, step, step);
	rect(color, x + width - step, y + height - step, step, step);
}

static int glyph_index(u32 c) {
	if (c >= 0x20 && c < 0x7F) {
		return c - 0x20;
	}
	if ((c >> 8) == 0xC2 || (c >> 8) == 0xC3) { // U+0080 ~ U+00FF
		int code = ((c >> 8) & 3) << 6 | (c & 0x3F);
		return code >= 0xA0 ? 95 + code - 0xA0 : -1;
	}
	if ((c >> 16) == 0xE2) {
		u32 code = 0x2000 | (c >> 8 & 0x3F) << 6 | (c & 0x3F);
		for (size_t i = 0; i < sizeof(PIXEL_EXTRA_CHARS) / sizeof(PIXEL_EXTRA_CHARS[0]); i++) {
			if (PIXEL_EXTRA_CHARS[i] == code) {
				return 191 + i;
			}
		}
	}
	return -1;
}
static int font_index(float size) { return size < 0.475f ? 0 : size < 0.53f ? 1 : size < 0.58f ? 2 : 3; }
bool Pixel_font_has(u32 c) { return glyph_index(c) != -1; }
float Pixel_font_width(u32 c, float size) {
	int index = glyph_index(c);
	return index == -1 ? 0 : PIXEL_GLYPHS[font_index(size)][index].advance;
}
float Pixel_font_draw(u32 c, float size, float x, float y, u32 color) {
	int index = glyph_index(c);
	if (index == -1) {
		return 0;
	}
	const PixelGlyph &glyph = PIXEL_GLYPHS[font_index(size)][index];
	if (glyph.width) {
		int baseline = (int)std::floor(y + 0.5f) + (int)(size * 23.4f + 0.5f);
		Tex3DS_SubTexture subtex = atlas_region(glyph.x, glyph.y, glyph.width, glyph.height);
		C2D_Image image = {var_square_image[0].tex, &subtex};
		Draw_texture(image, color, (int)std::floor(x + 0.5f) + glyph.x_offset, baseline + glyph.y_offset, glyph.width,
		             glyph.height);
	}
	return glyph.advance;
}

void Pixel_status_bar() {
	rect(LIGHT0_BACK_COLOR, 0, 0, 400, 15);
	Pixel_icon(PixelIcon::OWL, LIGHT3_BACK_COLOR, 4, 1);

	char buf[48];
	snprintf(buf, sizeof(buf), "%02d:%02d", var_hours, var_minutes);
	Draw(buf, 21, -1, 0.55, 0.55, DEFAULT_TEXT_COLOR);
	int date_x = 21 + Draw_get_width(buf, 0.55) + 8;
	if (var_show_fps) {
		snprintf(buf, sizeof(buf), "%02d/%02d  %d FPS", var_days, var_months, (int)Draw_query_fps());
	} else {
		snprintf(buf, sizeof(buf), "%02d/%02d", var_days, var_months);
	}
	Draw(buf, date_x, 0, 0.45, 0.45, LIGHT0_TEXT_COLOR);

	// battery : 5 blocks
	int level = std::max(0, std::min(100, (int)var_battery_level_raw));
	u32 battery_color = var_battery_charge ? PIXEL_MINT : level <= 20 ? PIXEL_CORAL : DEFAULT_TEXT_COLOR;
	Pixel_box(battery_color, 369, 2, 25, 11, 1);
	rect(battery_color, 394, 5, 2, 5);
	rect(LIGHT0_BACK_COLOR, 370, 3, 23, 9);
	for (int i = 0; i < (level + 19) / 20; i++) {
		rect(battery_color, 371 + i * 4 + (i ? 1 : 0), 4, i == 0 ? 4 : 3, 7);
	}
	Draw_right(std::to_string(level) + "%", 365, 0, 0.45, 0.45, LIGHT0_TEXT_COLOR);

	// Wi-Fi : 4 steps
	for (int i = 0; i < 4; i++) {
		bool on = var_wifi_signal <= 3 && i <= var_wifi_signal;
		rect(on ? DEFAULT_TEXT_COLOR : LIGHT1_BACK_COLOR, 318 + i * 4, 9 - i * 2, 3, 3 + i * 2);
	}
	if (var_eco_mode) {
		Pixel_icon(PixelIcon::LEAF, PIXEL_MINT, 301, 1);
	}
}

bool Pixel_is_daytime() { return var_hours >= 6 && var_hours < 18; }
int Pixel_owl_frame(bool music) {
	u32 time = osGetTime() % 6000;
	bool blink = time < 160 || (time >= 320 && time < 440); // two quick blinks
	return (blink ? 1 : 0) | (music && time / 600 % 2 ? 2 : 0);
}
void Pixel_scene(const PixelScene &scene, bool music, int frame) {
	Draw_texture(scene.images[Pixel_is_daytime() ? 0 : 1], 0, 15, 400, 225);
	PixelOwl pose = music ? (frame & 1 ? PixelOwl::MUSIC_BLINK : PixelOwl::MUSIC)
	                      : (frame & 1 ? PixelOwl::BLINK : PixelOwl::NORMAL);
	Draw_texture(scene.images[2 + (int)pose], 164, music ? 118 + (frame & 2) : 141, 72, 76);
}
void Pixel_empty_list(const std::string &message, int y) {
	Pixel_box(LIGHT0_BACK_COLOR, 132, y, 56, 56, 4);
	Pixel_icon(PixelIcon::OWL, LIGHT2_BACK_COLOR, 142, y + 10, 3);
	Draw_x_centered(message, 0, 320, y + 60, 0.5, 0.5, LIGHT1_TEXT_COLOR);
}

void Pixel_now_playing(const std::string &title, const std::string &author, float progress) {
	constexpr int X = 12, Y = 188, WIDTH = 376, HEIGHT = 44;
	Pixel_box(PIXEL_INK, X, Y, WIDTH, HEIGHT, 3);
	Pixel_box(0xFF5F2933, X + 2, Y + 2, WIDTH - 4, HEIGHT - 4, 3);
	Pixel_box(PIXEL_AMBER, X + 6, Y + 6, 32, 32);
	Pixel_icon(PixelIcon::MUSIC, PIXEL_INK, X + 10, Y + 10, 2);
	Draw(title, X + 46, Y + 3, 0.55, 0.55, 0xFFDCF4FF);
	Draw(author, X + 46, Y + 18, 0.45, 0.45, 0xFFE0C9D8);
	int bar_width = WIDTH - 46 - 10;
	rect(0xFF7C3D4A, X + 46, Y + 34, bar_width, 4);
	rect(PIXEL_CORAL, X + 46, Y + 34, bar_width * std::max(0.0f, std::min(1.0f, progress)), 4);
}

void Pixel_player_bar(const PixelPlayerBar &bar, int y, int height) {
	int center = y + height / 2;
	rect(LIGHT0_BACK_COLOR, 0, y, 320, height);
	if (bar.loading) {
		for (int i = 0; i < 3; i++) {
			rect(LIGHT3_BACK_COLOR, 6 + i * 6, center - 2, 4, 4);
		}
	} else {
		Pixel_icon(bar.playing ? PixelIcon::PAUSE : PixelIcon::PLAY, LIGHT3_BACK_COLOR, 8, center - 6);
	}
	Pixel_icon(PixelIcon::EXPAND, DEFAULT_TEXT_COLOR, 320 - 20, center - 6);

	float time_x = bar.bar_x_r + 3;
	Draw_x_centered(bar.time, time_x, time_x + bar.time_width, y - 2, 0.4, 0.4, DEFAULT_TEXT_COLOR);
	Draw_x_centered(bar.duration, time_x, time_x + bar.time_width, center - 2, 0.4, 0.4, LIGHT0_TEXT_COLOR);

	int width = bar.bar_x_r - bar.bar_x_l;
	int filled = width * std::max(0.0f, std::min(1.0f, bar.progress));
	Pixel_box(LIGHT1_BACK_COLOR, bar.bar_x_l, center - 3, width, 6);
	if (filled > 4) {
		Pixel_box(PIXEL_CORAL, bar.bar_x_l, center - 3, filled, 6);
	}
	int knob = bar.grabbed ? 5 : 3;
	Pixel_box(DEFAULT_TEXT_COLOR, bar.bar_x_l + filled - knob, center - knob - 3, knob * 2, knob * 2 + 6);
}
