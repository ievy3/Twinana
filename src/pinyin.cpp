#include "pinyin.h"
#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace app
{
	bool Pinyin::load(const std::string& path)
	{
		std::ifstream f(path, std::ios::binary);
		std::ostringstream all;	// (a card that can't be read leaves it empty; an iterator would throw)
		if (f) all << f.rdbuf();
		text = all.str();
		starts.clear();
		for (size_t i = 0; i < text.size(); i = text.find('\n', i) == std::string::npos ? text.size() : text.find('\n', i) + 1) starts.push_back((uint32_t)i);
		return loaded();
	}

	std::string Pinyin::line(const std::string& key) const
	{
		const std::string k = key + " ";
		auto it = std::lower_bound(starts.begin(), starts.end(), k, [&](uint32_t at, const std::string& k) { return text.compare(at, k.size(), k) < 0; });
		if (it == starts.end() || text.compare(*it, k.size(), k)) return "";
		const size_t from = *it + k.size();
		return text.substr(from, text.find('\n', from) - from);
	}

	bool Pinyin::syllable(const std::string& s) const
	{
		const std::string l = line(s);
		for (size_t i = 0, e; i < l.size(); i = e + 1)
			if ((e = std::min(l.find(' ', i), l.size())) - i == 3) return true;
		return false;
	}

	std::vector<Pinyin::Word> Pinyin::look(const std::string& typed) const
	{
		std::vector<Word> out;
		std::set<std::string> had;
		auto add = [&](const std::string& words, size_t letters) {
			for (size_t i = 0; i < words.size();)
			{
				const size_t e = std::min(words.find(' ', i), words.size());
				if (e > i && had.insert(words.substr(i, e - i)).second) out.push_back({words.substr(i, e - i), letters});
				i = e + 1;
			}
		};
		// can the letters from here on be syllables, the last one perhaps not finished? In "kanguo" they can after "kan", not
		// after "kang". (Far ones don't matter)
		const size_t size = typed.size(), far = std::min<size_t>(size, 40);
		std::vector<bool> good(size + 1, true);
		for (size_t i = far; i-- > 0;)
		{
			good[i] = false;
			for (size_t n = 1; n <= 6 && i + n <= size && !good[i]; n++)
			{
				const std::string part = typed.substr(i, n);
				good[i] = (good[i + n] && syllable(part)) || (i + n == size && !line(part + "*").empty());
			}
		}
		// (a syllable seldom begins with a vowel after another: "wanguo" is wan-guo, not wangu-o)
		auto place = [&](size_t n) { return !good[n] ? 2 : n < size && std::string("aeo").find(typed[n]) != std::string::npos ? 1 : 0; };
		for (int p = 0; p < 3; p++)
			for (size_t n = std::min<size_t>(size, 24); n > 0; n--)
				if (place(n) == p) add(line(typed.substr(0, n)), n);
		// nothing whole yet: what it may become
		for (size_t n = typed.size(); n > 0 && out.empty(); n--) add(line(typed.substr(0, n) + "*"), n);
		return out;
	}
}
