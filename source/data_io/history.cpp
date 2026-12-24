#include "headers.hpp"
#include "history.hpp"
#include "util/util.hpp"
#include "ui/ui.hpp"
#include "rapidjson_wrapper.hpp"

using namespace rapidjson;

static std::vector<HistoryVideo> watch_history;
static std::vector<HistoryVideo> play_queue;
static std::vector<std::string> recent_searches; // the latest first
static Mutex resource_lock;

#define HISTORY_VERSION 0
#define HISTORY_MAX 500 // the whole list stays in memory, so it can't grow forever
#define QUEUE_MAX 50
#define RECENT_SEARCH_MAX 10
#define HISTORY_FILE_PATH (DEF_MAIN_DIR + "watch_history.json")
#define HISTORY_FILE_TMP_PATH (DEF_MAIN_DIR + "watch_history_tmp.json")

static AtomicFileIO atomic_io(HISTORY_FILE_PATH, HISTORY_FILE_TMP_PATH);

static HistoryVideo video_from_json(RJson video) {
	HistoryVideo cur_video;
	cur_video.id = video["id"].string_value();
	cur_video.title = video["title"].string_value();
	cur_video.title_lines = truncate_str(cur_video.title, VIDEO_LIST_TEXT_WIDTH, 2, 0.5, 0.5);
	cur_video.position = video["position"].int_value();
	cur_video.favorite = video["favorite"].int_value();
	cur_video.author_name = video["author_name"].string_value();
	cur_video.length_text = video["length"].string_value();
	cur_video.my_view_count = video["my_view_count"].int_value();
	cur_video.last_watch_time = strtoll(video["last_watch_time"].string_value().c_str(), NULL, 10);
	cur_video.valid = youtube_is_valid_video_id(cur_video.id);
	if (!cur_video.valid) {
		logger.caution("history/load", "invalid history item : " + cur_video.title);
	}
	return cur_video;
}
static Value video_to_json(const HistoryVideo &video, Document::AllocatorType &allocator) {
	Value cur_json(kObjectType);
	cur_json.AddMember("id", video.id, allocator);
	cur_json.AddMember("title", video.title, allocator);
	cur_json.AddMember("author_name", video.author_name, allocator);
	cur_json.AddMember("length", video.length_text, allocator);
	cur_json.AddMember("favorite", Value((int)video.favorite), allocator);
	cur_json.AddMember("position", Value(video.position), allocator);
	cur_json.AddMember("my_view_count", Value(video.my_view_count), allocator);
	cur_json.AddMember("last_watch_time", std::to_string(video.last_watch_time),
	                   allocator); // string value because we have to deal with u32 value, not int
	return cur_json;
}
// sorts the history and drops the oldest videos, but never a favorite; `resource_lock` must be locked
static void tidy_history() {
	std::sort(watch_history.begin(), watch_history.end(),
	          [](const HistoryVideo &i, const HistoryVideo &j) { return i.last_watch_time > j.last_watch_time; });
	int num = 0;
	watch_history.erase(std::remove_if(watch_history.begin(), watch_history.end(),
	                                   [&](const HistoryVideo &video) { return ++num > HISTORY_MAX && !video.favorite; }),
	                    watch_history.end());
}

void load_watch_history() {
	Document json_root;
	std::string error;
	RJson data_json;
	bool parsed_from_tmp = false;

	auto tmp = atomic_io.load([&](const std::string &data) {
		data_json = RJson::parse(json_root, data.c_str(), error);
		int version = data_json.has_key("version") ? data_json["version"].int_value() : -1;
		parsed_from_tmp = (version >= 0);
		return parsed_from_tmp;
	});
	Result_with_string result = tmp.first;
	std::string data = tmp.second;
	if (result.code != 0) {
		logger.error("history/load", result.string + result.error_description + " " + std::to_string(result.code));
		return;
	}

	if (!parsed_from_tmp) {
		data_json = RJson::parse(json_root, data.c_str(), error);
	}

	int version = data_json.has_key("version") ? data_json["version"].int_value() : -1;

	std::vector<HistoryVideo> loaded_watch_history;
	if (version >= 0) {
		for (auto video : data_json["history"].array_items()) {
			loaded_watch_history.push_back(video_from_json(video));
		}
	} else {
		logger.error("history/load", "json err : " + data.substr(0, 40));
		return;
	}

	resource_lock.lock();
	watch_history = loaded_watch_history;
	tidy_history();
	play_queue.clear();
	for (auto video : data_json["queue"].array_items()) {
		HistoryVideo cur_video = video_from_json(video);
		if (cur_video.valid) {
			play_queue.push_back(cur_video);
		}
	}
	recent_searches.clear();
	for (auto word : data_json["searches"].array_items()) {
		recent_searches.push_back(word.string_value());
	}
	resource_lock.unlock();
	logger.info("history/load", "loaded history(" + std::to_string(loaded_watch_history.size()) + " items)");
}
void save_watch_history() {
	resource_lock.lock();
	auto backup = watch_history;
	auto queue_backup = play_queue;
	auto searches_backup = recent_searches;
	resource_lock.unlock();

	Document json_root;
	auto &allocator = json_root.GetAllocator();

	json_root.SetObject();
	json_root.AddMember("version", std::to_string(HISTORY_VERSION), allocator);

	Value history(kArrayType);
	for (auto &video : backup) {
		history.PushBack(video_to_json(video, allocator), allocator);
	}
	json_root.AddMember("history", history, allocator);
	Value queue(kArrayType);
	for (auto &video : queue_backup) {
		queue.PushBack(video_to_json(video, allocator), allocator);
	}
	json_root.AddMember("queue", queue, allocator);
	Value searches(kArrayType);
	for (auto &word : searches_backup) {
		searches.PushBack(Value(word, allocator), allocator);
	}
	json_root.AddMember("searches", searches, allocator);

	std::string data = RJson(json_root).dump();

	auto result = atomic_io.save(data);
	if (result.code != 0) {
		logger.warning("history/save", result.string + result.error_description, result.code);
	} else {
		logger.info("history/save", "history saved.");
	}
}
void add_watched_video(HistoryVideo video) {
	if (var_history_enabled) {
		video.title_lines = truncate_str(video.title, VIDEO_LIST_TEXT_WIDTH, 2, 0.5, 0.5);
		resource_lock.lock();
		bool found = false;
		for (auto &i : watch_history) {
			if (i.id == video.id) {
				int my_view_count = i.my_view_count + 1;
				video.position = i.position;
				video.favorite = i.favorite;
				i = video;
				i.my_view_count = my_view_count;
				found = true;
			}
		}
		if (!found) {
			video.my_view_count = 1;
			watch_history.push_back(video);
		}
		tidy_history();
		resource_lock.unlock();
	}
}
void history_set_position(const std::string &id, int position) {
	resource_lock.lock();
	for (auto &i : watch_history) {
		if (i.id == id) {
			i.position = position;
			break;
		}
	}
	resource_lock.unlock();
}
bool history_is_favorite(const std::string &id) {
	bool res = false;
	resource_lock.lock();
	for (auto &i : watch_history) {
		if (i.id == id) {
			res = i.favorite;
			break;
		}
	}
	resource_lock.unlock();
	return res;
}
void history_toggle_favorite(HistoryVideo video) {
	video.title_lines = truncate_str(video.title, VIDEO_LIST_TEXT_WIDTH, 2, 0.5, 0.5);
	resource_lock.lock();
	bool found = false;
	for (auto &i : watch_history) {
		if (i.id == video.id) {
			i.favorite = !i.favorite;
			found = true;
			break;
		}
	}
	if (!found) { // the history is disabled or was erased
		video.favorite = true;
		video.my_view_count = 0;
		video.last_watch_time = time(NULL);
		watch_history.push_back(video);
	}
	resource_lock.unlock();
}
int history_get_position(const std::string &id) {
	int res = 0;
	resource_lock.lock();
	for (auto &i : watch_history) {
		if (i.id == id) {
			res = i.position;
			break;
		}
	}
	resource_lock.unlock();
	return res;
}
void history_erase_by_id(const std::string &id) {
	resource_lock.lock();
	std::vector<HistoryVideo> tmp_watch_history;
	for (auto video : watch_history) {
		if (video.id != id) {
			tmp_watch_history.push_back(video);
		}
	}
	watch_history = tmp_watch_history;
	resource_lock.unlock();
}
void history_erase_all() {
	resource_lock.lock();
	// favorites are kept, but not as watched videos
	std::vector<HistoryVideo> favorites;
	for (auto &video : watch_history) {
		if (video.favorite) {
			favorites.push_back(video);
			favorites.back().my_view_count = 0;
			favorites.back().position = 0;
		}
	}
	watch_history = favorites;
	recent_searches.clear();
	resource_lock.unlock();
}
// ------------------------------------------------
QueueResult queue_add(HistoryVideo video) {
	video.title_lines = truncate_str(video.title, VIDEO_LIST_TEXT_WIDTH, 2, 0.5, 0.5);
	QueueResult res = QueueResult::ADDED;
	resource_lock.lock();
	for (auto &i : play_queue) {
		if (i.id == video.id) {
			res = QueueResult::ALREADY_IN;
		}
	}
	if (res == QueueResult::ADDED && play_queue.size() >= QUEUE_MAX) {
		res = QueueResult::FULL;
	}
	if (res == QueueResult::ADDED) {
		play_queue.push_back(video);
	}
	resource_lock.unlock();
	return res;
}
bool queue_remove(const std::string &id) {
	resource_lock.lock();
	size_t old_size = play_queue.size();
	play_queue.erase(std::remove_if(play_queue.begin(), play_queue.end(),
	                                [&](const HistoryVideo &video) { return video.id == id; }),
	                 play_queue.end());
	bool removed = play_queue.size() != old_size;
	resource_lock.unlock();
	return removed;
}
bool queue_pop(HistoryVideo &video) {
	resource_lock.lock();
	bool res = play_queue.size();
	if (res) {
		video = play_queue.front();
		play_queue.erase(play_queue.begin());
	}
	resource_lock.unlock();
	return res;
}
std::vector<HistoryVideo> get_play_queue() {
	resource_lock.lock();
	auto res = play_queue;
	resource_lock.unlock();
	return res;
}
// ------------------------------------------------
void recent_search_erase(const std::string &word) {
	resource_lock.lock();
	recent_searches.erase(std::remove(recent_searches.begin(), recent_searches.end(), word), recent_searches.end());
	resource_lock.unlock();
}
void recent_search_add(const std::string &word) {
	if (!var_history_enabled) {
		return;
	}
	recent_search_erase(word);
	resource_lock.lock();
	recent_searches.insert(recent_searches.begin(), word);
	if (recent_searches.size() > RECENT_SEARCH_MAX) {
		recent_searches.resize(RECENT_SEARCH_MAX);
	}
	resource_lock.unlock();
}
std::vector<std::string> get_recent_searches() {
	resource_lock.lock();
	auto res = recent_searches;
	resource_lock.unlock();
	return res;
}
// ------------------------------------------------
std::vector<HistoryVideo> get_valid_watch_history() {
	resource_lock.lock();
	std::vector<HistoryVideo> res;
	for (auto &video : watch_history) {
		if (video.valid) {
			res.push_back(video);
		}
	}
	resource_lock.unlock();
	return res;
}
