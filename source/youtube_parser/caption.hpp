#pragma once
#include <string>
#include <vector>

struct TimedText {
	float start_time; // seconds
	float end_time;
	std::string content;
};
// Parses YouTube's srv1 and srv3 caption formats, both automatic and manual captions
std::vector<TimedText> parse_timed_text(const std::string &xml);
// translation_lang : empty string for no translation
std::string make_timed_text_url(std::string url, const std::string &translation_lang);
// YouTube answers these urls with an empty file unless they come with a token that only a browser can make
bool timed_text_url_needs_token(const std::string &url);
// ignores the region : pt == pt-BR
bool same_language(const std::string &a, const std::string &b);
