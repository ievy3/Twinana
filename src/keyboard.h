#pragma once
#include "pinyin.h"
#include <string>
#include <vector>

namespace app
{
	// Hangul from single letters, the way a Korean two-set keyboard puts them together: ㅎ ㅏ ㄴ ㄱ ㅡ ㄹ -> 한글
	class Hangul
	{
	public:
		std::string done;	// finished text, UTF-8
		void letter(char32_t jamo);	// a compatibility letter, U+3131..U+3163
		void plain(const std::string& s) { finish(); done += s; }
		void erase();	// a letter back within the syllable being made, a whole character before it
		void finish();
		void clear() { done.clear(); cho = jung = jong = 0; }
		std::string text() const { return done + making(); }
		std::string making() const;	// the syllable not finished yet

	private:
		char32_t cho = 0, jung = 0, jong = 0;	// compatibility letters, 0: none
	};

	// か -> が, は -> ば -> ぱ -> は, つ -> っ -> づ -> つ; the same in katakana. Others stay what they are
	char32_t nextKana(char32_t c);
	// a Vietnamese vowel with a tone (0 ́  1 ̀  2 ̉  3 ̃  4 ̣ ) in place of the one it has; the same tone again takes it off
	char32_t withTone(char32_t vowel, int tone);
	// the same for the word a text ends in, on the vowel where Vietnamese writes it: cua -> của, nguoi with ư and ơ -> người
	void addTone(std::string& text, int tone);

	// The on-screen keyboard: what the keys are, which one is chosen, and the text typed. The app draws it.
	// It has a page for each language, one of signs and digits, and one to pick the language from. X goes between English
	// and the language picked last. Chinese is typed by its sound: while there are letters of it, the words they can stand
	// for take the place of the digits' row.
	class Keyboard
	{
	public:
		enum Kind { Letter, Mark, Shift, Toggle, Languages, Symbols, Space, Delete, Go, Pick, Word, More };	// Word: one the letters stand for; More: the next ones
		struct Key { Kind kind; std::string label, out; float x, w; int row; };	// x, w in tenths of the width
		static constexpr int ROWS = 5;
		Keyboard() { build(); }
		const std::vector<Key>& keys() const { return layout; }
		int chosen = 0;
		bool shifted() const { return shift; }
		bool picking() const { return choosing; }	// the page with the languages is open
		void closePicker() { choosing = false; build(); chosen = 0; }
		void move(int dx, int dy);
		bool press(int key);	// true: the go key
		int find(const Key& k) const;	// where that key is now, -1 if there's none like it: the page may have changed since
		bool go();	// what the go key does
		void nextScript();
		void toggleShift();	// (with Chinese being typed: takes the first word)
		std::string text() const { return h.text() + spell; }
		bool spelling() const { return !spell.empty(); }	// Chinese is being typed
		void clear();
		void erase();
		void insert(const std::string& s);
		std::string language() const;	// "en", "ko"...
		std::string second() const;	// the one X changes to; "" till one was picked
		void use(const std::string& language, const std::string& second);	// (unknown ones: English, none)
		static std::vector<std::string> languages();
		static void wordsIn(const std::string& dir) { words = dir; }	// where the Chinese word lists are
		size_t most = 50;	// characters

	private:
		void build();
		void pick(int language);
		void settle();	// the letters of a word not chosen stay letters; build() has to follow
		void take(int word);	// one of `found`
		void look();	// for the words, after the letters have changed
		void stay(const Key& was);	// on another page: the same key chosen, or the nearest to where it was
		Hangul h;
		std::vector<Key> layout;
		int lang = 0, other = -1;
		bool symbols = false, shift = false, choosing = false;
		std::string spell;
		std::vector<Pinyin::Word> found;
		size_t from = 0;	// the first of them that's shown
		static std::string words;
	};
	size_t countChars(const std::string& s);
}
