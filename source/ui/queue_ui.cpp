#include "headers.hpp"
#include "ui/queue_ui.hpp"
#include "ui/overlay.hpp"
#include "util/misc_tasks.hpp"

void add_to_queue_with_toast(const HistoryVideo &video) {
	QueueResult result = queue_add(video);
	if (result == QueueResult::ADDED) {
		misc_tasks_request(TASK_SAVE_HISTORY);
		show_toast(LOCALIZED(QUEUE_ADDED));
	} else {
		show_toast(result == QueueResult::FULL ? LOCALIZED(QUEUE_FULL) : LOCALIZED(QUEUE_ALREADY_IN));
	}
}

View *make_queueable(View *view, const YouTubeVideoSuccinct &video) {
	HistoryVideo queue_video;
	queue_video.id = youtube_get_video_id_by_url(video.url);
	queue_video.title = video.title;
	queue_video.author_name = video.author;
	queue_video.length_text = video.duration_text;
	if (youtube_is_valid_video_id(queue_video.id)) {
		view->add_on_long_hold(40, [queue_video](View &view) {
			add_to_queue_with_toast(queue_video);
			view.reset_holding_status(); // releasing it does not open the video
		});
	}
	return view;
}
