#pragma once
#include <string>
#include "view.hpp"
#include "../ui_common.hpp"

// simple horizontal line
struct TextView : public FixedSizeView {
	std::function<u32()> get_text_color = []() { return DEFAULT_TEXT_COLOR; };
	std::vector<UI::FlexibleString<TextView>> text;
	double font_size = 0.5;
	double interval = DEFAULT_FONT_INTERVAL;

  public:
	TextView(double x0, double y0, double width, double height) : View(x0, y0), FixedSizeView(x0, y0, width, height) {}
	virtual ~TextView() {}

	float text_x_offset = 0;
	float text_y_offset = 0;

	enum class XAlign { LEFT, CENTER, RIGHT };
	XAlign x_align = XAlign::LEFT;
	enum class YAlign { UP, CENTER };
	YAlign y_align = YAlign::CENTER;

	template <class T> TextView *set_text(const T &text) {
		this->text = {UI::FlexibleString<TextView>(text)};
		return this;
	}
	template <class T> TextView *set_text_lines(std::vector<T> text) {
		this->text.clear();
		for (auto i : text) {
			this->text.push_back(i);
		}
		return this;
	}
	TextView *set_font_size(double font_size, double interval) {
		this->font_size = font_size;
		this->interval = interval;
		return this;
	}
	TextView *set_x_alignment(XAlign x_align) {
		this->x_align = x_align;
		return this;
	}
	TextView *set_y_alignment(YAlign y_align) {
		this->y_align = y_align;
		return this;
	}
	TextView *set_text_offset(float text_x_offset, float text_y_offset) {
		this->text_x_offset = text_x_offset;
		this->text_y_offset = text_y_offset;
		return this;
	}
	TextView *set_get_text_color(std::function<u32()> get_text_color) {
		this->get_text_color = get_text_color;
		return this;
	}

	int icon = -1;
	TextView *set_icon(PixelIcon icon) { // drawn at the left edge, use set_text_offset() to leave room for it
		this->icon = (int)icon;
		return this;
	}
	std::function<PixelIcon()> get_icon; // centered, for buttons without text
	TextView *set_get_icon(std::function<PixelIcon()> get_icon) {
		this->get_icon = get_icon;
		return this;
	}
	bool is_boxed = false; // draw the background with stepped corners even if it doesn't look like a button
	TextView *set_is_boxed(bool is_boxed) {
		this->is_boxed = is_boxed;
		return this;
	}
	void draw_background() const override {
		bool is_button = x_align == XAlign::CENTER && width < 320;
		if (!is_boxed && !is_button) {
			View::draw_background();
			return;
		}
		u32 color = get_background_color ? get_background_color(*this) : background_color;
		if (!(color >> 24)) {
			return;
		}
		if (is_button && color == DEFAULT_BACK_COLOR && on_view_released) {
			color = LIGHT0_BACK_COLOR; // otherwise there would be no visible button
		}
		if (is_button && on_view_released) {
			Pixel_button(color, x0, y0, width, height);
		} else {
			Pixel_box(color, x0, y0, width, height);
		}
	}

	void draw_() const override {
		if (get_icon) {
			Pixel_icon(get_icon(), get_text_color(), (int)((x0 + x1 - PIXEL_ICON_SIZE) / 2),
			           (int)((y0 + y1 - PIXEL_ICON_SIZE) / 2));
		}
		if (icon != -1) {
			Pixel_icon((PixelIcon)icon, get_text_color(), x0 + 4, (int)((y0 + y1 - PIXEL_ICON_SIZE) / 2));
		}
		int y_start = y_align == YAlign::CENTER ? (int)((y0 + y1 - interval * text.size()) / 2) : y0;
		for (size_t i = 0; i < text.size(); i++) {
			float cur_y = y_start + i * interval + text_y_offset;
			if (cur_y > 240 || cur_y < -50) {
				continue;
			}
			if (x_align == XAlign::LEFT) {
				Draw(text[i], x0 + SMALL_MARGIN + text_x_offset, cur_y, font_size, font_size, get_text_color());
			} else if (x_align == XAlign::CENTER) {
				Draw_x_centered(text[i], x0 + SMALL_MARGIN + text_x_offset, x1 - SMALL_MARGIN + text_x_offset, cur_y,
				                font_size, font_size, get_text_color());
			} else {
				Draw_right(text[i], x1 - SMALL_MARGIN + text_x_offset, cur_y, font_size, font_size, get_text_color());
			}
		}
	}
	void update_(Hid_info key) override {}
};
