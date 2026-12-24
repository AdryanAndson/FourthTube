#include "caption.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>

// Only the C++ standard library is used here, so that this file can also be tested on a PC.

static void append_utf8(std::string &out, unsigned long c) {
	if (c < 0x80) {
		out += (char)c;
	} else if (c < 0x800) {
		out += (char)(0xC0 | c >> 6);
		out += (char)(0x80 | (c & 0x3F));
	} else if (c < 0x10000) {
		out += (char)(0xE0 | c >> 12);
		out += (char)(0x80 | (c >> 6 & 0x3F));
		out += (char)(0x80 | (c & 0x3F));
	} else if (c < 0x110000) {
		out += (char)(0xF0 | c >> 18);
		out += (char)(0x80 | (c >> 12 & 0x3F));
		out += (char)(0x80 | (c >> 6 & 0x3F));
		out += (char)(0x80 | (c & 0x3F));
	}
}

static std::string decode_entities(const std::string &in) {
	static const struct {
		const char *name;
		char value;
	} entities[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&nbsp;", ' '}};
	std::string out;
	for (size_t i = 0; i < in.size();) {
		if (in[i] != '&') {
			out += in[i++];
			continue;
		}
		if (i + 2 < in.size() && in[i + 1] == '#') {
			bool hex = in[i + 2] == 'x' || in[i + 2] == 'X';
			const char *start = in.c_str() + i + (hex ? 3 : 2);
			char *end;
			unsigned long c = strtoul(start, &end, hex ? 16 : 10);
			if (end != start && *end == ';') {
				append_utf8(out, c);
				i = end + 1 - in.c_str();
				continue;
			}
		}
		bool found = false;
		for (auto &entity : entities) {
			if (in.compare(i, strlen(entity.name), entity.name) == 0) {
				out += entity.value;
				i += strlen(entity.name);
				found = true;
				break;
			}
		}
		if (!found) {
			out += in[i++];
		}
	}
	return out;
}

// value of an attribute in " t="120" d="3000"", false if there is none
static bool get_attribute(const std::string &tag, const std::string &name, double &value) {
	std::string key = " " + name + "=\"";
	size_t pos = tag.find(key);
	if (pos == std::string::npos) {
		return false;
	}
	value = strtod(tag.c_str() + pos + key.size(), NULL);
	return true;
}

// removes the inner tags, decodes entities and tidies up the spaces
static std::string clean_text(const std::string &content) {
	std::string plain;
	for (size_t i = 0; i < content.size();) {
		if (content[i] == '<') {
			size_t end = content.find('>', i);
			if (end == std::string::npos) {
				break;
			}
			if (content.compare(i, 3, "<br") == 0) {
				plain += '\n';
			}
			i = end + 1;
		} else {
			plain += content[i++];
		}
	}
	// the text of the srv1 format is escaped twice (&amp;#39;)
	plain = decode_entities(decode_entities(plain));

	std::string out;
	for (size_t i = 0; i < plain.size(); i++) {
		char c = plain[i];
		if (plain.compare(i, 3, "\xE2\x80\x8B") == 0) { // zero width space
			i += 2;
		} else if (c == '\n') {
			while (out.size() && out.back() == ' ') {
				out.pop_back();
			}
			if (out.size() && out.back() != '\n') {
				out += c;
			}
		} else if (c == ' ' || c == '\t' || c == '\r') {
			if (out.size() && out.back() != ' ' && out.back() != '\n') {
				out += ' ';
			}
		} else {
			out += c;
		}
	}
	while (out.size() && (out.back() == ' ' || out.back() == '\n')) {
		out.pop_back();
	}
	return out;
}

std::vector<TimedText> parse_timed_text(const std::string &xml) {
	std::vector<TimedText> res;
	bool no_duration = false; // of the last piece
	size_t pos = 0;
	while ((pos = xml.find('<', pos)) != std::string::npos) {
		bool srv3 = xml.compare(pos, 3, "<p ") == 0; // <p t="ms" d="ms"><s>word</s>...</p>
		bool srv1 = xml.compare(pos, 6, "<text ") == 0; // <text start="s" dur="s">line</text>
		if (!srv3 && !srv1) {
			pos++;
			continue;
		}
		size_t tag_end = xml.find('>', pos);
		if (tag_end == std::string::npos) {
			break;
		}
		std::string tag = xml.substr(pos, tag_end - pos);
		pos = tag_end + 1;
		if (tag.back() == '/') {
			continue;
		}
		size_t end = xml.find(srv3 ? "</p>" : "</text>", pos);
		if (end == std::string::npos) {
			break;
		}
		std::string text = clean_text(xml.substr(pos, end - pos));
		pos = end;

		double start, duration = 0;
		if (text.empty() || !get_attribute(tag, srv3 ? "t" : "start", start)) {
			continue;
		}
		bool has_duration = get_attribute(tag, srv3 ? "d" : "dur", duration);
		if (srv3) {
			start /= 1000;
			duration /= 1000;
		}
		if (no_duration) {
			res.back().end_time = std::max<float>(res.back().start_time, start);
		}
		no_duration = !has_duration;
		res.push_back({(float)start, (float)(start + (has_duration ? duration : 5)), text});
	}
	return res;
}

std::string make_timed_text_url(std::string url, const std::string &translation_lang) {
	if (url.size() && url[0] == '/') {
		url = "https://www.youtube.com" + url;
	}
	size_t query = url.find('?');
	std::string res = url.substr(0, query) + "?";
	if (query != std::string::npos) {
		// drop the parameters that are set below, and xosf, which breaks the text layout
		size_t pos = query + 1;
		while (pos < url.size()) {
			size_t next = std::min(url.find('&', pos), url.size());
			std::string param = url.substr(pos, next - pos);
			std::string name = param.substr(0, param.find('='));
			if (param.size() && name != "fmt" && name != "tlang" && name != "xosf") {
				res += param + "&";
			}
			pos = next + 1;
		}
	}
	// srv1 has one entry per line instead of one per word : much smaller, which matters on the old 3DS
	res += "fmt=srv1";
	if (translation_lang != "") {
		res += "&tlang=" + translation_lang;
	}
	return res;
}

bool timed_text_url_needs_token(const std::string &url) {
	size_t query = url.find('?');
	size_t pos = query == std::string::npos ? url.size() : query;
	while (pos < url.size()) {
		size_t next = std::min(url.find('&', pos + 1), url.size());
		std::string param = url.substr(pos + 1, next - pos - 1);
		if (param.compare(0, 4, "exp=") == 0 &&
		    (param.find("xpe") != std::string::npos || param.find("xpv") != std::string::npos)) {
			return true;
		}
		pos = next;
	}
	return false;
}

bool same_language(const std::string &a, const std::string &b) {
	return a != "" && a.substr(0, a.find('-')) == b.substr(0, b.find('-'));
}
