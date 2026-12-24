#include "internal_common.hpp"
#include "parser.hpp"
#include "caption.hpp"
#include <iostream>
#include "../variables.hpp"
#include <iomanip>
#include <algorithm>
#include <random>
#include "../oauth/oauth.hpp"
#include "../system/old3ds_guard.hpp"
#include "../system/file.hpp"
#include "rapidjson/prettywriter.h"
#include "rapidjson/stringbuffer.h"

// The caption list comes with the same answer as the streams, so no extra request is needed
static void extract_caption_tracks(RJson player_response, YouTubeVideoDetail &res) {
	RJson captions = player_response["captions"]["playerCaptionsTracklistRenderer"];
	std::vector<YouTubeVideoDetail::CaptionBaseLanguage> tracks;

	for (auto track : captions["captionTracks"].array_items()) {
		YouTubeVideoDetail::CaptionBaseLanguage cur_lang;
		cur_lang.name = get_text_from_object(track["name"]);
		cur_lang.lang = track["languageCode"].string_value();
		cur_lang.is_auto = track["kind"].string_value() == "asr";
		// a video can have both manual and automatic captions in the same language
		cur_lang.id = track["vssId"].string_value();
		if (cur_lang.id == "") {
			cur_lang.id = (cur_lang.is_auto ? "a." : ".") + cur_lang.lang;
		}
		cur_lang.base_url = track["baseUrl"].string_value();
		cur_lang.is_translatable = track["isTranslatable"].bool_value();
		if (cur_lang.base_url == "" || timed_text_url_needs_token(cur_lang.base_url)) {
			continue;
		}
		if (cur_lang.name == "") {
			cur_lang.name = cur_lang.lang;
		}
		tracks.push_back(cur_lang);
	}
	if (tracks.empty()) {
		return;
	}
	res.caption_base_languages = tracks;

	res.caption_translation_languages.clear();
	for (auto translation_lang : captions["translationLanguages"].array_items()) {
		YouTubeVideoDetail::CaptionTranslationLanguage cur_lang;
		cur_lang.name = get_text_from_object(translation_lang["languageName"]);
		cur_lang.id = translation_lang["languageCode"].string_value();
		res.caption_translation_languages.push_back(cur_lang);
	}
	if (res.caption_translation_languages.empty()) {
		// only the browser clients list them, but the translation itself works for the others too
		res.caption_translation_languages = {{"Português", "pt"}, {"English", "en"},  {"Español", "es"},
		                                     {"Français", "fr"},  {"Deutsch", "de"},  {"Italiano", "it"},
		                                     {"日本語", "ja"},    {"한국어", "ko"},   {"简体中文", "zh-Hans"},
		                                     {"Русский", "ru"},   {"Nederlands", "nl"}, {"Polski", "pl"}};
	}
}

static bool extract_player_data(Document &json_root, RJson player_response, YouTubeVideoDetail &res) {
	res.playability_status = player_response["playabilityStatus"]["status"].string_value();
	res.playability_reason = player_response["playabilityStatus"]["reason"].string_value();
	res.is_upcoming = player_response["videoDetails"]["isUpcoming"].bool_value();
	res.livestream_type = player_response["videoDetails"]["isLiveContent"].bool_value()
	                          ? YouTubeVideoDetail::LivestreamType::LIVESTREAM
	                          : YouTubeVideoDetail::LivestreamType::PREMIERE;

	// extract stream formats
	std::vector<RJson> formats;
	for (auto i : player_response["streamingData"]["formats"].array_items()) {
		formats.push_back(i);
	}
	for (auto i : player_response["streamingData"]["adaptiveFormats"].array_items()) {
		formats.push_back(i);
	}

	for (auto &i : formats) {
		i.set_str(json_root, "url",
		          url_decode(i["url"].string_value())
		              .c_str()); // something like %2C still appears in the url, so decode them back
	}

	res.stream_fragment_len = -1;
	res.is_livestream = false;
	std::vector<RJson> audio_formats, video_formats;
	for (auto i : formats) {
		// std::cerr << i["itag"].int_value() << " : " << (i["contentLength"].string_value().size() ? "Yes" : "No") <<
		// std::endl; if (i["contentLength"].string_value() == "") continue;
		if (i.has_key("targetDurationSec")) {
			int new_stream_fragment_len = i["targetDurationSec"].int_value();
			if (res.stream_fragment_len != -1 && res.stream_fragment_len != new_stream_fragment_len) {
				debug_warning("[unexp] diff targetDurationSec for diff streams");
			}
			res.stream_fragment_len = new_stream_fragment_len;
			res.is_livestream = true;
		}
		if (i["approxDurationMs"].string_value() != "") {
			res.duration_ms = stoll(i["approxDurationMs"].string_value());
		}

		if (i["type"].string_value() == "FORMAT_STREAM_TYPE_OTF") {
			continue;
		}
		auto mime_type = i["mimeType"].string_value();
		if (mime_type.substr(0, 5) == "video") {
			// H.264 is virtually the only playable video codec
			if (mime_type.find("avc1") != std::string::npos) {
				video_formats.push_back(i);
			}
		} else if (mime_type.substr(0, 5) == "audio") {
			// We can modify ffmpeg to support opus
			if (mime_type.find("mp4a") != std::string::npos) {
				audio_formats.push_back(i);
			}
		} else {
		} // ???
	}
	// audio
	{
		res.audio_stream_url = "";
		for (auto i : audio_formats) {
			if (i["itag"].int_value() == 140) {
				res.audio_stream_url = i["url"].string_value();
			}
		}

		if (res.audio_stream_url == "" && audio_formats.size()) {
			res.audio_stream_url = audio_formats[0]["url"].string_value();
		}
	}
	// video
	{
		std::map<int, int> itag_to_resolution = {{160, 144}, {133, 240}, {134, 360}, {135, 480}};

		for (auto i : video_formats) {
			int cur_itag = i["itag"].int_value();
			std::string url = i["url"].string_value();
			int height = i["height"].int_value(); // Video resolution height

			// Check if the height matches any value in itag_to_resolution
			int resolution =
			    (std::find_if(itag_to_resolution.begin(), itag_to_resolution.end(),
			                  [&](const auto &pair) { return pair.second == height; }) != itag_to_resolution.end())
			        ? height
			        : (itag_to_resolution.count(cur_itag) ? itag_to_resolution[cur_itag] : 0);

			// Store the stream URL by resolution
			if (resolution > 0) {
				res.video_stream_urls[resolution] = url;
			}
		}
		// both_stream_url : search for itag 18
		for (auto i : video_formats) {
			if (i["itag"].int_value() == 18) {
				res.both_stream_url = i["url"].string_value();
				break;
			}
		}
	}

	extract_caption_tracks(player_response, res);

	return true;
}

static void extract_like_dislike_counts(RJson buttons, YouTubeVideoDetail &res) {
	res.like_count_str = "0";    // Default to "0" for like count
	res.dislike_count_str = "0"; // Default to "0" for dislike count

	for (auto button : buttons.array_items()) {
		if (button.has_key("slimMetadataToggleButtonRenderer")) { // legacy?
			auto get_text = [](RJson button) -> std::string {
				auto content = get_text_from_object(button["button"]["toggleButtonRenderer"]["defaultText"]);
				if (content.size() && !isdigit(content[0])) {
					return "0"; // Default to "0" if not a number
				}
				return content;
			};

			if (button["slimMetadataToggleButtonRenderer"]["isLike"].bool_value()) {
				res.like_count_str = get_text(button["slimMetadataToggleButtonRenderer"]);
			}
			if (button["slimMetadataToggleButtonRenderer"]["isDislike"].bool_value()) {
				res.dislike_count_str = get_text(button["slimMetadataToggleButtonRenderer"]);
			}
			if (button["slimMetadataToggleButtonRenderer"]["target"]["videoId"].is_valid()) {
				res.id = button["slimMetadataToggleButtonRenderer"]["target"]["videoId"].string_value();
			}
		}

		if (button.has_key("slimMetadataButtonRenderer") &&
		    button["slimMetadataButtonRenderer"]["button"].has_key("segmentedLikeDislikeButtonRenderer")) { // old?
			auto renderer = button["slimMetadataButtonRenderer"]["button"]["segmentedLikeDislikeButtonRenderer"];
			auto get_text = [](RJson button) -> std::string {
				auto text = get_text_from_object(button["toggleButtonRenderer"]["defaultText"]);
				if (text.size() && !isdigit(text[0])) {
					return "0"; // Default to "0" if not a number
				}
				return text;
			};
			res.like_count_str = get_text(renderer["likeButton"]);
			res.dislike_count_str = get_text(renderer["dislikeButton"]);
		}

		if (button.has_key("slimMetadataButtonRenderer") &&
		    button["slimMetadataButtonRenderer"]["button"].has_key("segmentedLikeDislikeButtonViewModel")) {
			auto get_text_from_view_model = [](RJson button) -> std::string {
				auto text = button["slimMetadataButtonRenderer"]["button"]["segmentedLikeDislikeButtonViewModel"]
				                  ["likeButtonViewModel"]["likeButtonViewModel"]["toggleButtonViewModel"]
				                  ["toggleButtonViewModel"]["defaultButtonViewModel"]["buttonViewModel"]["title"]
				                      .string_value();
				if (text.size() && !isdigit(text[0])) {
					return "0"; // Default to "0" if not a number
				}
				return text;
			};
			res.like_count_str = get_text_from_view_model(button);
			res.dislike_count_str = get_text_from_view_model(button); // Update the dislike count similarly
		}
	}
}

static void extract_owner(RJson slimOwnerRenderer, YouTubeVideoDetail &res) {
	res.author.id = slimOwnerRenderer["navigationEndpoint"]["browseEndpoint"]["browseId"].string_value();
	// !!! res.author.url = slimOwnerRenderer["channelUrl"].string_value();
	res.author.name = slimOwnerRenderer["channelName"].string_value();
	res.author.subscribers = get_text_from_object(slimOwnerRenderer["expandedSubtitle"]);
	res.author.icon_url = get_thumbnail_url_exact(slimOwnerRenderer["thumbnail"]["thumbnails"], 72);
}

static void extract_item(RJson content, YouTubeVideoDetail &res) {
	if (content.has_key("slimVideoMetadataRenderer")) {
		RJson metadata_renderer = content["slimVideoMetadataRenderer"];
		res.title = get_text_from_object(metadata_renderer["title"]);
		res.description = get_text_from_object(metadata_renderer["description"]);
		res.views_str = get_text_from_object(metadata_renderer["expandedSubtitle"]);
		res.publish_date = get_text_from_object(metadata_renderer["dateText"]);
		extract_like_dislike_counts(metadata_renderer["buttons"], res);
		extract_owner(metadata_renderer["owner"]["slimOwnerRenderer"], res);
	} else if (content.has_key("compactVideoRenderer")) {
		res.suggestions.push_back(parse_succinct_video(content["compactVideoRenderer"]));
	} else if (content.has_key("compactAutoplayRenderer")) {
		for (auto j : content["compactAutoplayRenderer"]["contents"].array_items()) {
			if (j.has_key("videoWithContextRenderer")) {
				res.suggestions.push_back(parse_succinct_video(j["videoWithContextRenderer"]));
			}
		}
	} else if (content.has_key("videoWithContextRenderer")) {
		res.suggestions.push_back(parse_succinct_video(content["videoWithContextRenderer"]));
	} else if (content.has_key("continuationItemRenderer")) {
		res.suggestions_continue_token =
		    content["continuationItemRenderer"]["continuationEndpoint"]["continuationCommand"]["token"].string_value();
	} else if (content.has_key("compactRadioRenderer") || content.has_key("compactPlaylistRenderer")) {
		auto playlist_renderer = content.has_key("compactRadioRenderer") ? content["compactRadioRenderer"]
		                                                                 : content["compactPlaylistRenderer"];

		YouTubePlaylistSuccinct cur_list;
		cur_list.title = get_text_from_object(playlist_renderer["title"]);
		cur_list.video_count_str = get_text_from_object(playlist_renderer["videoCountText"]);
		for (auto thumbnail : playlist_renderer["thumbnail"]["thumbnails"].array_items()) {
			if (thumbnail["url"].string_value().find("/default.jpg") != std::string::npos) {
				cur_list.thumbnail_url = thumbnail["url"].string_value();
			}
		}

		cur_list.url = convert_url_to_mobile(playlist_renderer["shareUrl"].string_value());
		if (!starts_with(cur_list.url, "https://m.youtube.com/watch", 0)) {
			if (starts_with(cur_list.url, "https://m.youtube.com/playlist?", 0)) {
				auto params = parse_parameters(
				    cur_list.url.substr(std::string("https://m.youtube.com/playlist?").size(), cur_list.url.size()));
				auto playlist_id = params["list"];
				auto video_id = get_video_id_from_thumbnail_url(cur_list.thumbnail_url);
				cur_list.url = "https://m.youtube.com/watch?v=" + video_id + "&list=" + playlist_id;
			} else {
				debug_warning("unknown playlist url");
				return;
			}
		}

		res.suggestions.push_back(YouTubeSuccinctItem(cur_list));
	}
}

std::string format_count(int count) {
	std::stringstream ss;
	if (count >= 1000000) {
		ss << std::fixed << std::setprecision(1) << (count / 1000000.0) << "M";
	} else if (count >= 1000) {
		ss << std::fixed << std::setprecision(1) << (count / 1000.0) << "k";
	} else {
		ss << count;
	}
	return ss.str();
}

std::string format_with_commas(int number) {
	std::string num_str = std::to_string(number);
	std::string result;
	int count = 0;
	std::string::size_type length = num_str.length();

	for (auto it = num_str.rbegin(); it != num_str.rend(); ++it) {
		result += *it;
		++count;
		if (count % 3 == 0 && count != static_cast<int>(length)) {
			result += ',';
		}
	}

	std::reverse(result.begin(), result.end());
	return result;
}

void fetch_like_dislike_counts(const std::string &video_id, YouTubeVideoDetail &res) {
	std::string api_url = "https://returnyoutubedislikeapi.com/votes?videoId=" + video_id;

	std::map<std::string, std::string> headers;
	auto response = http_get(api_url, headers);

	logger.info("Raw JSON response", response.second);

	if (response.first) {
		rapidjson::Document document;
		std::string error;

		RJson data = RJson::parse(document, response.second.c_str(), error);

		if (data.is_valid()) {

			if (data.has_key("likes")) {
				int likes = data["likes"].int_value();
				res.like_count_str = var_full_dislike_like_count ? format_with_commas(likes) : format_count(likes);
				logger.info("Like count", res.like_count_str);
			}

			if (data.has_key("dislikes")) {
				int dislikes = data["dislikes"].int_value();
				res.dislike_count_str =
				    var_full_dislike_like_count ? format_with_commas(dislikes) : format_count(dislikes);
				logger.info("Dislike count", res.dislike_count_str);
			}
		} else {
			res.like_count_str = "Error";
			res.dislike_count_str = "Error";
			std::cerr << "JSON Parsing Error: " << error << std::endl;
		}
	} else {
		res.like_count_str = "N/A";
		res.dislike_count_str = "N/A";
	}
}

static void extract_metadata(RJson data, YouTubeVideoDetail &res) {
	{
		// Check for Android VR format
		auto tabbed_results =
		    data["contents"]["singleColumnWatchNextResults"]["results"]["watchNextTabbedResultsRenderer"];
		if (tabbed_results.is_valid()) {
			// Android VR format
			bool metadata_extracted = false;
			for (auto tab : tabbed_results["tabs"].array_items()) {
				if (tab.has_key("tabRenderer")) {
					auto tab_contents = tab["tabRenderer"]["content"]["sectionListRenderer"]["contents"];
					for (auto section : tab_contents.array_items()) {
						if (section.has_key("itemSectionRenderer")) {
							for (auto item : section["itemSectionRenderer"]["contents"].array_items()) {
								if (item.has_key("videoMetadataRenderer") && !metadata_extracted) {
									auto metadata = item["videoMetadataRenderer"];
									res.title = get_text_from_object(metadata["title"]);
									res.views_str = get_text_from_object(metadata["viewCountText"]);
									res.description = get_text_from_object(metadata["description"]);
									res.publish_date = get_text_from_object(metadata["dateText"]);
									if (metadata.has_key("owner")) {
										auto owner = metadata["owner"]["videoOwnerRenderer"];
										res.author.name = get_text_from_object(owner["title"]);
										res.author.subscribers = get_text_from_object(owner["subscriberCountText"]);
										// Check if this is a collaboration channel
										if (owner.has_key("title") && owner["title"].has_key("runs")) {
											res.author.is_collaboration =
											    owner["title"]["runs"].array_items().size() > 1;
										}
										if (owner.has_key("navigationEndpoint")) {
											res.author.id = owner["navigationEndpoint"]["browseEndpoint"]["browseId"]
											                    .string_value();
										}
										if (owner.has_key("thumbnail")) {
											auto thumbnails = owner["thumbnail"]["thumbnails"].array_items();
											if (!thumbnails.empty()) {
												res.author.icon_url = thumbnails[0]["url"].string_value();
											}
										}
									}
									metadata_extracted = true;
									res.metadata_from_android_vr = true;
								} else {
									extract_item(item, res);
								}
							}
							if (section["itemSectionRenderer"].has_key("continuations")) {
								for (auto continuation :
								     section["itemSectionRenderer"]["continuations"].array_items()) {
									if (continuation.has_key("nextContinuationData")) {
										res.suggestions_continue_token =
										    continuation["nextContinuationData"]["continuation"].string_value();
									}
								}
							}
						}
					}
				}
			}
		} else {
			// MWEB format
			auto contents = data["contents"]["singleColumnWatchNextResults"]["results"]["results"]["contents"];
			for (auto content : contents.array_items()) {
				if (content.has_key("itemSectionRenderer")) {
					for (auto i : content["itemSectionRenderer"]["contents"].array_items()) {
						extract_item(i, res);
					}
				} else if (content.has_key("slimVideoMetadataSectionRenderer")) {
					for (auto i : content["slimVideoMetadataSectionRenderer"]["contents"].array_items()) {
						if (i.has_key("slimVideoInformationRenderer")) {
							res.title = get_text_from_object(i["slimVideoInformationRenderer"]["title"]);
						}
						if (i.has_key("slimOwnerRenderer")) {
							extract_owner(i["slimOwnerRenderer"], res);
						}
						if (i.has_key("slimVideoDescriptionRenderer")) {
							res.description = get_text_from_object(i["slimVideoDescriptionRenderer"]["description"]);
						}
						if (i.has_key("videoMetadataViewModel")) {
							auto vm = i["videoMetadataViewModel"];
							if (vm["title"].has_key("content")) {
								res.title = vm["title"]["content"].string_value();
							}
						}
						if (i.has_key("compactifyVideoActionBarViewModel")) {
							auto header = i["compactifyVideoActionBarViewModel"]["channelBar"]
							               ["compactChannelBarViewModel"]["channelBarHeader"]
							               ["channelBarHeaderViewModel"];
							if (header.is_valid()) {
								if (header["title"].string_value() != "") {
									res.author.name = header["title"].string_value();
								}
								if (header["subtitle"].string_value() != "") {
									res.author.subscribers = header["subtitle"].string_value();
								}
								auto browse_id =
								    header["onTap"]["innertubeCommand"]["browseEndpoint"]["browseId"].string_value();
								if (browse_id != "") {
									res.author.id = browse_id;
								}
								auto sources = header["avatar"]["avatarViewModel"]["image"]["sources"];
								if (sources.is_valid()) {
									res.author.icon_url = get_thumbnail_url_exact(sources, 72);
								}
							}
						}
					}
				}
			}
		}
	}

	fetch_like_dislike_counts(res.id, res);

	RJson playlist_object = data["contents"]["singleColumnWatchNextResults"]["playlist"]["playlist"];
	if (playlist_object.is_valid()) {
		res.playlist.id = playlist_object["playlistId"].string_value();
		res.playlist.selected_index = -1;
		res.playlist.author_name = get_text_from_object(playlist_object["ownerName"]);
		res.playlist.title = playlist_object["title"].string_value();
		res.playlist.total_videos = playlist_object["totalVideos"].int_value();
		for (auto playlist_item : playlist_object["contents"].array_items()) {
			if (playlist_item.has_key("playlistPanelVideoRenderer")) {
				auto renderer = playlist_item["playlistPanelVideoRenderer"];
				YouTubeVideoSuccinct cur_video = parse_succinct_video(renderer);
				if (cur_video.url != "") {
					cur_video.url += "&list=" + res.playlist.id;
				}
				if (renderer["selected"].bool_value()) {
					res.playlist.selected_index = res.playlist.videos.size();
				}
				res.playlist.videos.push_back(cur_video);
			}
		}
	}
	res.comment_continue_type = -1;
	res.comments_disabled = true;
	for (auto i : data["engagementPanels"].array_items()) {
		for (auto j :
		     i["engagementPanelSectionListRenderer"]["content"]["sectionListRenderer"]["continuations"].array_items()) {
			if (j.has_key("reloadContinuationData")) {
				res.comment_continue_token = j["reloadContinuationData"]["continuation"].string_value();
				// Force type 1 for Android VR format
				res.comment_continue_type = res.metadata_from_android_vr ? 1 : 0;
				res.comments_disabled = false;
			}
		}
		for (auto j :
		     i["engagementPanelSectionListRenderer"]["content"]["sectionListRenderer"]["contents"].array_items()) {
			for (auto k : j["itemSectionRenderer"]["contents"].array_items()) {
				if (k.has_key("continuationItemRenderer")) {
					res.comment_continue_token =
					    k["continuationItemRenderer"]["continuationEndpoint"]["continuationCommand"]["token"]
					        .string_value();
					res.comment_continue_type = 1;
					res.comments_disabled = false;
				}
			}
		}
		for (auto j :
		     i["engagementPanelSectionListRenderer"]["content"]["structuredDescriptionContentRenderer"]["items"]
		         .array_items()) {
			if (j["expandableVideoDescriptionBodyRenderer"].has_key("descriptionBodyText")) {
				res.description =
				    get_text_from_object(j["expandableVideoDescriptionBodyRenderer"]["descriptionBodyText"]);
			}
			if (j["expandableVideoDescriptionBodyRenderer"].has_key("attributedDescriptionBodyText")) {
				res.description =
				    j["expandableVideoDescriptionBodyRenderer"]["attributedDescriptionBodyText"]["content"]
				        .string_value();
			}
			if (j.has_key("videoDescriptionHeaderRenderer")) {
				auto hdr = j["videoDescriptionHeaderRenderer"];
				res.publish_date = get_text_from_object(hdr["publishDate"]);
				res.views_str = get_text_from_object(hdr["views"]);
				if (res.title.empty()) {
					res.title = get_text_from_object(hdr["title"]);
				}
				if (res.author.name.empty()) {
					res.author.name = get_text_from_object(hdr["channel"]);
				}
				if (res.author.id.empty()) {
					res.author.id = hdr["channelNavigationEndpoint"]["browseEndpoint"]["browseId"].string_value();
				}
				if (res.author.icon_url.empty()) {
					res.author.icon_url = get_thumbnail_url_exact(hdr["channelThumbnail"]["thumbnails"], 72);
				}
			}
			if (j.has_key("videoDescriptionInfocardsSectionRenderer")) {
				auto ic = j["videoDescriptionInfocardsSectionRenderer"];
				std::string sub_text = get_text_from_object(ic["sectionSubtitle"]);
				if (!sub_text.empty()) {
					res.author.subscribers = sub_text;
				}
				if (res.author.name.empty()) {
					res.author.name = get_text_from_object(ic["sectionTitle"]);
				}
				if (res.author.id.empty()) {
					res.author.id = ic["channelEndpoint"]["browseEndpoint"]["browseId"].string_value();
				}
				if (res.author.icon_url.empty()) {
					res.author.icon_url = get_thumbnail_url_exact(ic["channelAvatar"]["thumbnails"], 72);
				}
			}
		}
	}
}

static std::string extractVisitorData() {
	std::string url = "https://www.youtube.com/sw.js_data";
	std::map<std::string, std::string> headers = {{"Origin", "https://www.youtube.com"},
	                                              {"Referer", "https://www.youtube.com/"}};
	auto response = http_get(url, headers);

	if (response.first) {
		std::string json_content = response.second;
		const std::string unwanted_prefix = ")]}'\n";
		if (json_content.find(unwanted_prefix) == 0) {
			json_content = json_content.substr(unwanted_prefix.size());
		}

		rapidjson::Document document;
		std::string error;
		RJson data = RJson::parse(document, json_content.c_str(), error);

		if (data.is_valid()) {
			std::string visitor_data = data[static_cast<size_t>(0)][static_cast<size_t>(2)][static_cast<size_t>(0)]
			                               [static_cast<size_t>(0)][static_cast<size_t>(13)]
			                                   .string_value();
			logger.info("Visitor Data", "Fetched new visitor data: " + visitor_data);
			return visitor_data;
		} else {
			logger.error("Visitor Data", "JSON Parsing Error: " + error);
			return "";
		}
	} else {
		logger.error("Visitor Data", "Failed to fetch visitor data");
		return "";
	}
}

// Player clients that hand out plain stream urls. The contexts follow yt-dlp's (extractor/youtube/_base.py, Dec 2026).
// The indexes match var_player_response.
struct PlayerClient {
	const char *name;
	const char *id;      // X-YouTube-Client-Name
	const char *version; // X-YouTube-Client-Version, the same as in `context`
	const char *context;
	const char *user_agent;
};
static const PlayerClient player_clients[] = {
    {"iOS Producer", "92", "0.147.945",
     R"("clientName": "IOS_PRODUCER","clientVersion": "0.147.945","deviceMake": "Apple","deviceModel": "iPhone16,2","osName": "iPhone","osVersion": "18.3.2.22D82")",
     "com.google.ios.youtubeproducer/0.147.945 (iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)"},
    {"Android VR", "28", "1.65.10",
     R"("clientName": "ANDROID_VR","clientVersion": "1.65.10","deviceMake": "Oculus","deviceModel": "Quest 3","androidSdkVersion": 32,"osName": "Android","osVersion": "12L")",
     "com.google.android.apps.youtube.vr.oculus/1.65.10 (Linux; U; Android 12L; eureka-user "
     "Build/SQ3A.220605.009.A1) gzip"},
    {"visionOS", "101", "1.02",
     R"("clientName": "VISIONOS","clientVersion": "1.02","deviceMake": "Apple","deviceModel": "RealityDevice17,1","osName": "visionOS","osVersion": "26.5.23O471")",
     "Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 "
     "Safari/605.1.15"},
    // Not used for videos (its streams need a token), only as a last resort for the caption list
    {"Mobile web", "2", "2.20260708.05.00", R"("clientName": "MWEB","clientVersion": "2.20260708.05.00")",
     "Mozilla/5.0 (iPad; CPU OS 16_7_10 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/16.6 "
     "Mobile/15E148 Safari/604.1,gzip(gfe)"},
};
static constexpr int PLAYER_CLIENT_NUM = 3; // the ones that can be used for videos
static constexpr int CAPTION_ONLY_CLIENT = 3;

// the n-th client to try : the one from the settings first, then visionOS, iOS Producer and Android VR
static int get_player_client(int n) {
	static const int preference[] = {2, 0, 1};
	std::vector<int> order = {var_player_response};
	for (int i : preference) {
		if (i != var_player_response) {
			order.push_back(i);
		}
	}
	return order[n % PLAYER_CLIENT_NUM];
}
static std::string get_player_request(int client, const std::string &video_id, const std::string &playlist_id,
                                      const std::string &visitor_data) {
	return "{\"videoId\": \"" + video_id + "\", " +
	       (playlist_id.empty() ? "" : "\"playlistId\": \"" + playlist_id + "\", ") +
	       "\"context\": {\"client\": {\"hl\": \"" + language_code + "\",\"gl\": \"" + country_code + "\"," +
	       player_clients[client].context + ",\"userAgent\": \"" + player_clients[client].user_agent +
	       "\"" + (visitor_data.empty() ? "" : ",\"visitorData\": \"" + visitor_data + "\"") +
	       "}}, \"playbackContext\": {\"contentPlaybackContext\": {\"html5Preference\": \"HTML5_PREF_WANTS\"}}, "
	       "\"contentCheckOk\": true, \"racyCheckOk\": true}";
}

static std::map<std::string, std::string> get_player_headers(int client, const std::string &visitor_data) {
	std::map<std::string, std::string> headers = {{"User-Agent", player_clients[client].user_agent},
	                                              {"X-YouTube-Client-Name", player_clients[client].id},
	                                              {"X-YouTube-Client-Version", player_clients[client].version},
	                                              {"Origin", "https://www.youtube.com"}};
	if (!visitor_data.empty()) {
		headers["X-Goog-Visitor-Id"] = visitor_data;
	}
	return headers;
}
static void write_player_diag(const std::string &client, const YouTubeVideoDetail &res) {
	std::string qualities;
	for (auto &i : res.video_stream_urls) {
		qualities += std::to_string(i.first) + "p ";
	}
	old3ds_diag_write("video " + res.id + " via " + client + " : " + res.playability_status + " " +
	                  res.playability_reason + " | " + qualities + (res.audio_stream_url != "" ? "audio " : "") +
	                  (res.both_stream_url != "" ? "combined" : ""));
}

// the old 3DS can't decode the 360p combined stream in time, so it needs separate streams
static bool has_usable_streams(const YouTubeVideoDetail &res) {
	return res.is_playable() && (var_is_new3ds || (res.audio_stream_url != "" && res.video_stream_urls.size()));
}

// Some urls are only refused when they are actually downloaded : the next load of that video starts from another client.
static std::string failed_video_id;
static int failed_client_num = 0;
void youtube_report_stream_failure(const std::string &url) {
	std::string id = youtube_get_video_id_by_url(url);
	failed_client_num = id == failed_video_id ? failed_client_num + 1 : 1;
	failed_video_id = id;
}

YouTubeVideoDetail youtube_load_video_page(std::string url) {
	YouTubeVideoDetail res = YouTubeVideoDetail();

	res.id = youtube_get_video_id_by_url(url);
	if (res.id.empty()) {
		res.error = "Not a video URL: " + url;
		return res;
	}

	std::string playlist_id = youtube_get_playlist_id_by_url(url);

	std::string video_content;
	std::string visitor_data = extractVisitorData();
	res.visitor_data = visitor_data;

	// Use Android VR client when authenticated, regardless of var_player_response setting
	// (unless its streams have just been refused)
	bool use_android_vr = OAuth::is_authenticated() && res.id != failed_video_id;
	int first_client = res.id == failed_video_id ? failed_client_num : 0;

	if (use_android_vr) {
		video_content =
		    R"({"videoId": "%0", %1"context": {"client": {"hl": "%2","gl": "%3","clientName": "ANDROID_VR","clientVersion": "1.65.10","deviceMake": "Oculus","deviceModel": "Quest 3","androidSdkVersion": "34","osName": "Android","osVersion": "14","visitorData": "%4"}}, "playbackContext": {"contentPlaybackContext": {"signatureTimestamp": "0"}}, "contentCheckOk": true, "racyCheckOk": true})";
	} else {
		if (var_player_response < 0 || var_player_response >= PLAYER_CLIENT_NUM) {
			logger.error("appdata", "Invalid value for player_response has been set. Falling back to visionOS!");
			var_player_response = 2;
			misc_tasks_request(TASK_SAVE_SETTINGS);
		}
		video_content = get_player_request(get_player_client(first_client), res.id, playlist_id, visitor_data);
	}
	str_replace_all(video_content, "%0", res.id);
	str_replace_all(video_content, "%1",
	                playlist_id.empty() ? "" : "\"playlistId\": \"" + playlist_id + "\", ");
	str_replace_all(video_content, "%2", language_code);
	str_replace_all(video_content, "%3", country_code);
	str_replace_all(video_content, "%4", visitor_data);

	std::string post_content;
	if (use_android_vr) {
		post_content =
		    R"({"videoId": "%0", %1"context": {"client": {"hl": "%2","gl": "%3","clientName": "ANDROID_VR","clientVersion": "1.65.10","deviceMake": "Oculus","deviceModel": "Quest 3","androidSdkVersion": "34","osName": "Android","osVersion": "14","visitorData": "%4"}}, "playbackContext": {"contentPlaybackContext": {"signatureTimestamp": "0"}}})";
	} else {
		post_content =
		    R"({"videoId": "%0", %1"context": {"client": {"hl": "%2","gl": "%3","clientName": "MWEB","clientVersion": "2.20241202.07.00"}}, "playbackContext": {"contentPlaybackContext": {"signatureTimestamp": "0"}}})";
	}
	str_replace_all(post_content, "%0", res.id);
	str_replace_all(post_content, "%1",
	                playlist_id.empty() ? "" : "\"playlistId\": \"" + playlist_id + "\", ");
	str_replace_all(post_content, "%2", language_code);
	str_replace_all(post_content, "%3", country_code);
	str_replace_all(post_content, "%4", visitor_data);

	std::string urls[2] = {get_innertube_api_url("next"), get_innertube_api_url("player")};

	std::map<std::string, std::string> headers;
	if (use_android_vr) {
		headers["Authorization"] = "Bearer " + OAuth::get_access_token();
		debug_info("Using authenticated Android VR client");
	}

	debug_info("accessing(multi)...");
	std::vector<NetworkResult> results;
	bool success = true;
	{
		std::vector<HttpRequest> requests;
		requests.push_back(http_post_json_request(urls[0], post_content, headers));
		auto player_headers = headers;
		if (!use_android_vr) {
			player_headers = get_player_headers(get_player_client(first_client), visitor_data);
		}
		requests.push_back(http_post_json_request(urls[1], video_content, player_headers));

		results = thread_network_session_list.perform(requests);
		for (int i = 0; i < 2; i++) {
			if (results[i].fail) {
				res.error = "[v-#" + std::to_string(i) + "] Network request failed";
				debug_error(res.error);
				success = false;
			}
		}
	}

	if (success) {
		for (int i = 0; i < 2; i++) {
			if (!results[i].data.empty()) {
				results[i].data.push_back('\0');
				parse_json_destructive((char *)&results[i].data[0],
				                       [&](Document &json_root, RJson data) {
					                       if (i == 0) {
						                       extract_metadata(data, res);
					                       } else {
						                       extract_player_data(json_root, data, res);
					                       }
				                       },
				                       [&](const std::string &error) {
					                       res.error = "[v-#" + std::to_string(i) + "] " + error;
					                       debug_error(res.error);
				                       });
			} else {
				res.error = "Empty response data for URL index: " + std::to_string(i);
				debug_error(res.error);
				success = false;
			}
		}

		if (!use_android_vr) {
			res.player_client = get_player_client(first_client);
		}
		write_player_diag(use_android_vr ? "account" : player_clients[get_player_client(first_client)].name, res);
		// If this client got nothing we can play, ask the others
		for (int i = use_android_vr ? 0 : 1; i < PLAYER_CLIENT_NUM && !has_usable_streams(res) && !res.is_upcoming;
		     i++) {
			int client = get_player_client(first_client + i);
			logger.caution("yt-client", res.playability_status + ", trying " + player_clients[client].name);

			auto fallback_result =
			    http_post_json(get_innertube_api_url("player"),
			                   get_player_request(client, res.id, playlist_id, visitor_data),
			                   get_player_headers(client, visitor_data));
			if (!fallback_result.first || fallback_result.second.empty()) {
				debug_error("[v-fallback] Network request failed");
				continue;
			}
			// keep the previous answer if this one is even less useful
			YouTubeVideoDetail attempt = YouTubeVideoDetail();
			attempt.id = res.id;
			std::vector<char> fallback_data(fallback_result.second.begin(), fallback_result.second.end());
			fallback_data.push_back('\0');
			bool parsed = false;
			parse_json_destructive(
			    (char *)&fallback_data[0],
			    [&](Document &json_root, RJson data) {
				    extract_player_data(json_root, data, attempt);
				    parsed = true;
			    },
			    [&](const std::string &error) { debug_error("[v-fallback] " + error); });
			if (parsed) {
				write_player_diag(player_clients[client].name, attempt);
			}
			if (parsed && (has_usable_streams(attempt) || (attempt.is_playable() && !res.is_playable()))) {
				res.playability_status = attempt.playability_status;
				res.playability_reason = attempt.playability_reason;
				res.is_upcoming = attempt.is_upcoming;
				res.livestream_type = attempt.livestream_type;
				res.is_livestream = attempt.is_livestream;
				res.stream_fragment_len = attempt.stream_fragment_len;
				res.duration_ms = attempt.duration_ms;
				res.audio_stream_url = attempt.audio_stream_url;
				res.video_stream_urls = attempt.video_stream_urls;
				res.both_stream_url = attempt.both_stream_url;
				res.caption_base_languages = attempt.caption_base_languages;
				res.caption_translation_languages = attempt.caption_translation_languages;
				res.player_client = client;
			}
		}
		if (!has_usable_streams(res)) {
			logger.error("yt-client", res.id + " has no usable stream : " + res.playability_status + " " +
			                              res.playability_reason);
		}
	}

	if (res.id != "") {
		res.succinct_thumbnail_url = youtube_get_video_thumbnail_url_by_id(res.id);
	}
	if (res.title != "" && res.id != "") {
		HistoryVideo video;
		video.id = res.id;
		video.title = res.title;
		video.author_name = res.author.name;
		video.length_text = Util_convert_seconds_to_time((double)res.duration_ms / 1000);
		video.my_view_count = 1;
		video.last_watch_time = time(NULL);
		add_watched_video(video);
		misc_tasks_request(TASK_SAVE_HISTORY);
	}

	if (success) {
		debug_info(res.title.empty() ? "preason: " + res.playability_reason : res.title);
	}

	return res;
}

void YouTubeVideoDetail::load_more_suggestions() {
	if (suggestions_continue_token == "") {
		error = "suggestion continue token empty";
		return;
	}

	// POST to get more results
	std::string post_content;
	std::map<std::string, std::string> headers;

	if (metadata_from_android_vr && OAuth::is_authenticated()) {
		post_content =
		    R"({"context": {"client": {"hl": "%0", "gl": "%1", "clientName": "ANDROID_VR", "clientVersion": "1.65.10", "deviceMake": "Oculus", "deviceModel": "Quest 3", "androidSdkVersion": "34", "osName": "Android", "osVersion": "14"}}, "continuation": ")" +
		    suggestions_continue_token + "\"}";
		headers["Authorization"] = "Bearer " + OAuth::get_access_token();
	} else {
		post_content =
		    R"({"context": {"client": {"hl": "%0", "gl": "%1", "clientName": "MWEB", "clientVersion": "2.20241202.07.00", "utcOffsetMinutes": 0}, "request": {}, "user": {}}, "continuation": ")" +
		    suggestions_continue_token + "\"}";
	}

	str_replace_all(post_content, "%0", language_code);
	str_replace_all(post_content, "%1", country_code);

	access_and_parse_json(
	    [&]() { return http_post_json(get_innertube_api_url("next"), post_content, headers); },
	    [&](Document &, RJson yt_result) {
		    suggestions_continue_token = "";

		    // Android VR format
		    if (yt_result.has_key("continuationContents")) {
			    auto continuation_contents = yt_result["continuationContents"]["itemSectionContinuation"];

			    for (auto item : continuation_contents["contents"].array_items()) {
				    extract_item(item, *this);
			    }
			    if (continuation_contents.has_key("continuations")) {
				    for (auto continuation : continuation_contents["continuations"].array_items()) {
					    if (continuation.has_key("nextContinuationData")) {
						    suggestions_continue_token =
						        continuation["nextContinuationData"]["continuation"].string_value();
					    }
				    }
			    }
		    } else {
			    // MWEB format
			    for (auto i : yt_result["onResponseReceivedEndpoints"].array_items()) {
				    for (auto j : i["appendContinuationItemsAction"]["continuationItems"].array_items()) {
					    extract_item(j, *this);
				    }
			    }
		    }
	    },
	    [&](const std::string &error) { debug_error((this->error = "[v-sug+] " + error)); });
}

YouTubeVideoDetail::Comment extract_comment_from_comment_renderer(RJson comment_renderer, int thumbnail_height) {
	YouTubeVideoDetail::Comment cur_comment;
	// get the icon of the author with minimum size
	cur_comment.id = comment_renderer["commentId"].string_value();
	cur_comment.content = get_text_from_object(comment_renderer["contentText"]);
	cur_comment.reply_num =
	    comment_renderer["replyCount"].int_value(); // RJson.int_value() defaults to zero, so... it works
	cur_comment.author.id = comment_renderer["authorEndpoint"]["browseEndpoint"]["browseId"].string_value();
	// !!! cur_comment.author.url = "https://m.youtube.com" +
	// comment_renderer["authorEndpoint"]["browseEndpoint"]["canonicalBaseUrl"].string_value();
	cur_comment.author.name = get_text_from_object(comment_renderer["authorText"]);
	cur_comment.publish_date = get_text_from_object(comment_renderer["publishedTimeText"]);
	cur_comment.upvotes_str = get_text_from_object(comment_renderer["voteCount"]);
	cur_comment.author.icon_url =
	    get_thumbnail_url_exact(comment_renderer["authorThumbnail"]["thumbnails"], thumbnail_height);
	return cur_comment;
}
void YouTubeVideoDetail::load_more_comments() {
	if (comment_continue_type == -1) {
		error = "No more comments available";
		return;
	}

	auto parse_comment_thread_renderer = [&](RJson comment_thread_renderer) {
		auto cur_comment = extract_comment_from_comment_renderer(
		    comment_thread_renderer["commentThreadRenderer"]["comment"]["commentRenderer"], 48);
		// get the icon of the author with minimum size
		for (auto i : comment_thread_renderer["commentThreadRenderer"]["replies"]["commentRepliesRenderer"]["contents"]
		                  .array_items()) {
			if (i.has_key("continuationItemRenderer")) {
				cur_comment.replies_continue_token =
				    i["continuationItemRenderer"]["button"]["buttonRenderer"]["command"]["continuationCommand"]["token"]
				        .string_value();
			}
		}
		return cur_comment;
	};

	if (comment_continue_type == 0) {
		access_and_parse_json(
		    [&]() {
			    return http_get("https://m.youtube.com/watch_comment?action_get_comments=1&pbj=1&ctoken=" +
			                        comment_continue_token,
			                    {{"X-YouTube-Client-Version", "2.20210714.00.00"}, {"X-YouTube-Client-Name", "2"}});
		    },
		    [&](Document &, RJson yt_result) {
			    comment_continue_type = -1;
			    comment_continue_token = "";
			    for (auto i : yt_result.array_items()) {
				    for (auto comment :
				         i["response"]["continuationContents"]["commentSectionContinuation"]["items"].array_items()) {
					    if (comment.has_key("commentThreadRenderer")) {
						    comments.push_back(parse_comment_thread_renderer(comment));
					    }
				    }
				    for (auto j : i["response"]["continuationContents"]["commentSectionContinuation"]["continuations"]
				                      .array_items()) {
					    if (j.has_key("nextContinuationData")) {
						    comment_continue_token = j["nextContinuationData"]["continuation"].string_value();
						    comment_continue_type = 0;
					    }
				    }
			    }
		    },
		    [&](const std::string &error) { debug_error((this->error = "[v-com+0] " + error)); });
	} else {
		std::string post_content =
		    R"({"context": {"client": {"hl": "%0", "gl": "%1", "clientName": "MWEB", "clientVersion": "2.20241202.07.00", "utcOffsetMinutes": 0}, "request": {}, "user": {}}, "continuation": ")" +
		    comment_continue_token + "\"}";
		str_replace_all(post_content, "%0", language_code);
		str_replace_all(post_content, "%1", country_code);

		access_and_parse_json([&]() { return http_post_json(get_innertube_api_url("next"), post_content); },
		                      [&](Document &, RJson yt_result) {
			                      comment_continue_type = -1;
			                      comment_continue_token = "";
			                      for (auto i : yt_result["onResponseReceivedEndpoints"].array_items()) {
				                      RJson continuation_items =
				                          i.has_key("reloadContinuationItemsCommand")
				                              ? i["reloadContinuationItemsCommand"]["continuationItems"]
				                              : i["appendContinuationItemsAction"]["continuationItems"];

				                      for (auto comment : continuation_items.array_items()) {
					                      if (comment.has_key("commentThreadRenderer")) {
						                      comments.push_back(parse_comment_thread_renderer(comment));
					                      }
					                      if (comment.has_key("continuationItemRenderer")) {
						                      comment_continue_token =
						                          comment["continuationItemRenderer"]["continuationEndpoint"]
						                                 ["continuationCommand"]["token"]
						                                     .string_value();
						                      comment_continue_type = 1;
					                      }
				                      }
			                      }
		                      },
		                      [&](const std::string &error) { debug_error((this->error = "[v-com+1] " + error)); });
	}
}

void YouTubeVideoDetail::Comment::load_more_replies() {
	if (!this->has_more_replies()) {
		debug_caution("load_more_replies on a comment that has no replies to load");
		return;
	}

	std::string post_content =
	    R"({"context": {"client": {"hl": "%0", "gl": "%1", "clientName": "MWEB", "clientVersion": "2.20241202.07.00", "utcOffsetMinutes": 0}, "request": {}, "user": {}}, "continuation": ")" +
	    replies_continue_token + "\"}";
	str_replace_all(post_content, "%0", language_code);
	str_replace_all(post_content, "%1", country_code);

	access_and_parse_json(
	    [&]() { return http_post_json(get_innertube_api_url("next"), post_content); },
	    [&](Document &, RJson yt_result) {
		    replies_continue_token = "";
		    for (auto i : yt_result["onResponseReceivedEndpoints"].array_items()) {
			    for (auto item : i["appendContinuationItemsAction"]["continuationItems"].array_items()) {
				    if (item.has_key("commentRenderer")) {
					    replies.push_back(extract_comment_from_comment_renderer(item["commentRenderer"], 32));
				    }
				    if (item.has_key("continuationItemRenderer")) {
					    replies_continue_token = item["continuationItemRenderer"]["button"]["buttonRenderer"]["command"]
					                                 ["continuationCommand"]["token"]
					                                     .string_value();
				    }
			    }
		    }
	    },
	    [&](const std::string &error) { debug_error((this->error = "[v-rep+] " + error)); });
}

// The other clients are asked for their caption list, one per call. false if there is none left.
static bool load_caption_tracks_from_next_client(YouTubeVideoDetail &detail) {
	static const int clients[] = {2, 0, CAPTION_ONLY_CLIENT}; // visionOS, iOS Producer, mobile website
	while (detail.caption_clients_tried < (int)(sizeof(clients) / sizeof(clients[0]))) {
		int client = clients[detail.caption_clients_tried++];
		if (client == detail.player_client) {
			continue;
		}
		if (detail.visitor_data == "") {
			detail.visitor_data = extractVisitorData();
		}
		bool found = false;
		access_and_parse_json(
		    [&]() {
			    return http_post_json(get_innertube_api_url("player"),
			                          get_player_request(client, detail.id, "", detail.visitor_data),
			                          get_player_headers(client, detail.visitor_data));
		    },
		    [&](Document &, RJson data) {
			    YouTubeVideoDetail attempt = YouTubeVideoDetail();
			    extract_caption_tracks(data, attempt);
			    found = attempt.caption_base_languages.size();
			    if (found) {
				    detail.caption_base_languages = attempt.caption_base_languages;
				    detail.caption_translation_languages = attempt.caption_translation_languages;
			    }
		    },
		    [&](const std::string &error) { debug_error("[v-cap] " + error); });
		old3ds_diag_write("captions " + detail.id + " list via " + player_clients[client].name + " : " +
		                  std::to_string(found ? detail.caption_base_languages.size() : 0));
		if (found) {
			return true;
		}
	}
	return false;
}

bool YouTubeVideoDetail::load_caption_tracks() {
	return caption_base_languages.size() || load_caption_tracks_from_next_client(*this);
}

static const YouTubeVideoDetail::CaptionBaseLanguage *find_caption_track(const YouTubeVideoDetail &detail,
                                                                         const std::string &id) {
	for (auto &track : detail.caption_base_languages) {
		if (track.id == id) {
			return &track;
		}
	}
	return NULL;
}

void YouTubeVideoDetail::choose_caption(const std::string &lang, bool translate, std::string &base_lang_id,
                                        std::string &translation_lang_id) const {
	base_lang_id = translation_lang_id = "";
	// 1. the wanted language, preferably written by a person
	for (bool is_auto : {false, true}) {
		for (auto &track : caption_base_languages) {
			if (track.is_auto == is_auto && same_language(track.lang, lang)) {
				base_lang_id = track.id;
				return;
			}
		}
	}
	// 2. the language that is spoken : the automatic captions tell which one it is
	const CaptionBaseLanguage *chosen = NULL;
	for (auto &track : caption_base_languages) {
		if (track.is_auto) {
			chosen = &track;
			break;
		}
	}
	for (auto &track : caption_base_languages) {
		if (!track.is_auto && (!chosen || same_language(track.lang, chosen->lang))) {
			chosen = &track;
			break;
		}
	}
	if (chosen) {
		base_lang_id = chosen->id;
		if (translate && chosen->is_translatable) {
			translation_lang_id = lang;
		}
	}
}

void YouTubeVideoDetail::load_caption(const std::string &base_lang_id, const std::string &translation_lang_id) {
	caption_error = "";
	auto &result = caption_data[{base_lang_id, translation_lang_id}];
	result.clear();

	while (true) {
		const CaptionBaseLanguage *track = find_caption_track(*this, base_lang_id);
		if (track) {
			// translating a language to itself returns damaged captions
			std::string tlang = same_language(track->lang, translation_lang_id) ? "" : translation_lang_id;
			std::map<std::string, std::string> headers = {{"User-Agent", player_clients[2].user_agent}};
			if (metadata_from_android_vr && OAuth::is_authenticated()) {
				headers["Authorization"] = "Bearer " + OAuth::get_access_token();
			}
			auto response =
			    thread_network_session_list.perform(http_get_request(make_timed_text_url(track->base_url, tlang), headers));
			if (!response.fail && response.status_code_is_success()) {
				for (auto &piece : parse_timed_text(std::string(response.data.begin(), response.data.end()))) {
					result.push_back({piece.start_time, piece.end_time, piece.content});
				}
			}
			old3ds_diag_write("captions " + id + " " + base_lang_id + (tlang != "" ? "->" + tlang : "") + " : " +
			                  (response.fail ? response.error : "http " + std::to_string(response.status_code)) + " " +
			                  std::to_string(response.data.size()) + " bytes, " + std::to_string(result.size()) +
			                  " lines");
			if (result.size()) {
				caption_error = "";
				return;
			}
			caption_error = response.fail ? response.error : "HTTP " + std::to_string(response.status_code);
			if (response.fail || response.status_code == 429) {
				return; // another address would not help
			}
		}
		if (!load_caption_tracks_from_next_client(*this)) {
			return;
		}
	}
}
