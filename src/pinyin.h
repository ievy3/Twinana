#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace app
{
	// Chinese from its sound: what letters like "nihao" can stand for, from a word list (assets/pinyin, made by
	// tools/make-pinyin.cpp). Lines of it are sorted: "ni 你 尼 ...", "nihao 你好", and "nih" is "ni" with an h to come.
	class Pinyin
	{
	public:
		bool load(const std::string& path);
		bool loaded() const { return !starts.empty(); }
		struct Word { std::string text; size_t letters; };	// letters: how many of those typed it takes
		std::vector<Word> look(const std::string& typed) const;	// the best first: for all the letters, then for fewer of them

	private:
		std::string line(const std::string& key) const;	// the words after it, "" if there's no such line
		bool syllable(const std::string& s) const;	// a whole one: its line has single characters
		std::string text;
		std::vector<uint32_t> starts;
	};
}
