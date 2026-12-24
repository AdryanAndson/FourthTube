#pragma once
#include "ui/views/view.hpp"
#include "youtube_parser/parser.hpp"
#include "data_io/history.hpp"

// adds the video to the queue and tells the user about it
void add_to_queue_with_toast(const HistoryVideo &video);
// holding the view adds the video to the queue; returns `view`
View *make_queueable(View *view, const YouTubeVideoSuccinct &video);
