#pragma once
#include "account.h"
#include "twitch.h"

namespace app
{
	// Twitch's documented API, with the user signed in: what the signed-out lists can't do
	class Helix
	{
	public:
		Helix(Http& http, Account& account) : http(http), account(account) {}
		Page<Stream> followed();	// who the user follows and is live, most watched first
		Page<Stream> streams(const std::string& language, const std::string& gameId, const std::string& after);
		Page<Category> categories(const std::string& after);	// (it doesn't say how many watch one)
		Page<Stream> search(const std::string& words);	// live or not; without viewer counts
		// "" when it's in the chat, else Twitch's code for why not (msg_duplicate...) or its own words
		std::string say(const std::string& channelId, const std::string& text);

	private:
		Http& http;
		Account& account;
	};

	Page<Stream> parseHelixStreams(const std::string& body);
	Page<Stream> parseHelixChannels(const std::string& body);
	Page<Category> parseHelixGames(const std::string& body);
	std::string parseSaid(const HttpResult& r);
	// more after what's there, without the ones that moved down a page meanwhile
	void append(std::vector<Stream>& to, const std::vector<Stream>& more);
	void append(std::vector<Category>& to, const std::vector<Category>& more);
}
