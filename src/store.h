#pragma once
#include <string>
#include <vector>

namespace app
{
	// What the app remembers, in plain text in its state folder (kept through updates): settings.conf, favorites.txt, recent.txt.
	struct Settings
	{
		std::string quality = "auto";	// auto, 720, 480, 360, 160, audio, 1080
		std::string language;	// the streams' language: "" all, "KO", "JA", "EN"...
		std::string text;	// the app's own language (lang.h): "de", "ko"...; "": the handheld's
		bool light = false;	// the colours: light or dark
		std::string keyboard, keyboard2;	// the typing language in use, and the one X changes to; "": the app's
		bool alerts = true;	// say it when a favourite goes live
		int chatSize = 17;
		bool emotes = true, moreEmotes = true;	// in the chat, as pictures: Twitch's, and those of 7TV, BTTV and FFZ
		int menuVolume = -1;	// of the menu's own sounds, in percent; -1: never set, so on or off as BananaOS's are
		bool updates = true;	// look for a new version at the start
		bool menuMemory = true;	// have BananaOS's home menu give back memory it no longer uses (menumem.h)
		bool fillScreen = false;
	};
	class Store
	{
	public:
		void load(const std::string& dir);
		void save() const;
		Settings set;
		std::vector<std::string> favorites;	// logins, the latest added first
		bool favorite(const std::string& login) const;
		void toggle(const std::string& login);	// saves
		std::vector<std::string> recent;	// logins watched, the latest first
		void watched(const std::string& login);	// saves
		void forgetWatched();

	private:
		std::string dir;
	};
	bool writeWhole(const std::string& path, const std::string& text, int mode = 0644);	// the old file or the new one, never half
}
