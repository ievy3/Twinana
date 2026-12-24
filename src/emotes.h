#pragma once
#include "chat.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace app
{
	// Emotes that aren't Twitch's own: many channels' chats write in those of 7TV, BetterTTV and FrankerFaceZ, which
	// arrive as plain words. Each service says by name which it has for everyone, and which for a channel; a word that
	// is one of them exactly is drawn as its picture (the still one: nothing moves in this chat).
	typedef std::unordered_map<std::string, std::shared_ptr<const Emote>> EmoteSet;

	// one answer of each, a channel's or the one for everyone; what's there already under a name stays
	void parse7tv(const std::string& body, EmoteSet& out);
	void parseBttv(const std::string& body, EmoteSet& out);
	void parseFfz(const std::string& body, EmoteSet& out);

	class Http;
	struct Gathered { EmoteSet set; unsigned from = 0; };	// what has come so far, and (a bit each) which of the three have answered
	// (both block.) They ask those that haven't answered. False: one still hasn't, or late() said before one that nobody
	// waits for it any more
	bool channelEmotes(Http& http, const std::string& channelId, Gathered& out, const std::function<bool()>& late);
	bool sharedEmotes(Http& http, Gathered& out, const std::function<bool()>& late);

	void findEmotes(std::vector<ChatPart>& parts, const EmoteSet& set);	// words that are emotes become parts of their own
}
