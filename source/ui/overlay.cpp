#include "ui/overlay.hpp"
#include "variables.hpp"
#include "headers.hpp"
#include "ui/ui.hpp"

#define TILES_PER_ROW 3
#define TILE_HEIGHT 46
#define TILE_MARGIN 4

struct Content {
	std::string string;
	enum class Type {
		SEARCH,
		HISTORY,
		HOME,
		EXIT,
		SETTINGS,
		ABOUT,
	};
	Type type;
};
static std::vector<Content> contents;

enum MenuStatus {
	CLOSED,
	OPEN,
	CONFIRMING_CLOSE,
};
static int menu_status = CLOSED;
static bool is_menu_drawn() { return menu_status == OPEN || menu_status == CONFIRMING_CLOSE; }

static int menu_icon_x = 320 - OVERLAY_MENU_ICON_SIZE;
static int menu_icon_y;

static int last_touch_x = -1;
static int last_touch_y = -1;
static bool holding_touch = false;

static OverlayDialogView *dialog_view = (new OverlayDialogView(0, 0, 320, 240));

static bool in_icon(int x, int y) {
	return x >= menu_icon_x && x < menu_icon_x + OVERLAY_MENU_ICON_SIZE && y >= menu_icon_y &&
	       y < menu_icon_y + OVERLAY_MENU_ICON_SIZE;
}
// the menu is a sheet of tiles right above the bottom edge of the button; the last row is stretched
struct TileRect {
	int x, y, width, height;
};
static int sheet_height() {
	int rows = (contents.size() + TILES_PER_ROW - 1) / TILES_PER_ROW;
	return rows * (TILE_HEIGHT + TILE_MARGIN) + TILE_MARGIN;
}
static int sheet_y() { return menu_icon_y - sheet_height(); }
static TileRect get_tile(int index) {
	int row = index / TILES_PER_ROW;
	int in_row = std::min<int>(TILES_PER_ROW, contents.size() - row * TILES_PER_ROW);
	int column = index % TILES_PER_ROW;
	int available = 320 - TILE_MARGIN;
	int left = TILE_MARGIN + available * column / in_row;
	int right = TILE_MARGIN + available * (column + 1) / in_row;
	return {left, sheet_y() + TILE_MARGIN + row * (TILE_HEIGHT + TILE_MARGIN), right - left - TILE_MARGIN, TILE_HEIGHT};
}
static int content_at(int x, int y) {
	for (int i = 0; i < (int)contents.size(); i++) {
		TileRect tile = get_tile(i);
		if (x >= tile.x && x < tile.x + tile.width && y >= tile.y && y < tile.y + tile.height) {
			return i;
		}
	}
	return -1;
}
static std::pair<PixelBigIcon, u32> get_tile_style(Content::Type type) {
	switch (type) {
	case Content::Type::HOME:
		return {PixelBigIcon::HOME, PIXEL_CORAL};
	case Content::Type::SEARCH:
		return {PixelBigIcon::SEARCH, PIXEL_MINT};
	case Content::Type::HISTORY:
		return {PixelBigIcon::HISTORY, PIXEL_AMBER};
	case Content::Type::SETTINGS:
		return {PixelBigIcon::SETTINGS, PIXEL_VIOLET};
	case Content::Type::ABOUT:
		return {PixelBigIcon::ABOUT, PIXEL_SKY};
	default:
		return {PixelBigIcon::EXIT, PIXEL_ROSE};
	}
}

// a short message that is drawn on the bottom screen of any scene; can be called from any thread
static Mutex toast_lock;
static std::string toast_text;
static u64 toast_end_time = 0;
void show_toast(const std::string &text) {
	auto lines = truncate_str(text, 250, 1, 0.5, 0.5);
	toast_lock.lock();
	toast_text = lines.size() ? lines[0] : "";
	toast_end_time = osGetTime() + 2500;
	toast_lock.unlock();
	var_need_refresh = true;
}
static void draw_toast() {
	toast_lock.lock();
	std::string text = toast_end_time ? toast_text : "";
	toast_lock.unlock();
	if (text != "") {
		int width = (int)Draw_get_width(text, 0.5) + 20;
		int x = (menu_icon_x - width) / 2;
		Pixel_box(PIXEL_AMBER, x - 2, menu_icon_y + 1, width + 4, 24, 3);
		Pixel_box(PIXEL_INK, x, menu_icon_y + 3, width, 20);
		Draw(text, x + 10, menu_icon_y + 5, 0.5, 0.5, (u32)-1);
	}
}

void draw_overlay_menu(int y) {
	menu_icon_y = y;
	draw_toast();

	if (is_menu_drawn()) {
		Draw_texture(var_square_image[0], 0x90000000, 0, 0, 320, sheet_y());
		Draw_texture(var_square_image[0], g_theme.menu_bg, 0, sheet_y(), 320, sheet_height());
		for (int i = 0; i < (int)contents.size(); i++) {
			TileRect tile = get_tile(i);
			auto style = get_tile_style(contents[i].type);
			bool pressed = holding_touch && content_at(last_touch_x, last_touch_y) == i;
			int offset = pressed ? 2 : 0; // the tile sinks
			if (pressed) {
				Pixel_box(style.second, tile.x, tile.y + offset, tile.width, tile.height - offset, 3);
			} else {
				Pixel_button(style.second, tile.x, tile.y, tile.width, tile.height, 3);
			}
			Pixel_big_icon(style.first, PIXEL_INK, tile.x + (tile.width - 24) / 2, tile.y + 4 + offset);
			float text_size = Draw_get_width(contents[i].string, 0.5) <= tile.width - 8 ? 0.5 : 0.45;
			Draw_x_centered(contents[i].string, tile.x, tile.x + tile.width, tile.y + 28 + offset, text_size, text_size,
			                PIXEL_INK);
		}
	}

	bool pressed = holding_touch && in_icon(last_touch_x, last_touch_y);
	Pixel_button(pressed ? LIGHT2_BACK_COLOR : LIGHT3_BACK_COLOR, menu_icon_x, menu_icon_y, OVERLAY_MENU_ICON_SIZE - 2,
	             OVERLAY_MENU_ICON_SIZE - 2, 3);
	Pixel_icon(is_menu_drawn() ? PixelIcon::CLOSE : PixelIcon::MENU, DEFAULT_BACK_COLOR, menu_icon_x + 7,
	           menu_icon_y + 7);

	if (menu_status == CONFIRMING_CLOSE) {
		dialog_view->draw();
	}
}
void update_overlay_menu(Hid_info *key) {
	toast_lock.lock();
	if (toast_end_time && osGetTime() >= toast_end_time) {
		toast_end_time = 0;
		var_need_refresh = true;
	}
	toast_lock.unlock();

	static bool exit_confirmed = false;
	static SceneType prev_scene = SceneType::SEARCH;
	if (prev_scene != global_current_scene) {
		var_need_refresh = true;
		prev_scene = global_current_scene;
	}
	contents.clear();
	if (global_current_scene != SceneType::HOME) {
		contents.push_back({LOCALIZED(HOME), Content::Type::HOME});
	}
	if (global_current_scene != SceneType::SEARCH) {
		contents.push_back({LOCALIZED(GOTO_SEARCH), Content::Type::SEARCH});
	}
	if (global_current_scene != SceneType::HISTORY) {
		contents.push_back({LOCALIZED(WATCH_HISTORY), Content::Type::HISTORY});
	}
	if (global_current_scene != SceneType::SETTINGS) {
		contents.push_back({LOCALIZED(SETTINGS), Content::Type::SETTINGS});
	}
	if (global_current_scene != SceneType::ABOUT) {
		contents.push_back({LOCALIZED(ABOUT), Content::Type::ABOUT});
	}
	contents.push_back({LOCALIZED(EXIT_APP), Content::Type::EXIT});

	if (menu_status == CONFIRMING_CLOSE) {
		holding_touch = false;
		var_need_refresh = true;

		dialog_view->update(*key);

		key->touch_x = key->touch_y = -1;
		key->p_touch = false;
	} else {
		if (holding_touch && key->touch_x == -1 && last_touch_x != -1) {
			if (in_icon(last_touch_x, last_touch_y)) {
				if (menu_status == CLOSED) {
					menu_status = OPEN;
				} else {
					menu_status = CLOSED;
				}
			} else if (menu_status != CLOSED && content_at(last_touch_x, last_touch_y) != -1) {
				int id = content_at(last_touch_x, last_touch_y);
				if (contents[id].type == Content::Type::SEARCH) {
					global_intent.next_scene = SceneType::SEARCH;
					global_intent.arg = "";
				} else if (contents[id].type == Content::Type::EXIT) {
					dialog_view->get_message_view()
					    ->set_text([]() { return LOCALIZED(EXIT_CONFIRM); })
					    ->update_y_range(0, 30);
					dialog_view->set_buttons<std::function<std::string()>>(
					    {[]() { return LOCALIZED(CANCEL); }, []() { return LOCALIZED(EXIT_APP); }},
					    [](OverlayDialogView &, int button_pressed) {
						    if (button_pressed == 0) {
							    menu_status = OPEN;
						    } else if (button_pressed == 1) {
							    exit_confirmed = true;
						    }
						    return true; // close
					    });
					dialog_view->set_is_visible(true);
					dialog_view->set_on_cancel([](OverlayView &view) {
						menu_status = OPEN;
						view.set_is_visible(false);
						var_need_refresh = true;
					});
					var_need_refresh = true;
					menu_status = CONFIRMING_CLOSE;
				} else if (contents[id].type == Content::Type::ABOUT) {
					global_intent.next_scene = SceneType::ABOUT;
					global_intent.arg = "";
				} else if (contents[id].type == Content::Type::SETTINGS) {
					global_intent.next_scene = SceneType::SETTINGS;
					global_intent.arg = "";
				} else if (contents[id].type == Content::Type::HISTORY) {
					global_intent.next_scene = SceneType::HISTORY;
					global_intent.arg = "";
				} else if (contents[id].type == Content::Type::HOME) {
					global_intent.next_scene = SceneType::HOME;
					global_intent.arg = "";
				}
			} else {
				menu_status = CLOSED;
			}
			var_need_refresh = true;
		}

		if (holding_touch && last_touch_x != -1 && key->touch_x == -1) {
			var_need_refresh = true;
		}

		if (key->p_touch) {
			if (in_icon(key->touch_x, key->touch_y)) {
				holding_touch = true;
			} else if (menu_status != CLOSED && content_at(key->touch_x, key->touch_y) != -1) {
				holding_touch = true;
			} else {
				menu_status = CLOSED;
			}
		}

		last_touch_x = key->touch_x;
		last_touch_y = key->touch_y;

		if (key->touch_x == -1) {
			holding_touch = false;
		}
		if (holding_touch) {
			key->touch_x = key->touch_y = -1;
			key->p_touch = false;
		}
	}
	if (exit_confirmed) {
		exit_confirmed = false;
		global_intent.next_scene = SceneType::EXIT;
		global_intent.arg = "";
	}
}
void close_overlay_menu() {
	menu_status = CLOSED;
	var_need_refresh = true;
}
void overlay_menu_on_resume() {
	last_touch_x = -1;
	last_touch_y = -1;
	menu_status = CLOSED;
	holding_touch = false;
	var_need_refresh = true;
}
