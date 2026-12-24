#include "hls.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>

namespace app
{
	namespace
	{
		std::vector<std::string> lines(const std::string& t)
		{
			std::vector<std::string> out;
			size_t i = 0;
			while (i < t.size())
			{
				size_t e = t.find('\n', i);
				if (e == std::string::npos) e = t.size();
				size_t n = e;
				while (n > i && (t[n - 1] == '\r' || t[n - 1] == ' ')) n--;
				if (n > i) out.push_back(t.substr(i, n - i));
				i = e + 1;
			}
			return out;
		}

		// KEY=value,KEY="value, with commas"
		std::map<std::string, std::string> attributes(const std::string& s, size_t i)
		{
			std::map<std::string, std::string> out;
			while (i < s.size())
			{
				size_t eq = s.find('=', i);
				if (eq == std::string::npos) break;
				std::string k = s.substr(i, eq - i), v;
				i = eq + 1;
				if (i < s.size() && s[i] == '"')
				{
					size_t q = s.find('"', i + 1);
					if (q == std::string::npos) q = s.size();
					v = s.substr(i + 1, q - i - 1);
					i = s.find(',', q);
				}
				else
				{
					size_t c = s.find(',', i);
					v = s.substr(i, c == std::string::npos ? c : c - i);
					i = c;
				}
				out[k] = v;
				if (i == std::string::npos) break;
				i++;
			}
			return out;
		}

		bool starts(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

		// 2026-12-23T09:25:09.912Z, in seconds; 0 where it isn't one
		double isoTime(const std::string& s)
		{
			tm t = {};
			double sec = 0;
			if (sscanf(s.c_str(), "%d-%d-%dT%d:%d:%lf", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &sec) != 6) return 0;
			t.tm_year -= 1900;
			t.tm_mon -= 1;
			return (double)timegm(&t) + sec;
		}
	}

	std::vector<Variant> parseMaster(const std::string& text)
	{
		std::vector<Variant> out;
		std::map<std::string, std::string> names;	// GROUP-ID -> NAME
		Variant next;
		bool have = false;
		for (auto& l : lines(text))
		{
			if (starts(l, "#EXT-X-MEDIA:"))
			{
				auto a = attributes(l, strlen("#EXT-X-MEDIA:"));
				names[a["GROUP-ID"]] = a["NAME"];
			}
			else if (starts(l, "#EXT-X-STREAM-INF:"))
			{
				auto a = attributes(l, strlen("#EXT-X-STREAM-INF:"));
				next = Variant{};
				next.bandwidth = atoi(a["BANDWIDTH"].c_str());
				next.fps = atof(a["FRAME-RATE"].c_str());
				sscanf(a["RESOLUTION"].c_str(), "%dx%d", &next.width, &next.height);
				std::string id = a.count("VIDEO") ? a["VIDEO"] : a["STABLE-VARIANT-ID"];
				next.name = names.count(id) && !names[id].empty() ? names[id] : id;
				if (next.name.empty()) next.name = next.height ? std::to_string(next.height) + "p" : "audio";
				have = true;
			}
			else if (l[0] != '#' && have)
			{
				next.url = l;
				if (starts(l, "https://")) out.push_back(next);
				have = false;
			}
		}
		std::stable_sort(out.begin(), out.end(), [](const Variant& a, const Variant& b) {
			return a.height != b.height ? a.height > b.height : a.fps > b.fps + 1;
		});
		return out;
	}

	Playlist parseMedia(const std::string& text)
	{
		Playlist p;
		p.valid = starts(text, "#EXTM3U");
		long long seq = 0;
		Segment s;
		std::string map;
		double at = 0;	// the next segment's clock time, 0 unknown
		std::vector<std::pair<double, double>> ads;
		std::vector<double> times;
		for (auto& l : lines(text))
		{
			if (starts(l, "#EXT-X-TARGETDURATION:")) p.target = std::max(1.0, atof(l.c_str() + 22));
			else if (starts(l, "#EXT-X-MEDIA-SEQUENCE:")) seq = atoll(l.c_str() + 22);
			else if (l == "#EXT-X-DISCONTINUITY") s.discontinuity = true;
			else if (l == "#EXT-X-ENDLIST") p.ended = true;
			else if (starts(l, "#EXT-X-MAP:")) map = attributes(l, 11)["URI"];
			else if (starts(l, "#EXT-X-PROGRAM-DATE-TIME:")) at = isoTime(l.substr(25));
			else if (starts(l, "#EXT-X-DATERANGE:"))
			{
				auto a = attributes(l, 17);
				if (a["CLASS"] == "twitch-stitched-ad" || starts(a["ID"], "stitched-ad-"))
				{
					double from = isoTime(a["START-DATE"]), len = atof(a["DURATION"].c_str());
					if (from > 0) ads.push_back({from, from + (len > 0 ? len : 30)});
				}
			}
			else if (starts(l, "#EXTINF:"))
			{
				s.duration = atof(l.c_str() + 8);
				size_t c = l.find(',');
				if (c != std::string::npos && l.find("Amazon", c) != std::string::npos) s.ad = true;
			}
			else if (l[0] != '#')
			{
				s.url = l;
				s.map = map;
				s.seq = seq++;
				p.segments.push_back(s);
				times.push_back(at);
				if (at > 0) at += s.duration;
				s = Segment{};
			}
		}
		// (an advert's range can be listed after its segments)
		for (size_t i = 0; i < p.segments.size(); i++)
			for (auto& a : ads)
				if (times[i] > 0 && times[i] >= a.first - 0.05 && times[i] < a.second - 0.05) p.segments[i].ad = true;
		return p;
	}

	int chooseVariant(const std::vector<Variant>& v, const std::string& want, int cap)
	{
		if (v.empty()) return -1;
		if (want == "audio")
			for (size_t i = 0; i < v.size(); i++)
				if (v[i].audioOnly()) return (int)i;
		for (size_t i = 0; i < v.size(); i++)
			if (v[i].name == want) return (int)i;
		int limit = atoi(want.c_str());
		const bool automatic = limit <= 0;
		if (automatic) limit = cap;
		int best = -1, lowest = -1;
		for (size_t i = 0; i < v.size(); i++)
		{
			if (v[i].audioOnly()) continue;
			lowest = (int)i;	// (sorted: the last one with a picture)
			// Decoding is the CPU's work: 720p at 60 pictures a second is twice 720p at 30. Auto passes it over for the
			// next one down; asked for by its height, it is what's played.
			if (v[i].height > limit || (automatic && v[i].height > 480 && v[i].fps > 31)) continue;
			if (best < 0) best = (int)i;
		}
		return best >= 0 ? best : lowest >= 0 ? lowest : 0;
	}
}
