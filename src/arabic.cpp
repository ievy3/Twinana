#include "arabic.h"
#include <cstdint>
#include <vector>

namespace app
{
	namespace
	{
		// Unicode's ready-made forms follow each other: alone, at the end, at the beginning, in the middle. A letter with
		// two of them only joins the one before it.
		struct Shape { uint16_t letter, first; uint8_t forms; };
		const Shape SHAPES[] = {
			{0x0621, 0xFE80, 1}, {0x0622, 0xFE81, 2}, {0x0623, 0xFE83, 2}, {0x0624, 0xFE85, 2}, {0x0625, 0xFE87, 2}, {0x0626, 0xFE89, 4}, {0x0627, 0xFE8D, 2},
			{0x0628, 0xFE8F, 4}, {0x0629, 0xFE93, 2}, {0x062A, 0xFE95, 4}, {0x062B, 0xFE99, 4}, {0x062C, 0xFE9D, 4}, {0x062D, 0xFEA1, 4}, {0x062E, 0xFEA5, 4},
			{0x062F, 0xFEA9, 2}, {0x0630, 0xFEAB, 2}, {0x0631, 0xFEAD, 2}, {0x0632, 0xFEAF, 2}, {0x0633, 0xFEB1, 4}, {0x0634, 0xFEB5, 4}, {0x0635, 0xFEB9, 4},
			{0x0636, 0xFEBD, 4}, {0x0637, 0xFEC1, 4}, {0x0638, 0xFEC5, 4}, {0x0639, 0xFEC9, 4}, {0x063A, 0xFECD, 4}, {0x0641, 0xFED1, 4}, {0x0642, 0xFED5, 4},
			{0x0643, 0xFED9, 4}, {0x0644, 0xFEDD, 4}, {0x0645, 0xFEE1, 4}, {0x0646, 0xFEE5, 4}, {0x0647, 0xFEE9, 4}, {0x0648, 0xFEED, 2}, {0x0649, 0xFEEF, 2},
			{0x064A, 0xFEF1, 4}, {0x067E, 0xFB56, 4}, {0x0686, 0xFB7A, 4}, {0x0698, 0xFB8A, 2}, {0x06A9, 0xFB8E, 4}, {0x06AF, 0xFB92, 4}, {0x06CC, 0xFBFC, 4}};
		const Shape* shape(uint32_t c)
		{
			for (auto& s : SHAPES)
				if (s.letter == c) return &s;
			return nullptr;
		}
		// lam and alef are one sign together: alone, and at the end
		uint32_t withLam(uint32_t alef) { return alef == 0x0622 ? 0xFEF5 : alef == 0x0623 ? 0xFEF7 : alef == 0x0625 ? 0xFEF9 : alef == 0x0627 ? 0xFEFB : 0; }
		bool marks(uint32_t c)
		{
			return (c >= 0x0591 && c <= 0x05BD) || c == 0x05BF || c == 0x05C1 || c == 0x05C2 || c == 0x05C4 || c == 0x05C5 || c == 0x05C7 ||
				(c >= 0x0610 && c <= 0x061A) || (c >= 0x064B && c <= 0x065F) || c == 0x0670 || (c >= 0x06D6 && c <= 0x06DC) || (c >= 0x06DF && c <= 0x06E4);
		}

		struct Sign { uint32_t c; std::vector<uint32_t> above; };

		std::vector<Sign> signs(const std::string& s)
		{
			std::vector<Sign> out;
			for (size_t i = 0; i < s.size();)
			{
				const unsigned char b = s[i++];
				uint32_t c = b < 0x80 ? b : b >= 0xF0 ? b & 7 : b >= 0xE0 ? b & 15 : b & 31;
				for (; i < s.size() && (s[i] & 0xC0) == 0x80; i++) c = c << 6 | (s[i] & 0x3F);
				if (marks(c) && !out.empty()) out.back().above.push_back(c);
				else out.push_back({c, {}});
			}
			return out;
		}

		void put(std::string& o, uint32_t c)
		{
			if (c < 0x80) o += (char)c;
			else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
			else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
			else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
		}
	}

	std::string turnedRound(const std::string& word)
	{
		std::vector<Sign> w = signs(word), done;
		// (the line that draws a word out, 0x0640, joins on both sides and has one form)
		auto toNext = [](uint32_t c) { const Shape* s = shape(c); return c == 0x0640 || (s && s->forms == 4); };
		auto toLast = [](uint32_t c) { const Shape* s = shape(c); return c == 0x0640 || (s && s->forms > 1); };
		bool held = false;	// the sign before this one reaches for it
		for (size_t i = 0; i < w.size(); i++)
		{
			Sign s = w[i];
			const uint32_t c = s.c;
			const bool last = held && toLast(c);
			if (const uint32_t both = c == 0x0644 && i + 1 < w.size() ? withLam(w[i + 1].c) : 0)
			{
				s.c = both + last;
				s.above.insert(s.above.end(), w[i + 1].above.begin(), w[i + 1].above.end());
				i++;
				held = false;
			}
			else
			{
				const bool next = toNext(c) && i + 1 < w.size() && toLast(w[i + 1].c);
				if (const Shape* f = shape(c)) s.c = f->first + (next ? last ? 3 : 2 : last ? 1 : 0);
				held = toNext(c);
			}
			if (c != 0x200C) done.push_back(s);	// (it has done its work: it keeps two letters apart)
		}
		std::string out;
		for (size_t i = done.size(); i-- > 0;)
		{
			put(out, done[i].c);
			for (uint32_t m : done[i].above) put(out, m);
		}
		return out;
	}
}
