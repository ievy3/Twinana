#include "chat.h"
#include "applog.h"
#include "http.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <curl/curl.h>
#include <map>
#include <poll.h>
#include <random>
#include <thread>

namespace app
{
	namespace
	{
		std::string unescapeTag(const std::string& s)
		{
			std::string o;
			for (size_t i = 0; i < s.size(); i++)
			{
				if (s[i] != '\\' || i + 1 >= s.size()) { o += s[i]; continue; }
				char c = s[++i];
				o += c == 's' ? ' ' : c == ':' ? ';' : c == 'n' || c == 'r' ? ' ' : c;
			}
			return o;
		}

		// byte offsets of each character: Twitch counts an emote's place in characters, not bytes
		std::vector<size_t> characters(const std::string& s)
		{
			std::vector<size_t> at;
			for (size_t i = 0; i < s.size(); i++)
				if (((unsigned char)s[i] & 0xC0) != 0x80) at.push_back(i);
			at.push_back(s.size());
			return at;
		}

		std::vector<ChatPart> split(const std::string& text, const std::string& emotes)
		{
			struct Range { size_t from, to; std::string id; };
			std::vector<Range> ranges;
			// 25:0-4,12-16/1902:6-10
			size_t i = 0;
			while (i < emotes.size())
			{
				size_t slash = emotes.find('/', i);
				if (slash == std::string::npos) slash = emotes.size();
				std::string one = emotes.substr(i, slash - i);
				i = slash + 1;
				size_t colon = one.find(':');
				if (colon == std::string::npos) continue;
				std::string id = one.substr(0, colon);
				// the id becomes part of an address: only what Twitch's ids are made of
				if (id.empty() || !std::all_of(id.begin(), id.end(), [](char c) { return isalnum((unsigned char)c) || c == '_'; })) continue;
				size_t k = colon + 1;
				while (k < one.size())
				{
					char* end = nullptr;
					size_t a = strtoul(one.c_str() + k, &end, 10);
					if (*end != '-') break;
					size_t b = strtoul(end + 1, &end, 10);
					ranges.push_back({a, b, id});
					if (*end != ',') break;
					k = end + 1 - one.c_str();
				}
			}
			std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
			std::vector<ChatPart> out;
			auto at = characters(text);
			size_t pos = 0, count = at.size() - 1;
			for (auto& r : ranges)
			{
				if (r.from < pos || r.to < r.from || r.to >= count) continue;
				if (r.from > pos) out.push_back({text.substr(at[pos], at[r.from] - at[pos]), ""});
				out.push_back({text.substr(at[r.from], at[r.to + 1] - at[r.from]), r.id});
				pos = r.to + 1;
			}
			if (pos < count) out.push_back({text.substr(at[pos]), ""});
			return out;
		}
	}

	bool mentions(const std::string& text, const std::string& login)
	{
		if (login.empty()) return false;
		auto low = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; };
		auto part = [&](size_t i) { return i < text.size() && (isalnum((unsigned char)text[i]) || text[i] == '_'); };
		for (size_t i = 0; i + login.size() <= text.size(); i++)
		{
			size_t n = 0;
			while (n < login.size() && low(text[i + n]) == low(login[n])) n++;
			if (n == login.size() && !(i && part(i - 1)) && !part(i + n)) return true;
		}
		return false;
	}

	bool parseChatLine(const std::string& line, ChatMessage& m, bool& ping)
	{
		ping = false;
		m = ChatMessage{};
		size_t i = 0;
		std::map<std::string, std::string> tags;
		if (i < line.size() && line[i] == '@')
		{
			size_t sp = line.find(' ');
			if (sp == std::string::npos) return false;
			size_t k = 1;
			while (k < sp)
			{
				size_t e = std::min(line.find(';', k), sp), q = line.find('=', k);
				if (q != std::string::npos && q < e) tags[line.substr(k, q - k)] = line.substr(q + 1, e - q - 1);
				k = e + 1;
			}
			i = sp + 1;
		}
		std::string prefix;
		if (i < line.size() && line[i] == ':')
		{
			size_t sp = line.find(' ', i);
			if (sp == std::string::npos) return false;
			prefix = line.substr(i + 1, sp - i - 1);
			i = sp + 1;
		}
		size_t sp = line.find(' ', i);
		std::string cmd = line.substr(i, sp == std::string::npos ? sp : sp - i);
		std::string text;
		size_t colon = sp == std::string::npos ? sp : line.find(" :", sp);
		if (colon != std::string::npos) text = line.substr(colon + 2);

		if (cmd == "PING") { ping = true; return false; }
		if (cmd == "CLEARCHAT") { m.kind = ChatMessage::Clear; m.login = text; return true; }
		if (cmd == "CLEARMSG") { m.kind = ChatMessage::Delete; m.id = tags["target-msg-id"]; return !m.id.empty(); }
		if (cmd == "USERNOTICE")
		{
			m.kind = ChatMessage::Notice;
			std::string say = unescapeTag(tags["system-msg"]);
			if (say.empty()) return false;
			m.parts.push_back({say, ""});
			return true;
		}
		if (cmd != "PRIVMSG" || text.empty()) return false;
		size_t bang = prefix.find('!');
		m.login = prefix.substr(0, bang);
		m.id = tags["id"];
		m.name = unescapeTag(tags["display-name"]);
		if (m.name.empty()) m.name = m.login;
		if (tags["color"].size() == 7) m.color = tags["color"];
		m.to = tags["reply-parent-user-login"];
		const std::string& badges = tags["badges"];
		m.broadcaster = badges.find("broadcaster/") != std::string::npos;
		m.moderator = tags["mod"] == "1";
		m.subscriber = tags["subscriber"] == "1";
		if (text.size() > 9 && text.compare(0, 8, "\001ACTION ") == 0)
		{
			m.action = true;
			text = text.substr(8, text.size() - 8 - (text.back() == '\001' ? 1 : 0));
		}
		m.parts = split(text, tags["emotes"]);
		return true;
	}

	static std::atomic<int> alive{0};
	int Chat::running() { return alive.load(); }

	struct Chat::Session
	{
		std::string channel;
		std::function<void()> onNews;
		std::atomic<bool> quit{false}, up{false};
		std::mutex m;
		std::deque<ChatMessage> news;

		void nap(int ms)
		{
			for (int t = 0; t < ms && !quit; t += 100) std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		bool send(CURL* h, const std::string& s)
		{
			size_t done = 0;
			while (done < s.size() && !quit)
			{
				size_t n = 0;
				CURLcode c = curl_easy_send(h, s.data() + done, s.size() - done, &n);
				if (c == CURLE_AGAIN) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); continue; }
				if (c != CURLE_OK) return false;
				done += n;
			}
			return true;
		}

		// one connection, till it drops: libcurl makes the TLS connection (certificate checked), the lines are ours
		void connection()
		{
			CURL* h = curl_easy_init();
			if (!h) return;
			curl_easy_setopt(h, CURLOPT_URL, "https://irc.chat.twitch.tv:6697");
			curl_easy_setopt(h, CURLOPT_CONNECT_ONLY, 1L);
			curl_easy_setopt(h, CURLOPT_SSL_ENABLE_ALPN, 0L);
			curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
			curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
			if (caBundle()) curl_easy_setopt(h, CURLOPT_CAINFO, caBundle());
			CURLcode c = curl_easy_perform(h);
			curl_socket_t fd = CURL_SOCKET_BAD;
			if (c == CURLE_OK) curl_easy_getinfo(h, CURLINFO_ACTIVESOCKET, &fd);
			if (c != CURLE_OK || fd == CURL_SOCKET_BAD)
			{
				logf("chat: %s", curl_easy_strerror(c));
				curl_easy_cleanup(h);
				return;
			}
			std::random_device rd;
			std::string hello = "CAP REQ :twitch.tv/tags twitch.tv/commands\r\nNICK justinfan" + std::to_string(10000 + rd() % 80000) +
				"\r\nJOIN #" + channel + "\r\n";
			bool ok = send(h, hello);
			std::string buf;
			auto heard = std::chrono::steady_clock::now();
			bool asked = false;
			while (ok && !quit)
			{
				char in[8192];
				size_t n = 0;
				c = curl_easy_recv(h, in, sizeof in, &n);
				if (c == CURLE_AGAIN)
				{
					pollfd p = {(int)fd, POLLIN, 0};
					poll(&p, 1, 250);
					// silence can be a quiet chat or a dead Wi-Fi: ask after 4 minutes, give up a little later
					auto quiet = std::chrono::steady_clock::now() - heard;
					if (quiet > std::chrono::seconds(240) && !asked) { asked = true; ok = send(h, "PING :twinana\r\n"); }
					if (quiet > std::chrono::seconds(255)) break;
					continue;
				}
				if (c != CURLE_OK || n == 0) break;
				heard = std::chrono::steady_clock::now();
				asked = false;
				up = true;
				buf.append(in, n);
				if (buf.size() > 1u << 20) break;	// (never a line that long)
				bool any = false;
				size_t from = 0, e;
				while ((e = buf.find("\r\n", from)) != std::string::npos)
				{
					ChatMessage msg;
					bool ping = false;
					if (parseChatLine(buf.substr(from, e - from), msg, ping))
					{
						std::lock_guard<std::mutex> g(m);
						news.push_back(std::move(msg));
						if (news.size() > 300) news.pop_front();
						any = true;
					}
					if (ping) ok = send(h, "PONG :tmi.twitch.tv\r\n");
					from = e + 2;
				}
				buf.erase(0, from);
				if (any && !quit) onNews();
			}
			up = false;
			curl_easy_cleanup(h);
		}

		void run()
		{
			int wait = 1000;
			while (!quit)
			{
				auto t = std::chrono::steady_clock::now();
				connection();
				if (quit) break;
				if (std::chrono::steady_clock::now() - t > std::chrono::seconds(30)) wait = 1000;
				logf("chat: disconnected, again in %d ms", wait);
				onNews();
				nap(wait);
				wait = std::min(wait * 2, 15000);
			}
		}
	};

	void Chat::start(const std::string& channel, std::function<void()> onNews)
	{
		stop();
		s = std::make_shared<Session>();
		s->channel = channel;
		s->onNews = std::move(onNews);
		alive++;
		std::thread([p = s] { p->run(); alive--; }).detach();
	}

	void Chat::stop()
	{
		if (s) s->quit = true;	// (the thread sees it within a quarter of a second and lets go of the session)
		s.reset();
	}

	std::vector<ChatMessage> Chat::take()
	{
		std::vector<ChatMessage> out;
		if (!s) return out;
		std::lock_guard<std::mutex> g(s->m);
		out.assign(std::make_move_iterator(s->news.begin()), std::make_move_iterator(s->news.end()));
		s->news.clear();
		return out;
	}

	bool Chat::connected() const { return s && s->up; }
}
