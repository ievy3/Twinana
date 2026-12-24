#include "store.h"
#include "twitch.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <unistd.h>

namespace app
{
	bool writeWhole(const std::string& path, const std::string& text, int mode)
	{
		std::string tmp = path + ".new";
		int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
		if (fd < 0) return false;
		size_t done = 0;
		while (done < text.size())
		{
			ssize_t n = write(fd, text.data() + done, text.size() - done);
			if (n <= 0) break;
			done += n;
		}
		bool ok = done == text.size() && fsync(fd) == 0;
		close(fd);
		if (ok) ok = rename(tmp.c_str(), path.c_str()) == 0;
		if (!ok) unlink(tmp.c_str());
		return ok;
	}

	void Store::load(const std::string& d)
	{
		dir = d;
		std::ifstream in(dir + "/settings.conf");
		std::string l;
		bool spoken = false;
		while (std::getline(in, l))
		{
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			if (k == "quality") set.quality = v;
			else if (k == "language") set.language = v;
			else if (k == "text") { set.text = v; spoken = true; }
			else if (k == "theme") set.light = v == "light";
			else if (k == "keyboard") set.keyboard = v;
			else if (k == "keyboard2") set.keyboard2 = v;
			else if (k == "alerts") set.alerts = v != "0";
			else if (k == "chat_size") set.chatSize = std::clamp(atoi(v.c_str()), 13, 26);
			else if (k == "emotes") set.emotes = v != "0";
			else if (k == "more_emotes") set.moreEmotes = v != "0";
			else if (k == "menu_volume") set.menuVolume = v.empty() ? -1 : std::clamp(atoi(v.c_str()), -1, 100);
			else if (k == "updates") set.updates = v != "0";
			else if (k == "menu_memory") set.menuMemory = v != "0";
			else if (k == "fill") set.fillScreen = v == "1";
		}
		// (0.3.0, which had no text in other languages, wrote that before a keyboard was picked)
		if (!spoken && set.keyboard == "en" && set.keyboard2.empty()) set.keyboard.clear();
		std::ifstream fav(dir + "/favorites.txt");
		while (std::getline(fav, l))
			if (validLogin(l) && !favorite(l)) favorites.push_back(l);
		std::ifstream seen(dir + "/recent.txt");
		while (std::getline(seen, l) && recent.size() < 20)
			if (validLogin(l)) recent.push_back(l);
	}

	void Store::save() const
	{
		writeWhole(dir + "/settings.conf", "quality=" + set.quality + "\nlanguage=" + set.language + "\ntext=" + set.text + "\ntheme=" + (set.light ? "light" : "dark") + "\nkeyboard=" + set.keyboard + "\nkeyboard2=" + set.keyboard2 +
			"\nalerts=" + (set.alerts ? "1" : "0") + "\nchat_size=" +
			std::to_string(set.chatSize) + "\nemotes=" + (set.emotes ? "1" : "0") + "\nmore_emotes=" + (set.moreEmotes ? "1" : "0") +
			"\nmenu_volume=" + std::to_string(set.menuVolume) + "\nupdates=" + (set.updates ? "1" : "0") + "\nmenu_memory=" + (set.menuMemory ? "1" : "0") + "\nfill=" + (set.fillScreen ? "1" : "0") + "\n");
	}

	bool Store::favorite(const std::string& login) const { return std::find(favorites.begin(), favorites.end(), login) != favorites.end(); }

	void Store::toggle(const std::string& login)
	{
		auto it = std::find(favorites.begin(), favorites.end(), login);
		if (it != favorites.end()) favorites.erase(it);
		else favorites.insert(favorites.begin(), login);
		std::string t;
		for (auto& f : favorites) t += f + "\n";
		writeWhole(dir + "/favorites.txt", t);
	}

	void Store::watched(const std::string& login)
	{
		if (!recent.empty() && recent[0] == login) return;
		recent.erase(std::remove(recent.begin(), recent.end(), login), recent.end());
		recent.insert(recent.begin(), login);
		if (recent.size() > 20) recent.resize(20);
		std::string t;
		for (auto& r : recent) t += r + "\n";
		writeWhole(dir + "/recent.txt", t);
	}
	void Store::forgetWatched()
	{
		recent.clear();
		unlink((dir + "/recent.txt").c_str());
	}
}
