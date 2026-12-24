#pragma once
#include "hls.h"
#include "http.h"
#include <set>
#include <string>
#include <vector>

namespace app
{
	struct Stream
	{
		std::string id, login, name, title, game, preview, avatar;	// preview: a template with {width}x{height}
		long long viewers = 0;
		long long started = 0;	// seconds since 1970; 0: not known
		bool live = false;
	};
	struct Category
	{
		std::string id, name, title, art;	// name: what to ask with; title: what to show
		long long viewers = 0;	// 0: not known
	};
	// One answer: signed out at most 30, the first page (further ones are behind Twitch's integrity check too).
	template <class T> struct Page
	{
		std::vector<T> items;
		std::string error;	// not empty: nothing came
		std::string next;	// where the next page starts; empty: this was the last one, or there's no asking for more
	};

	// Twitch as its own web page reads it, signed out: no account, no key of the user's. Nothing here is a documented
	// API, so any of it can change; every failure ends in an error to show, never in an endless wait.
	// (Twitch's full text search answers only to a browser that passed its integrity check. This app doesn't try to get
	// round that: it looks channels up by their exact name instead, or searches with the user's sign-in, helix.h.)
	class Twitch
	{
	public:
		explicit Twitch(Http& http) : http(http) {}
		Page<Stream> top(const std::string& language);	// language: "" all, "KO", "JA"...
		Page<Stream> inCategory(const std::string& name, const std::string& language);
		Page<Category> categories();
		Page<Stream> channels(const std::vector<std::string>& logins);	// live or not; unknown names are left out
		// the qualities of a live channel; empty, with why in error, when it can't be watched
		std::vector<Variant> variants(const std::string& login, std::string& error);

	private:
		HttpResult query(const std::string& q, const std::string& variables);
		Http& http;
	};

	bool validLogin(const std::string& s);
	long long parseTime(const std::string& s);	// "2026-12-23T06:02:50Z"; 0 for anything else
	std::string upFor(long long started, long long now);	// "2h 05m", "12m"; empty when it isn't known

	// Who went live since the last look. The first look only learns who's on already; a stream counts once, however often
	// its connection drops.
	class LiveWatch
	{
	public:
		std::vector<Stream> look(const std::vector<Stream>& all);
		void reset() { looked = false; quiet.clear(); }	// (another account)
		void added(const std::string& login) { quiet.insert(login); }	// a new favourite: being on already isn't news
		void removed(const std::string& login) { quiet.erase(login); }
	private:
		std::set<std::string> known, quiet;
		bool looked = false;
	};
	std::string previewUrl(const Stream& s, int w, int h);

	// the answers' parsing, apart from the network for the tests
	Page<Stream> parseStreams(const std::string& body, const char* parent);
	Page<Category> parseCategories(const std::string& body);
	Page<Stream> parseChannels(const std::string& body);
}
