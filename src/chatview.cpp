#include "chatview.h"
#include "lang.h"
#include "theme.h"
#include <algorithm>
#include <cstdlib>

namespace app
{
	static constexpr int GAP = 4;	// between two messages
	static const Uint32 SOON = 1500;	// how long an emote's place waits for its picture
	static int lineOf(int size) { return size * 3 / 2; }

	SDL_Color readable(const std::string& hex, const std::string& name)
	{
		int r = 0, g = 0, b = 0;
		if (hex.size() == 7 && sscanf(hex.c_str() + 1, "%2x%2x%2x", (unsigned*)&r, (unsigned*)&g, (unsigned*)&b) == 3) {}
		else
		{
			static const SDL_Color own[] = {{255, 127, 80, 255}, {154, 205, 50, 255}, {95, 200, 255, 255}, {255, 105, 180, 255},
				{90, 220, 160, 255}, {218, 165, 32, 255}, {190, 150, 255, 255}, {255, 120, 120, 255}};
			unsigned h = 0;
			for (unsigned char c : name) h = h * 31 + c;
			r = own[h % 8].r;
			g = own[h % 8].g;
			b = own[h % 8].b;
		}
		// too light to read on a light ground: darkened till it isn't; too dark on a dark one: mixed with white
		for (int i = 0; theme.light && i < 20 && r * 299 + g * 587 + b * 114 > 105000; i++) { r = r * 9 / 10; g = g * 9 / 10; b = b * 9 / 10; }
		for (int i = 0; !theme.light && i < 12 && r * 299 + g * 587 + b * 114 < 125000; i++) { r += (255 - r) / 6 + 1; g += (255 - g) / 6 + 1; b += (255 - b) / 6 + 1; }
		return {(Uint8)std::min(r, 255), (Uint8)std::min(g, 255), (Uint8)std::min(b, 255), 255};
	}

	std::string ChatView::address(const Panel& p, const std::string& emote, const Emote* more) const
	{
		const bool big = lineOf(size) * p.scale > 34;
		if (more) return big ? more->big : more->small;
		if (emote.empty()) return "";
		return "https://static-cdn.jtvnw.net/emoticons/v2/" + emote + (theme.light ? "/static/light/" : "/static/dark/") + (big ? "2.0" : "1.0");
	}

	int ChatView::height(const Row& r) const { return r.lines * lineOf(size) + GAP; }

	void ChatView::layout(Panel& p, Row& r) const
	{
		r.items.clear();
		r.written = false;
		int x = 0, line = 0;
		const int emoteSize = lineOf(size);
		// text goes on in the same item while colour and line stay: fewer textures
		auto put = [&](const std::string& s, int w, SDL_Color c, bool bold) {
			if (!r.items.empty())
			{
				Item& l = r.items.back();
				if (l.emote.empty() && !l.more && l.line == line && l.bold == bold && l.color.r == c.r && l.color.g == c.g && l.color.b == c.b)
				{
					l.text += s;
					l.w += w;
					x += w;
					return;
				}
			}
			Item i;
			i.text = s;
			i.x = x;
			i.line = line;
			i.w = w;
			i.color = c;
			i.bold = bold;
			r.items.push_back(i);
			x += w;
		};
		auto words = [&](const std::string& s, SDL_Color c, bool bold) {
			std::string word;
			auto flush = [&] {
				if (word.empty()) return;
				int w = p.width(word, size, bold);
				if (x + w > width && x > 0)
				{
					x = 0;
					line++;
					if (word == " ") { word.clear(); return; }
				}
				if (w <= width) put(word, w, c, bold);
				else
					for (size_t i = 0; i < word.size();)
					{
						size_t from = i;
						nextSign(word, i);
						std::string one = word.substr(from, i - from);
						int cw = p.width(one, size, bold);
						if (x + cw > width) { x = 0; line++; }
						put(one, cw, c, bold);
					}
				word.clear();
			};
			for (size_t i = 0; i < s.size();)
			{
				size_t from = i;
				uint32_t ch = nextChar(s, i);
				// kana and hanzi break anywhere; Korean, like Latin, at its spaces
				bool anywhere = (ch >= 0x2E80 && ch < 0xA000) || (ch >= 0xF900 && ch < 0xFB00) || (ch >= 0xFF00 && ch < 0xFFF0);
				if (anywhere) flush();
				word.append(s, from, i - from);
				if (ch == ' ' || anywhere) flush();
			}
			flush();
		};
		const ChatMessage& m = r.msg;
		const SDL_Color body = theme.ink, dim = theme.dim;
		if (m.kind == ChatMessage::Notice)
			for (auto& part : m.parts) words(part.text, theme.lilac, false);
		else
		{
			SDL_Color c = readable(m.color, m.login);
			if (m.broadcaster) words(tr("[host]") + std::string(" "), theme.light ? SDL_Color{190, 20, 40, 255} : SDL_Color{255, 110, 110, 255}, false);
			else if (m.moderator) words(tr("[mod]") + std::string(" "), theme.light ? SDL_Color{0, 115, 60, 255} : SDL_Color{80, 220, 130, 255}, false);
			words(m.name, c, true);
			words(m.action ? " " : ": ", dim, false);
			// an emote's picture; one that can't be had, or takes too long, is a word like the others
			auto drawn = [&](const ChatPart& part) {
				if (!emotes || (part.emote.empty() && !part.more)) return false;
				const std::string url = address(p, part.emote, part.more.get());
				if (p.has(url)) return true;
				if (!p.lost(url))
					if (auto it = asked.find(url); it == asked.end() || SDL_GetTicks() - it->second < SOON) return true;
				r.written = true;
				return false;
			};
			int under = -1, slot = 0;	// the emote just before, for one that goes over it, and where its place begins
			if (r.removed) words(tr("(deleted)"), dim, false);
			else
				for (size_t k = 0; k < m.parts.size(); k++)
				{
					const ChatPart& part = m.parts[k];
					if (!drawn(part))
					{
						const bool blank = part.text.find_first_not_of(' ') == std::string::npos;
						// (the space before one that goes over the last isn't seen)
						if (blank && under >= 0 && k + 1 < m.parts.size() && m.parts[k + 1].more && m.parts[k + 1].more->over && drawn(m.parts[k + 1])) continue;
						words(part.text, m.action ? c : body, false);
						if (!blank) under = -1;
						continue;
					}
					Item i;
					i.text = part.text;
					i.emote = part.emote;
					i.more = part.more;
					i.w = part.more ? std::min(width, (int)(emoteSize * part.more->wide)) : emoteSize;
					const bool over = part.more && part.more->over && under >= 0;
					if (!over) { under = (int)r.items.size(); slot = x; }
					const int wide = over ? std::max(i.w, x - 2 - slot) : i.w;
					if (slot + wide > width) { slot = 0; line++; }
					r.items.push_back(i);
					// (all of them in the middle of the widest one's place)
					for (size_t n = under; n < r.items.size(); n++) { r.items[n].x = slot + (wide - r.items[n].w) / 2; r.items[n].line = line; }
					x = slot + wide + 2;
				}
		}
		r.lines = line + 1;
	}

	template <class F> void ChatView::again(Panel& p, F which)
	{
		int below = 0, moved = 0;	// (the newer ones, as high as they were)
		for (size_t i = rows.size(); i-- > 0;)
		{
			Row& r = rows[i];
			const int was = height(r);
			if (which(r))
			{
				layout(p, r);
				total += height(r) - was;
				if (below < offset) moved += height(r) - was;
			}
			below += was;
		}
		offset = std::max(0, offset + moved);
	}

	void ChatView::add(Panel& p, std::vector<ChatMessage> news, int w, int sz, bool em)
	{
		if (w != width || sz != size || em != emotes) layoutAll(p, w, sz, em);
		for (auto& m : news)
		{
			if (m.kind == ChatMessage::Clear || m.kind == ChatMessage::Delete)
			{
				if (m.kind == ChatMessage::Clear && m.login.empty()) { clear(); continue; }
				again(p, [&](Row& r) {
					return !r.removed && r.msg.kind == ChatMessage::Text && (m.kind == ChatMessage::Delete ? r.msg.id == m.id : r.msg.login == m.login) &&
						(r.removed = true);
				});
				continue;
			}
			Row r;
			r.msg = std::move(m);
			if (more && r.msg.kind == ChatMessage::Text) findEmotes(r.msg.parts, *more);
			if (r.msg.kind == ChatMessage::Text && r.msg.login != me)
			{
				std::string text;
				for (auto& part : r.msg.parts) text += part.text;
				r.forMe = !me.empty() && (r.msg.to == me || mentions(text, me) || (!shown.empty() && !mentions(shown, me) && text.find("@" + shown) != std::string::npos));
			}
			layout(p, r);
			total += height(r);
			if (offset > 0) offset += height(r);	// reading further up: what's read stays where it is
			rows.push_back(std::move(r));
			if (rows.size() > 200) { total -= height(rows.front()); rows.pop_front(); }
		}
	}

	void ChatView::layoutAll(Panel& p, int w, int sz, bool em)
	{
		width = w;
		size = sz;
		emotes = em;
		total = 0;
		offset = 0;
		for (auto& r : rows) { layout(p, r); total += height(r); }
	}

	void ChatView::know(Panel& p, std::shared_ptr<const EmoteSet> set)
	{
		more = std::move(set);
		again(p, [&](Row& r) {
			if (!more || r.msg.kind != ChatMessage::Text) return false;
			const auto found = [&] { return std::count_if(r.msg.parts.begin(), r.msg.parts.end(), [](const ChatPart& c) { return (bool)c.more; }); };
			const auto before = found();
			findEmotes(r.msg.parts, *more);
			return found() != before;
		});
	}

	void ChatView::pictured(Panel& p, const std::string& url)
	{
		const bool here = p.has(url);
		if (here) asked.erase(url);
		const auto its = [&](const auto& c) { return (!c.emote.empty() || c.more) && address(p, c.emote, c.more.get()) == url; };
		again(p, [&](const Row& r) {
			if (here) return r.written && std::any_of(r.msg.parts.begin(), r.msg.parts.end(), its);
			return std::any_of(r.items.begin(), r.items.end(), its);	// (where it's a name already nothing changes)
		});
	}

	bool ChatView::overdue(Panel& p)
	{
		const Uint32 now = SDL_GetTicks();
		bool any = false;
		again(p, [&](Row& r) {
			if (!r.until || (int)(now - r.until) < 0) return false;
			r.until = 0;
			const bool here = std::all_of(r.items.begin(), r.items.end(), [&](const Item& i) { return (i.emote.empty() && !i.more) || p.has(address(p, i.emote, i.more.get())); });
			any |= !here;
			return !here;
		});
		return any;
	}

	void ChatView::scroll(int by, int view) { offset = std::clamp(offset + by, 0, std::max(0, total - view)); }

	std::string ChatView::who(int y, int h) const
	{
		int at = std::min(h, total) + offset;
		for (size_t i = rows.size(); i-- > 0;)
		{
			const Row& r = rows[i];
			const int bottom = at;
			at -= height(r);
			if (y < at || y >= bottom) continue;
			if (r.msg.kind != ChatMessage::Text) return "";
			// (the shown name is what people write, but one in other letters than the login doesn't call anybody)
			return mentions(r.msg.name, r.msg.login) ? r.msg.name : r.msg.login;
		}
		return "";
	}

	void ChatView::draw(Panel& p, int x, int y, int w, int h)
	{
		offset = std::clamp(offset, 0, std::max(0, total - h));	// (the box can have grown since: the keyboard put away)
		p.clip(x - 8, y, w + 16, h);
		const int lh = lineOf(size);
		// the newest at the bottom; a chat that doesn't fill the box yet starts at its top
		int at = y + std::min(h, total) + offset;
		for (size_t i = rows.size(); i-- > 0;)
		{
			Row& r = rows[i];
			at -= r.lines * lh + GAP;
			if (at >= y + h) continue;
			if (at + r.lines * lh < y) break;
			if (r.forMe) p.round(x - 8, at, w + 16, r.lines * lh + 2, 6, theme.forMe);
			for (auto& it : r.items)
			{
				int iy = at + it.line * lh;
				if (iy >= y + h || iy + lh < y) continue;
				if (it.emote.empty() && !it.more) { p.text(x + it.x, iy, it.text, size, it.color, it.bold); continue; }
				const std::string url = address(p, it.emote, it.more.get());
				if (p.image(url, x + it.x, iy, it.w, lh)) continue;
				const Uint32 due = std::max<Uint32>(1, asked.emplace(url, SDL_GetTicks()).first->second + SOON);
				if (!r.until || (int)(due - r.until) < 0) r.until = due;
			}
			if (r.written)
				for (auto& part : r.msg.parts)
					if (!part.emote.empty() || part.more) p.want(address(p, part.emote, part.more.get()));
		}
		p.unclip();
	}
}
