#pragma once
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace app
{
	struct Emote	// one that isn't Twitch's own (emotes.h)
	{
		std::string small, big;	// its picture's addresses, the second at twice the size
		float wide = 1;	// its width for a height of 1
		bool over = false;	// drawn over the emote before it
	};
	struct ChatPart
	{
		std::string text;	// words, or an emote's name
		std::string emote;	// the id of one of Twitch's, empty for text
		std::shared_ptr<const Emote> more = nullptr;	// one of the others
	};
	struct ChatMessage
	{
		enum Kind { Text, Clear, Delete, Notice } kind = Text;
		std::string id, login, name, color;	// color: "#RRGGBB" or empty
		std::string to;	// an answer to a message of this login's
		std::vector<ChatPart> parts;
		bool moderator = false, subscriber = false, broadcaster = false, action = false;
	};

	// One IRC line from Twitch. False: nothing to show (a join, a room state...). ping: must be answered with PONG.
	bool parseChatLine(const std::string& line, ChatMessage& out, bool& ping);

	// Is this message to the one called login: @login, or the name alone, as a word of its own?
	bool mentions(const std::string& text, const std::string& login);

	// A channel's chat, read only and signed out (Twitch lets anyone read as "justinfan<number>"), on a thread of its
	// own that connects again by itself. onNews runs on that thread: push an event, nothing more.
	class Chat
	{
	public:
		void start(const std::string& channel, std::function<void()> onNews);
		void stop();
		~Chat() { stop(); }
		std::vector<ChatMessage> take();
		bool connected() const;
		static int running();	// threads still winding down

	private:
		struct Session;
		std::shared_ptr<Session> s;
	};
}
