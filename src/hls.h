#pragma once
#include <string>
#include <vector>

// The two kinds of HLS playlist, as text in and plain data out (no network here: tests/ runs these on saved text).
namespace app
{
	struct Variant
	{
		std::string name, url;	// "720p60", "480p", "audio_only"
		int width = 0, height = 0, bandwidth = 0;
		double fps = 0;
		bool audioOnly() const { return height == 0; }
	};
	// the qualities a channel has, best first, sound only last
	std::vector<Variant> parseMaster(const std::string& text);

	struct Segment
	{
		std::string url, map;	// map: the fMP4 header (EXT-X-MAP), empty for MPEG-TS
		double duration = 0;
		long long seq = 0;
		bool discontinuity = false;	// timestamps or format start again here
		bool ad = false;	// an advert Twitch put in the stream
	};
	struct Playlist
	{
		std::vector<Segment> segments;
		double target = 2;
		bool ended = false;
		bool valid = false;
	};
	Playlist parseMedia(const std::string& text);

	// want: "auto", "audio", a variant's own name or a height ("720", "480"...). capHeight: the panel's use for a picture (auto never goes
	// over it). -1 when there's nothing to choose from.
	int chooseVariant(const std::vector<Variant>& v, const std::string& want, int capHeight);
}
