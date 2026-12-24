#include "headers.hpp"
#include "system/old3ds_guard.hpp"
#include "scenes/video_player.hpp"
#include "scenes/channel.hpp"
#include "network_decoder/thumbnail_loader.hpp"
#include <cstdio>
#include <malloc.h>
#include <sys/stat.h>

extern "C" u32 __ctru_heap_size;

// These are initial guesses: tune them with the values in diag.txt
static constexpr u32 HEAP_LOW = 5 * 1000 * 1000;      // drop caches
static constexpr u32 HEAP_VERY_LOW = 2500 * 1000;     // lower the quality, then audio only
static constexpr u32 HEAP_CRITICAL = 1000 * 1000;     // stop the video
static constexpr int ACTION_COOLDOWN_SECONDS = 15;    // the decoder needs time to give memory back
static constexpr int LAG_SECONDS = 12;                // how long the lag must last before lowering the quality
static constexpr int DIAG_INTERVAL_SECONDS = 10;
static constexpr long DIAG_MAX_SIZE = 256 * 1024;

static Mutex diag_lock;
static bool diag_ready = false;

static std::string diag_path() { return "sdmc:" + DEF_MAIN_DIR + "diag.txt"; }
static std::string diag_prev_path() { return "sdmc:" + DEF_MAIN_DIR + "diag_prev.txt"; }

u32 old3ds_free_heap() {
	struct mallinfo info = mallinfo();
	u32 arena = (u32)info.arena;
	u32 untouched = __ctru_heap_size > arena ? __ctru_heap_size - arena : 0;
	return untouched + (u32)info.fordblks;
}

void old3ds_diag_write(const std::string &str) {
	diag_lock.lock();
	if (diag_ready) {
		// open and close each time so that the last lines survive a crash
		FILE *fp = fopen(diag_path().c_str(), "ab");
		if (fp) {
			fseek(fp, 0, SEEK_END);
			if (ftell(fp) < DIAG_MAX_SIZE) {
				fprintf(fp, "[%lu s] %s\n", (unsigned long)(osGetTime() / 1000 % 1000000), str.c_str());
			}
			fclose(fp);
		}
	}
	diag_lock.unlock();
}

void old3ds_diag_init() {
	diag_lock.lock();
	mkdir("sdmc:/3ds", 0777);
	std::string dir = "sdmc:" + DEF_MAIN_DIR;
	dir.pop_back(); // trailing slash
	mkdir(dir.c_str(), 0777);
	remove(diag_prev_path().c_str());
	rename(diag_path().c_str(), diag_prev_path().c_str());
	diag_ready = true;
	diag_lock.unlock();
	old3ds_diag_write("start " + DEF_CURRENT_APP_VER + " new3ds:" + std::to_string(var_is_new3ds) +
	                  " heap:" + std::to_string(__ctru_heap_size / 1000) + "KB");
}

static std::string memory_status() {
	return "free heap:" + std::to_string(old3ds_free_heap() / 1000) +
	       "KB linear:" + std::to_string(linearSpaceFree() / 1000) +
	       "KB scene:" + std::to_string((int)global_current_scene) + " " + video_guard_status();
}

void old3ds_guard_tick() {
	static u64 last_tick = 0;
	static int seconds = 0;
	static int cooldown = 0;
	static int lag = 0;
	static bool caches_dropped = false;

	u64 now = osGetTime();
	if (now - last_tick < 1000) {
		return;
	}
	last_tick = now;

	if (seconds++ % DIAG_INTERVAL_SECONDS == 0) {
		old3ds_diag_write(memory_status());
	}
	video_guard_save_position();
	video_sleep_timer_tick();
	if (var_is_new3ds) {
		return;
	}
	if (cooldown > 0) {
		cooldown--;
	}

	u32 free_heap = old3ds_free_heap();
	if (free_heap < HEAP_LOW) {
		if (!caches_dropped) {
			old3ds_diag_write("LOW MEMORY, dropping caches. " + memory_status());
			caches_dropped = true;
		}
		thumbnail_trim_cache(0);
		video_guard_trim_cache();
		Channel_trim_cache();
		free_heap = old3ds_free_heap();
	} else {
		caches_dropped = false;
	}

	if (free_heap < HEAP_CRITICAL && video_is_playing()) {
		old3ds_diag_write("CRITICAL MEMORY, stopping the video. " + memory_status());
		video_guard_stop();
		Util_err_set_error_message("Memoria insuficiente",
		                           "O video foi parado para o 3DS nao travar. Feche e abra o app se continuar.",
		                           "old3ds/guard", DEF_ERR_OUT_OF_MEMORY);
		Util_err_set_error_show_flag(true);
		var_need_refresh = true;
		cooldown = ACTION_COOLDOWN_SECONDS;
	} else if (free_heap < HEAP_VERY_LOW && !cooldown && video_guard_lower_quality(true)) {
		old3ds_diag_write("VERY LOW MEMORY, lowered the quality. " + memory_status());
		cooldown = ACTION_COOLDOWN_SECONDS;
	}

	lag = video_guard_is_lagging() ? lag + 1 : 0;
	if (lag >= LAG_SECONDS && !cooldown) {
		if (video_guard_lower_quality(false)) {
			old3ds_diag_write("video too slow, lowered the quality. " + memory_status());
			cooldown = ACTION_COOLDOWN_SECONDS;
		}
		lag = 0;
	}
}
