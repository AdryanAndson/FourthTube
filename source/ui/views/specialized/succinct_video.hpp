#pragma once
#include <vector>
#include <string>
#include "network_decoder/thumbnail_loader.hpp"
#include "ui/ui_common.hpp"
#include "../view.hpp"

#define VIDEO_LIST_THUMBNAIL_HEIGHT 54
#define VIDEO_LIST_THUMBNAIL_WIDTH 96
#define VIDEO_LIST_TEXT_WIDTH 208 // in a 320 px wide list

struct SuccinctVideoView : public FixedSizeView {
  private:
	static constexpr double DURATION_FONT_SIZE = 0.4; // todo : make this customizable

	std::vector<std::string> title_lines;
	std::vector<std::string> auxiliary_lines;
	std::string bottom_right_overlay;
	float get_thumbnail_height() const { return y1 - y0; }
	float get_thumbnail_width() const {
		return get_thumbnail_height() * VIDEO_LIST_THUMBNAIL_WIDTH / VIDEO_LIST_THUMBNAIL_HEIGHT;
	}

  public:
	int thumbnail_handle = -1;
	std::string thumbnail_url;

	bool is_playlist = false;
	float progress = 0; // how much of it has been watched, 0 ~ 1
	SuccinctVideoView *set_progress(float progress) {
		this->progress = progress;
		return this;
	}

	SuccinctVideoView(double x0, double y0, double width, double height)
	    : View(x0, y0), FixedSizeView(x0, y0, width, height) {}
	virtual ~SuccinctVideoView() {}

	SuccinctVideoView *set_title_lines(const std::vector<std::string> &title_lines) { // mandatory
		this->title_lines = title_lines;
		return this;
	}
	SuccinctVideoView *set_auxiliary_lines(const std::vector<std::string> &auxiliary_lines) { // mandatory
		this->auxiliary_lines = auxiliary_lines;
		return this;
	}
	SuccinctVideoView *set_bottom_right_overlay(const std::string &bottom_right_overlay) {
		this->bottom_right_overlay = bottom_right_overlay;
		return this;
	}
	SuccinctVideoView *set_thumbnail_url(const std::string &thumbnail_url) {
		this->thumbnail_url = thumbnail_url;
		return this;
	}
	SuccinctVideoView *set_is_playlist(bool is_playlist) {
		this->is_playlist = is_playlist;
		return this;
	}
	float get_title_width() const { return x1 - x0 - (get_thumbnail_width() + 16); }

	// a card instead of a full-width row
	void draw_background() const override {
		if (!get_background_color) {
			return;
		}
		if (touch_darkness > 0 && touch_darkness < 1) {
			var_need_refresh = true;
		}
		Pixel_box(card_color(), x0 + 2, y0, x1 - x0 - 7, y1 - y0);
	}
	u32 card_color() const { return theme_lerp_color(g_theme.surface_0, g_theme.surface_1, touch_darkness); }

	void draw_() const override {
		int thumb_x = x0 + 2;
		int thumb_width = get_thumbnail_width();
		int thumb_height = get_thumbnail_height();
		if (!thumbnail_draw(thumbnail_handle, thumb_x, y0, thumb_width, thumb_height)) {
			Draw_texture(var_square_image[0], LIGHT1_BACK_COLOR, thumb_x, (int)y0, thumb_width, thumb_height);
			Pixel_icon(PixelIcon::PLAY, LIGHT2_BACK_COLOR, thumb_x + (thumb_width - 24) / 2, y0 + (thumb_height - 24) / 2,
			           2);
		}
		if (is_playlist) {
			int overlay_width = thumb_width * 0.3;
			Draw_texture(var_square_image[0], 0xC038161B, thumb_x + thumb_width - overlay_width, (int)y0, overlay_width,
			             thumb_height);
			Draw_x_centered(LOCALIZED(PLAYLIST_SHORT), thumb_x + thumb_width - overlay_width, thumb_x + thumb_width,
			                (y1 + y0) / 2 - 8, 0.5, 0.5, (u32)-1);
		}
		// only the left corners touch the outside of the card
		u32 outside = DEFAULT_BACK_COLOR;
		Draw_texture(var_square_image[0], outside, thumb_x, (int)y0, 2, 2);
		Draw_texture(var_square_image[0], outside, thumb_x, (int)y0 + thumb_height - 2, 2, 2);
		if (progress > 0) {
			Draw_texture(var_square_image[0], PIXEL_INK, thumb_x + 2, (int)y0 + thumb_height - 3, thumb_width - 2, 3);
			Draw_texture(var_square_image[0], PIXEL_CORAL, thumb_x + 2, (int)y0 + thumb_height - 3,
			             (thumb_width - 2) * std::min(1.0f, progress), 3);
		}
		if (bottom_right_overlay.size()) {
			int overlay_width = Draw_get_width(bottom_right_overlay, DURATION_FONT_SIZE) + 6;
			int overlay_x = thumb_x + thumb_width - overlay_width - 2;
			int overlay_y = y0 + thumb_height - (progress > 0 ? 16 : 13);
			Pixel_box(PIXEL_INK, overlay_x, overlay_y, overlay_width, 11, 1);
			Draw(bottom_right_overlay, overlay_x + 3, overlay_y, DURATION_FONT_SIZE, DURATION_FONT_SIZE,
			     (u32)-1);
		}
		int text_x = thumb_x + thumb_width + 5;
		float y = y0;
		for (auto &line : title_lines) {
			Draw(line, text_x, y, 0.5, 0.5, DEFAULT_TEXT_COLOR);
			y += DEFAULT_FONT_INTERVAL;
		}
		y += 1;
		for (auto &line : auxiliary_lines) {
			Draw(line, text_x, y, 0.45, 0.45, LIGHT1_TEXT_COLOR);
			y += DEFAULT_FONT_INTERVAL - 1;
		}
	}
	void update_(Hid_info key) override {}
};
