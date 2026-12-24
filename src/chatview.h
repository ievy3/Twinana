#pragma once
#include "chat.h"
#include "emotes.h"
#include "gfx.h"
#include <deque>

namespace app
{
	// The chat as lines on the bottom panel: each message is broken into lines once, as it comes (or as the size changes).
	class ChatView
	{
	public:
		void add(Panel& p, std::vector<ChatMessage> news, int width, int size, bool emotes);
		void layoutAll(Panel& p, int width, int size, bool emotes);
		void know(Panel& p, std::shared_ptr<const EmoteSet> set);	// the channel's other emotes, in the messages here already too
		// an emote is its picture; where that can't be had, or doesn't come soon, its name until it does:
		void pictured(Panel& p, const std::string& url);	// this picture has come, or it couldn't be had
		bool overdue(Panel& p);	// now and then: names for the pictures that take too long. True: something changed
		void draw(Panel& p, int x, int y, int w, int h);
		void scroll(int by, int viewHeight);	// up (older) is positive
		void toEnd() { offset = 0; }
		bool atEnd() const { return offset == 0; }
		void clear() { rows.clear(); asked.clear(); offset = 0; total = 0; }
		void forget() { clear(); more = nullptr; }	// (another channel)
		bool empty() const { return rows.empty(); }
		std::string me, shown;	// the user's login, and the name shown for it: messages to them stand out
		std::string who(int at, int h) const;	// who wrote the message that many units below the view's top; as to be called

	private:
		struct Item { std::string text, emote; std::shared_ptr<const Emote> more; int x = 0, line = 0, w = 0; SDL_Color color = {}; bool bold = false; };
		struct Row { ChatMessage msg; std::vector<Item> items; int lines = 1; bool removed = false, forMe = false;
			bool written = false; Uint32 until = 0; };	// an emote is written as its name; when to look whether a picture is overdue
		void layout(Panel& p, Row& r) const;
		template <class F> void again(Panel& p, F which);	// lays out the rows which() is true for; what's being read stays where it is
		std::string address(const Panel& p, const std::string& emote, const Emote* more) const;	// of its picture; empty: just text
		int height(const Row& r) const;
		std::deque<Row> rows;
		std::shared_ptr<const EmoteSet> more;
		std::unordered_map<std::string, Uint32> asked;	// the pictures drawn that aren't here, and since when
		int width = 600, size = 17;
		bool emotes = true;
		int offset = 0;	// units scrolled up from the newest
		int total = 0;	// every row's height
	};
	SDL_Color readable(const std::string& hex, const std::string& name);	// a chatter's colour, readable on the theme's ground
}
