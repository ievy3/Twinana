#pragma once
#include <string>
#include <vector>

namespace app
{
	// The app's own text in other languages. The code keeps its English lines and tr() looks each one up as it is, so a
	// line with no translation stays English. A language is a file, assets/lang/<code>.tsv: "#: language = <its name>", then
	// lines of English, a tab and the translation ("#: decimal = ," and "#: ten thousands = 만" say how it writes numbers). The codes are BananaOS's; any file put there is a language offered.
	struct UiLanguage { std::string code, name; };	// "de", "Deutsch"

	// in dir, and in the user's own folder: a line there goes before the app's
	void findLanguages(const std::string& dir, const std::string& own = "");
	const std::vector<UiLanguage>& uiLanguages();	// English first, it's always there
	// the text's language from now on: one of those, or "" for the handheld's own. Gives the code it comes to
	std::string useLanguage(const std::string& code);
	std::string systemSetting(const std::string& key, const std::string& otherwise);	// one of BananaOS's own settings, as its menu reads it
	const std::string& systemLanguage();	// the code BananaOS is set to, whether there's a file for it or not
	// the one of these codes for this one: itself, or the same language of another place (pt for pt-br); "": none
	std::string nearest(const std::string& code, const std::vector<std::string>& codes);

	const char* tr(const char* english);	// (good until the language changes)
	std::string tr(const char* english, const std::string& a, const std::string& b = "");	// in place of {1} and {2}
	std::string count(long long n);	// how many watch, in short and as the language writes it: 45.9K, 45,9K, 4.6만
	constexpr const char* N_(const char* english) { return english; }	// a line for tr() later on, where it's shown
}
