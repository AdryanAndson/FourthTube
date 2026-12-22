#pragma once
#include <vector>
#include <string>
#include "network_decoder/thumbnail_loader.hpp"
#include "ui/ui_common.hpp"
#include "../view.hpp"

#define CHANNEL_ICON_HEIGHT 54
#define CHANNEL_ICON_WIDTH 96

struct SuccinctChannelView : public FixedSizeView {
  private:
	static constexpr double DURATION_FONT_SIZE = 0.4; // todo : make this customizable
	static constexpr double NAME_FONT_SIZE = 0.6;     // todo : make this customizable
	static constexpr double NAME_FONT_HEIGHT = 17;

	std::string name;
	std::vector<std::string> auxiliary_lines;

  public:
	int thumbnail_handle = -1;
	std::string thumbnail_url;

	SuccinctChannelView(double x0, double y0, double width, double height)
	    : View(x0, y0), FixedSizeView(x0, y0, width, height) {}
	virtual ~SuccinctChannelView() {}

	SuccinctChannelView *set_name(const std::string &name) { // mandatory
		this->name = name;
		return this;
	}
	SuccinctChannelView *set_auxiliary_lines(const std::vector<std::string> &auxiliary_lines) { // mandatory
		this->auxiliary_lines = auxiliary_lines;
		return this;
	}
	SuccinctChannelView *set_thumbnail_url(const std::string &thumbnail_url) {
		this->thumbnail_url = thumbnail_url;
		return this;
	}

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
		int icon_x = x0 + (CHANNEL_ICON_WIDTH - CHANNEL_ICON_HEIGHT) / 2;
		int icon_size = std::min<int>(CHANNEL_ICON_HEIGHT, y1 - y0) - 6;
		if (icon_size > 0) {
			if (!thumbnail_draw(thumbnail_handle, icon_x, y0 + 3, icon_size, icon_size)) {
				Draw_texture(var_square_image[0], LIGHT1_BACK_COLOR, icon_x, (int)y0 + 3, icon_size, icon_size);
				Pixel_icon(PixelIcon::OWL, LIGHT2_BACK_COLOR, icon_x + (icon_size - 24) / 2, y0 + 3 + (icon_size - 24) / 2,
				           2);
			}
			Pixel_corners(get_background_color ? card_color() : DEFAULT_BACK_COLOR, icon_x, y0 + 3, icon_size, icon_size, 3);
		}
		float y = y0 + 2;
		Draw(name, x0 + CHANNEL_ICON_WIDTH + 3, y, NAME_FONT_SIZE, NAME_FONT_SIZE, DEFAULT_TEXT_COLOR);
		y += NAME_FONT_HEIGHT;
		for (auto &line : auxiliary_lines) {
			Draw(line, x0 + CHANNEL_ICON_WIDTH + 3, y, 0.45, 0.45, LIGHT1_TEXT_COLOR);
			y += DEFAULT_FONT_INTERVAL;
		}
	}
	void update_(Hid_info key) override {}
};
