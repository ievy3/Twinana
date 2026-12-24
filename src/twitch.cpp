#include "twitch.h"
#include "lang.h"
#include "applog.h"
#include "json.h"
#include <cstdio>
#include <ctime>

namespace app
{
	namespace
	{
		// the public id Twitch's web player sends when nobody is signed in (not a secret, not anyone's account)
		const char* const WEB_ID = "kimne78kx3ncx6brgo4mv6wki5h1ko";
		const char* const GQL = "https://gql.twitch.tv/gql";
		const char* const STREAM_FIELDS = "title viewersCount createdAt previewImageURL game { displayName } broadcaster { id login displayName profileImageURL(width: 70) }";

		// a language code goes into the query's text (an enum can't be a string variable): letters only
		std::string languageOption(const std::string& l)
		{
			if (l.size() != 2) return "";
			for (char c : l)
				if (c < 'A' || c > 'Z') return "";
			return ", options: {broadcasterLanguages: [" + l + "]}";
		}

		Stream streamFrom(const Json& n, const Json& who)
		{
			Stream s;
			s.id = who["id"].str();
			s.login = who["login"].str();
			s.name = who["displayName"].str().empty() ? s.login : who["displayName"].str();
			s.avatar = who["profileImageURL"].str();
			s.title = n["title"].str();
			s.game = n["game"]["displayName"].str();
			s.viewers = n["viewersCount"].integer();
			s.started = parseTime(n["createdAt"].str());
			s.preview = n["previewImageURL"].str();
			s.live = (bool)n;
			return s;
		}
		std::string firstError(const Json& j)
		{
			auto& e = j["errors"].items;
			return e.empty() ? "" : e[0]["message"].str();
		}
	}

	bool validLogin(const std::string& s)
	{
		if (s.empty() || s.size() > 25) return false;
		for (char c : s)
			if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
		return true;
	}

	long long parseTime(const std::string& s)
	{
		tm t = {};
		char z = 0;
		if (sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d%c", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec, &z) != 7 || z != 'Z') return 0;
		t.tm_year -= 1900;
		t.tm_mon--;
		return timegm(&t);
	}

	std::string upFor(long long started, long long now)
	{
		// (a handheld's clock can be wrong till it has been on the net)
		const long long m = (now - started) / 60;
		if (!started || now < started || m > 60 * 24 * 30) return "";
		if (m < 60) return tr("{1}m", std::to_string(m));
		return tr("{1}h {2}m", std::to_string(m / 60), (m % 60 < 10 ? "0" : "") + std::to_string(m % 60));
	}

	std::vector<Stream> LiveWatch::look(const std::vector<Stream>& all)
	{
		std::vector<Stream> fresh;
		for (auto& s : all)
			if (s.live && known.insert(s.login + " " + std::to_string(s.started)).second && looked && !quiet.count(s.login)) fresh.push_back(s);
		for (auto& s : all) quiet.erase(s.login);
		looked = true;
		return fresh;
	}

	std::string previewUrl(const Stream& s, int w, int h)
	{
		std::string u = s.preview;
		auto put = [&](const char* k, int v) {
			size_t at = u.find(k);
			if (at != std::string::npos) u.replace(at, std::string(k).size(), std::to_string(v));
		};
		put("{width}", w);
		put("{height}", h);
		// Twitch redraws it every few minutes under the same address
		return u.empty() ? u : u + "?t=" + std::to_string(time(nullptr) / 300);
	}

	Page<Stream> parseStreams(const std::string& body, const char* parent)
	{
		Page<Stream> p;
		bool ok = false;
		Json j = Json::parse(body, &ok);
		const Json& data = j["data"];
		const Json& list = parent ? data[parent]["streams"] : data["streams"];
		if (!ok || list.type != Json::Object)
		{
			p.error = ok ? firstError(j) : "bad answer";
			if (p.error.empty()) p.error = "empty answer";
			return p;
		}
		for (auto& e : list["edges"].items)
		{
			Stream s = streamFrom(e["node"], e["node"]["broadcaster"]);
			if (!validLogin(s.login)) continue;
			p.items.push_back(s);
		}
		return p;
	}

	Page<Category> parseCategories(const std::string& body)
	{
		Page<Category> p;
		bool ok = false;
		Json j = Json::parse(body, &ok);
		const Json& list = j["data"]["games"];
		if (!ok || list.type != Json::Object)
		{
			p.error = ok ? firstError(j) : "bad answer";
			if (p.error.empty()) p.error = "empty answer";
			return p;
		}
		for (auto& e : list["edges"].items)
		{
			auto& n = e["node"];
			Category c;
			c.id = n["id"].str();
			c.name = n["name"].str();
			c.title = n["displayName"].str().empty() ? c.name : n["displayName"].str();
			c.art = n["boxArtURL"].str();
			c.viewers = n["viewersCount"].integer();
			if (!c.name.empty()) p.items.push_back(c);
		}
		return p;
	}

	Page<Stream> parseChannels(const std::string& body)
	{
		Page<Stream> p;
		bool ok = false;
		Json j = Json::parse(body, &ok);
		const Json& list = j["data"]["users"];
		if (!ok || list.type != Json::Array)
		{
			p.error = ok ? firstError(j) : "bad answer";
			if (p.error.empty()) p.error = "empty answer";
			return p;
		}
		for (auto& u : list.items)
			if (u && validLogin(u["login"].str())) p.items.push_back(streamFrom(u["stream"], u));
		return p;
	}

	HttpResult Twitch::query(const std::string& q, const std::string& variables)
	{
		HttpResult r = http.post(GQL, "{\"query\":" + Json::quote(q) + ",\"variables\":" + variables + "}",
			{std::string("Client-Id: ") + WEB_ID, "Content-Type: application/json"});
		if (!r.ok()) logf("twitch: query failed: %ld %s", r.status, r.error.c_str());
		return r;
	}

	template <class T> static Page<T> failed(const HttpResult& r)
	{
		Page<T> p;
		p.error = r.status ? "HTTP " + std::to_string(r.status) : r.error;
		return p;
	}

	Page<Stream> Twitch::top(const std::string& language)
	{
		auto r = query("{ streams(first: 30" + languageOption(language) + ") { edges { node { " +
			STREAM_FIELDS + " } } } }", "{}");
		return r.ok() ? parseStreams(r.body, nullptr) : failed<Stream>(r);
	}

	Page<Stream> Twitch::inCategory(const std::string& name, const std::string& language)
	{
		auto r = query("query($n: String!) { game(name: $n) { streams(first: 30" + languageOption(language) +
			") { edges { node { " + STREAM_FIELDS + " } } } } }", "{\"n\":" + Json::quote(name) + "}");
		return r.ok() ? parseStreams(r.body, "game") : failed<Stream>(r);
	}

	Page<Category> Twitch::categories()
	{
		auto r = query("{ games(first: 30) { edges { node { id name displayName viewersCount "
			"boxArtURL(width: 144, height: 192) } } } }", "{}");
		return r.ok() ? parseCategories(r.body) : failed<Category>(r);
	}

	Page<Stream> Twitch::channels(const std::vector<std::string>& logins)
	{
		Page<Stream> all;
		// (asked for a hundred at a time)
		for (size_t i = 0; i < logins.size(); i += 100)
		{
			std::string list;
			for (size_t k = i; k < logins.size() && k < i + 100; k++)
				if (validLogin(logins[k])) list += (list.empty() ? "" : ",") + Json::quote(logins[k]);
			auto r = query("query($l: [String!]!) { users(logins: $l) { id login displayName profileImageURL(width: 70) stream { title viewersCount createdAt "
				"previewImageURL game { displayName } } } }", "{\"l\":[" + list + "]}");
			Page<Stream> p = r.ok() ? parseChannels(r.body) : failed<Stream>(r);
			if (!p.error.empty()) return p;
			all.items.insert(all.items.end(), p.items.begin(), p.items.end());
		}
		return all;
	}

	std::vector<Variant> Twitch::variants(const std::string& login, std::string& error)
	{
		auto r = query("query($l: String!) { streamPlaybackAccessToken(channelName: $l, params: {platform: \"web\", playerBackend: "
			"\"mediaplayer\", playerType: \"site\"}) { value signature } }", "{\"l\":" + Json::quote(login) + "}");
		if (!r.ok()) { error = r.status ? "HTTP " + std::to_string(r.status) : r.error; return {}; }
		Json j = Json::parse(r.body);
		const Json& t = j["data"]["streamPlaybackAccessToken"];
		if (t["value"].str().empty()) { error = firstError(j).empty() ? "offline" : firstError(j); return {}; }
		HttpResult m = http.get("https://usher.ttvnw.net/api/channel/hls/" + login + ".m3u8?allow_source=true&allow_audio_only=true"
			"&supported_codecs=avc1&p=" + std::to_string(time(nullptr) % 999983) + "&sig=" + urlEncode(t["signature"].str()) +
			"&token=" + urlEncode(t["value"].str()));
		if (m.status == 404) { error = "offline"; return {}; }
		if (m.status == 403) { error = "forbidden"; return {}; }
		if (!m.ok()) { error = m.status ? "HTTP " + std::to_string(m.status) : m.error; return {}; }
		auto v = parseMaster(m.body);
		if (v.empty()) error = "no qualities";
		return v;
	}
}
