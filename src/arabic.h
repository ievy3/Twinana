#pragma once
#include <string>

namespace app
{
	// A word written from right to left, for an SDL_ttf that can't shape one (BananaOS's: no HarfBuzz): each Arabic letter
	// in the form it has where it stands (alone, at the end, the beginning, in the middle), and the order turned round, so
	// that drawing it from left to right gives the word. Hebrew is only turned round. Marks stay behind their letter.
	std::string turnedRound(const std::string& word);
}
