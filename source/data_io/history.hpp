#pragma once
#include <vector>
#include <string>
#include <time.h>

struct HistoryVideo {
	std::string id;
	std::string title;
	std::vector<std::string> title_lines;
	std::string author_name;
	std::string length_text;
	int my_view_count = 0;
	time_t last_watch_time = 0;
	int position = 0; // where the playback stopped, in seconds
	bool favorite = false;
	bool valid = true;
};
void load_watch_history();
void save_watch_history();
void add_watched_video(HistoryVideo video);
void history_set_position(const std::string &id, int position);
int history_get_position(const std::string &id);
bool history_is_favorite(const std::string &id);
void history_toggle_favorite(HistoryVideo video);
void history_erase_by_id(const std::string &id);
void history_erase_all();
std::vector<HistoryVideo> get_valid_watch_history();

// The videos to play next. Saved along with the history, like the recent searches.
enum class QueueResult { ADDED, ALREADY_IN, FULL };
QueueResult queue_add(HistoryVideo video);
bool queue_remove(const std::string &id); // returns whether it was there
bool queue_pop(HistoryVideo &video);      // false if the queue is empty
std::vector<HistoryVideo> get_play_queue();

void recent_search_add(const std::string &word); // does nothing if the history is disabled
void recent_search_erase(const std::string &word);
std::vector<std::string> get_recent_searches();
