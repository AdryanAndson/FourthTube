#pragma once
#include "types.hpp"

void VideoPlayer_init(void);
void VideoPlayer_exit(void);
void VideoPlayer_suspend(void);
void VideoPlayer_resume(std::string arg);

#define VIDEO_PLAYING_BAR_HEIGHT 20
bool video_is_playing(void);
// returns whether the owl of the idle screen has to be drawn again
bool video_update_owl();

// used by old3ds_guard.cpp
void video_guard_save_position();
void video_guard_trim_cache();
std::string video_guard_status();
bool video_guard_is_lagging();
bool video_guard_lower_quality(bool allow_audio_only); // returns whether anything changed
void video_guard_stop();
void video_sleep_timer_tick();

// for scene_switcher.cpp : whether the page of the player changed to another video by itself
bool video_take_followed_urls(std::string &from, std::string &to);
void video_draw_playing_bar();
void video_update_playing_bar(Hid_info key);

void video_draw_top_screen();

void video_set_should_suspend_decoding(bool should_suspend_decoding);

void video_set_linear_filter_enabled(bool enabled);
void video_set_show_debug_info(bool show);
void video_set_skip_drawing(bool skip);

bool VideoPlayer_query_running_flag(void);

void VideoPlayer_draw(void);
