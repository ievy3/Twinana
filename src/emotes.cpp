#include "emotes.h"
#include "applog.h"
#include "http.h"
#include "json.h"
#include <algorithm>

namespace app
{
	namespace
	{
		// (a name's id becomes part of an address)
		bool plain(const std::string& id)
		{
			return !id.empty() && id.size() < 40 && std::all_of(id.begin(), id.end(), [](unsigned char c) { return isalnum(c); });
		}
		void add(EmoteSet& out, const std::string& name, Emote e, double w, double h)
		{
			if (name.empty() || name.find(' ') != std::string::npos) return;
			if (w > 0 && h > 0) e.wide = (float)std::clamp(w / h, .3, 5.);
			out.emplace(name, std::make_shared<const Emote>(std::move(e)));
		}
	}

	// {"emotes": [...]}, or a channel's {"emote_set": {"emotes": [...]}}
	void parse7tv(const std::string& body, EmoteSet& out)
	{
		const Json j = Json::parse(body);
		for (auto& e : (j["emote_set"] ? j["emote_set"] : j)["emotes"].items)
		{
			const Json& d = e["data"];
			const std::string& id = e["id"].str();
			if (!plain(id)) continue;
			const std::string at = "https://cdn.7tv.app/emote/" + id + "/", end = d["animated"].boolean ? "x_static.png" : "x.png";
			Emote o = {at + "1" + end, at + "2" + end};
			o.over = e["flags"].integer() & 1;
			const auto& files = d["host"]["files"].items;
			add(out, e["name"].str(), o, files.empty() ? 0 : files[0]["width"].number, files.empty() ? 0 : files[0]["height"].number);
		}
	}

	// [...], or a channel's {"channelEmotes": [...], "sharedEmotes": [...]}
	void parseBttv(const std::string& body, EmoteSet& out)
	{
		const Json j = Json::parse(body);
		for (auto* list : {&j, &j["channelEmotes"], &j["sharedEmotes"]})
			for (auto& e : list->items)
			{
				const std::string& id = e["id"].str();
				if (!plain(id) || e["modifier"].boolean) continue;	// (those change the emote after them)
				const std::string at = "https://cdn.betterttv.net/emote/" + id + "/";
				add(out, e["code"].str(), {at + "1x.png", at + "2x.png"}, e["width"].number, e["height"].number);
			}
	}

	// {"sets": {"<number>": {"emoticons": [...]}}}, with "default_sets" where some of the sets aren't for everyone
	void parseFfz(const std::string& body, EmoteSet& out)
	{
		const Json j = Json::parse(body);
		for (auto& s : j["sets"].fields)
		{
			const auto& everyone = j["default_sets"].items;
			if (j["default_sets"] && std::none_of(everyone.begin(), everyone.end(), [&](const Json& n) { return std::to_string(n.integer()) == s.first; })) continue;
			for (auto& e : s.second["emoticons"].items)
			{
				if (e["modifier"].boolean || e["id"].integer() <= 0) continue;
				const std::string at = "https://cdn.frankerfacez.com/emote/" + std::to_string(e["id"].integer()) + "/";
				add(out, e["name"].str(), {at + "1", at + (e["urls"]["2"] ? "2" : "1")}, e["width"].number, e["height"].number);
			}
		}
	}

	struct Service { std::string url; void (*parse)(const std::string&, EmoteSet&); };

	// one that doesn't know the channel has answered too
	static bool ask(Http& http, const std::vector<Service>& services, Gathered& out, const std::function<bool()>& late)
	{
		bool all = true;
		for (size_t i = 0; i < services.size(); i++)
		{
			if (out.from >> i & 1) continue;
			if (late()) return false;
			auto& s = services[i];
			HttpResult r = http.get(s.url, 12u << 20);	// (a large channel's from 7TV takes 2.5 MB)
			if (r.ok()) s.parse(r.body, out.set);
			if (r.ok() || r.status == 404) { out.from |= 1u << i; continue; }
			logf("emotes: %s: %s", s.url.c_str(), r.status ? std::to_string(r.status).c_str() : r.error.c_str());
			all = false;
		}
		return all;
	}

	bool channelEmotes(Http& http, const std::string& id, Gathered& out, const std::function<bool()>& late)
	{
		return plain(id) && ask(http, {{server("https://7tv.io") + "/v3/users/twitch/" + id, parse7tv},
			{server("https://api.betterttv.net") + "/3/cached/users/twitch/" + id, parseBttv},
			{server("https://api.frankerfacez.com") + "/v1/room/id/" + id, parseFfz}}, out, late);
	}

	bool sharedEmotes(Http& http, Gathered& out, const std::function<bool()>& late)
	{
		return ask(http, {{server("https://7tv.io") + "/v3/emote-sets/global", parse7tv},
			{server("https://api.betterttv.net") + "/3/cached/emotes/global", parseBttv},
			{server("https://api.frankerfacez.com") + "/v1/set/global", parseFfz}}, out, late);
	}

	void findEmotes(std::vector<ChatPart>& parts, const EmoteSet& set)
	{
		if (set.empty()) return;
		std::vector<ChatPart> out;
		for (auto& p : parts)
		{
			if (!p.emote.empty() || p.more) { out.push_back(std::move(p)); continue; }
			size_t done = 0;	// what's before it is in out
			for (size_t i = 0; i < p.text.size();)
			{
				const size_t end = std::min(p.text.find(' ', i), p.text.size());
				auto it = end > i ? set.find(p.text.substr(i, end - i)) : set.end();
				if (it != set.end())
				{
					if (i > done) out.push_back({p.text.substr(done, i - done), ""});
					out.push_back({it->first, "", it->second});
					done = end;
				}
				i = end + 1;
			}
			if (done < p.text.size()) out.push_back({p.text.substr(done), ""});
		}
		parts.swap(out);
	}
}
