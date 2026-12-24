#include "helix.h"
#include "applog.h"
#include "json.h"
#include <algorithm>
#include <unordered_set>

namespace app
{
	namespace
	{
		template <class T> bool open(const std::string& body, Json& j, Page<T>& p)
		{
			bool ok = false;
			j = Json::parse(body, &ok);
			if (!ok || j["data"].type != Json::Array) { p.error = "bad answer"; return false; }
			p.next = j["pagination"]["cursor"].str();
			return true;
		}
		template <class T> Page<T> failed(const HttpResult& r)
		{
			Page<T> p;
			p.error = r.status ? "HTTP " + std::to_string(r.status) : r.error;
			logf("helix: %s", p.error.c_str());
			return p;
		}
		std::string preview(const std::string& login) { return "https://static-cdn.jtvnw.net/previews-ttv/live_user_" + login + "-{width}x{height}.jpg"; }
	}

	Page<Stream> parseHelixStreams(const std::string& body)
	{
		Page<Stream> p;
		Json j;
		if (!open(body, j, p)) return p;
		for (auto& n : j["data"].items)
		{
			Stream s;
			s.id = n["user_id"].str();
			s.login = n["user_login"].str();
			s.name = n["user_name"].str().empty() ? s.login : n["user_name"].str();
			s.title = n["title"].str();
			s.game = n["game_name"].str();
			s.preview = n["thumbnail_url"].str().empty() ? preview(s.login) : n["thumbnail_url"].str();
			s.viewers = n["viewer_count"].integer();
			s.started = parseTime(n["started_at"].str());
			s.live = true;
			if (validLogin(s.login)) p.items.push_back(s);
		}
		return p;
	}

	Page<Stream> parseHelixChannels(const std::string& body)
	{
		Page<Stream> p;
		Json j;
		if (!open(body, j, p)) return p;
		for (auto& n : j["data"].items)
		{
			Stream s;
			s.id = n["id"].str();
			s.login = n["broadcaster_login"].str();
			s.name = n["display_name"].str().empty() ? s.login : n["display_name"].str();
			s.live = n["is_live"].boolean;
			if (s.live) { s.title = n["title"].str(); s.game = n["game_name"].str(); s.preview = preview(s.login); }
			s.avatar = n["thumbnail_url"].str();
			if (validLogin(s.login)) p.items.push_back(s);
		}
		return p;
	}

	Page<Category> parseHelixGames(const std::string& body)
	{
		Page<Category> p;
		Json j;
		if (!open(body, j, p)) return p;
		for (auto& n : j["data"].items)
		{
			Category c;
			c.id = n["id"].str();
			c.name = c.title = n["name"].str();
			c.art = n["box_art_url"].str();
			size_t at = c.art.find("{width}x{height}");
			if (at != std::string::npos) c.art.replace(at, 16, "144x192");
			if (!c.id.empty() && !c.name.empty()) p.items.push_back(c);
		}
		return p;
	}

	std::string parseSaid(const HttpResult& r)
	{
		Json j = Json::parse(r.body);
		if (!r.ok())
		{
			if (!r.status) return r.error.empty() ? "no answer" : r.error;
			if (r.status == 401) return "signed_out";
			if (r.status == 429) return "too_fast";
			return j["message"].str().empty() ? "HTTP " + std::to_string(r.status) : j["message"].str();
		}
		auto& d = j["data"].items;
		if (d.empty()) return "bad answer";
		if (d[0]["is_sent"].boolean) return "";
		const std::string& code = d[0]["drop_reason"]["code"].str();
		return !code.empty() ? code : d[0]["drop_reason"]["message"].str().empty() ? "dropped" : d[0]["drop_reason"]["message"].str();
	}

	template <class T, class K> static void appendNew(std::vector<T>& to, const std::vector<T>& more, K key)
	{
		std::unordered_set<std::string> have;
		for (auto& t : to) have.insert(key(t));
		for (auto& t : more)
			if (have.insert(key(t)).second) to.push_back(t);
	}
	void append(std::vector<Stream>& to, const std::vector<Stream>& more) { appendNew(to, more, [](const Stream& s) { return s.login; }); }
	void append(std::vector<Category>& to, const std::vector<Category>& more) { appendNew(to, more, [](const Category& c) { return c.id.empty() ? c.name : c.id; }); }

	Page<Stream> Helix::followed()
	{
		Page<Stream> all;
		// (a hundred a page; three pages of people live at once are plenty)
		for (int i = 0; i < 3; i++)
		{
			auto r = account.get(http, "/helix/streams/followed?first=100&user_id=" + urlEncode(account.userId()) + (all.next.empty() ? "" : "&after=" + urlEncode(all.next)));
			auto p = r.ok() ? parseHelixStreams(r.body) : failed<Stream>(r);
			if (!p.error.empty()) { if (all.items.empty()) all.error = p.error; break; }
			append(all.items, p.items);
			all.next = p.next;
			if (all.next.empty()) break;
		}
		all.next.clear();
		return all;
	}

	Page<Stream> Helix::streams(const std::string& language, const std::string& gameId, const std::string& after)
	{
		std::string q = "/helix/streams?first=50";
		if (!language.empty())
		{
			q += "&language=";
			for (char c : language) q += c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
		}
		if (!gameId.empty()) q += "&game_id=" + urlEncode(gameId);
		if (!after.empty()) q += "&after=" + urlEncode(after);
		auto r = account.get(http, q);
		return r.ok() ? parseHelixStreams(r.body) : failed<Stream>(r);
	}

	Page<Category> Helix::categories(const std::string& after)
	{
		auto r = account.get(http, "/helix/games/top?first=100" + (after.empty() ? "" : "&after=" + urlEncode(after)));
		return r.ok() ? parseHelixGames(r.body) : failed<Category>(r);
	}

	Page<Stream> Helix::search(const std::string& words)
	{
		// live ones match on any word of a name and on the category too; then everyone whose name begins so
		Page<Stream> all;
		for (const char* live : {"true", "false"})
		{
			auto r = account.get(http, std::string("/helix/search/channels?first=30&live_only=") + live + "&query=" + urlEncode(words));
			auto p = r.ok() ? parseHelixChannels(r.body) : failed<Stream>(r);
			if (p.error.empty()) append(all.items, p.items);
			else all.error = p.error;
		}
		if (!all.items.empty()) all.error.clear();
		return all;
	}

	std::string Helix::say(const std::string& channelId, const std::string& text)
	{
		if (channelId.empty()) return "no channel";
		auto r = account.post(http, "/helix/chat/messages", "{\"broadcaster_id\":" + Json::quote(channelId) + ",\"sender_id\":" + Json::quote(account.userId()) +
			",\"message\":" + Json::quote(text) + "}");
		std::string why = parseSaid(r);
		if (!why.empty()) logf("helix: message not sent: %ld %s", r.status, why.c_str());
		return why;
	}
}
