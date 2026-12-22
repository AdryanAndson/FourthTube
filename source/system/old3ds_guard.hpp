#pragma once
#include "headers.hpp"

// Limits that only apply to the original 3DS / 3DS XL / 2DS
#define OLD3DS_MAX_VIDEO_QUALITY 240
#define OLD3DS_THUMBNAIL_CACHE_MAX 60
#define OLD3DS_LIST_MAX 60

// approximate number of free bytes in the regular heap (cheap, unlike Menu_check_free_ram())
u32 old3ds_free_heap();
// call regularly from a background thread; does its work about once per second
void old3ds_guard_tick();
// keep the diagnostics of the previous run, then start new ones
void old3ds_diag_init();
void old3ds_diag_write(const std::string &str);
