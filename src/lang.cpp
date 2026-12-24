#include "lang.h"
#include "applog.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <unordered_map>

namespace app
{
	namespace
	{
		std::string folders[2], system;	// the app's, the user's own
		bool asked = false;	// for the system's
		std::vector<UiLanguage> all = {{"en", "English"}};
		std::unordered_map<std::string, std::string> lines;
		std::string point = ".", myriad;	// how numbers are written; 10000's sign, where numbers are counted by it

		std::string trim(const std::string& s)
		{
			const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
			return a == std::string::npos ? "" : s.substr(a, b - a + 1);
		}
		// (an editor on a PC may have ended the lines with \r, and begun the file with its mark)
		bool nextLine(std::istream& f, std::string& l)
		{
			if (!std::getline(f, l)) return false;
			if (!l.empty() && l.back() == '\r') l.pop_back();
			if (l.compare(0, 3, "\xEF\xBB\xBF") == 0) l.erase(0, 3);
			return true;
		}
		// "#: key = value" in a language's file
		void header(const std::string& line, const std::string& key, std::string& value)
		{
			const std::string start = "#: " + key + " = ";
			if (line.compare(0, start.size(), start) == 0) value = trim(line.substr(start.size()));
		}
		// a key of BananaOS's settings, as its menu reads them: "key = value", the last one counts, quotes don't
		void read(const std::string& path, const std::string& key, std::string& value)
		{
			std::ifstream f(path);
			for (std::string l; std::getline(f, l);)
			{
				const size_t eq = l.find('=');
				if (l[0] == '#' || eq == std::string::npos || trim(l.substr(0, eq)) != key) continue;
				value = trim(l.substr(eq + 1));
				if (value.size() >= 2 && (value[0] == '"' || value[0] == '\'') && value.back() == value[0]) value = value.substr(1, value.size() - 2);
			}
		}
	}

	void findLanguages(const std::string& dir, const std::string& own)
	{
		folders[0] = dir;
		folders[1] = own;
		all.resize(1);
		for (auto& folder : folders)
		{
			DIR* d = folder.empty() ? nullptr : opendir(folder.c_str());
			if (!d) continue;
			while (dirent* e = readdir(d))
			{
				const std::string n = e->d_name;
				if (n[0] == '.' || n.size() < 5 || n.compare(n.size() - 4, 4, ".tsv") || n == "en.tsv") continue;	// (the code has the English)
				UiLanguage l = {n.substr(0, n.size() - 4), n.substr(0, n.size() - 4)};
				std::ifstream f(folder + "/" + n);
				for (std::string s; nextLine(f, s) && (s.empty() || s[0] == '#');) header(s, "language", l.name);
				auto it = std::find_if(all.begin(), all.end(), [&](const UiLanguage& a) { return a.code == l.code; });
				if (it == all.end()) all.push_back(l);
				else if (l.name != l.code) it->name = l.name;
			}
			closedir(d);
		}
		std::sort(all.begin() + 1, all.end(), [](const UiLanguage& a, const UiLanguage& b) { return a.code < b.code; });
	}
	const std::vector<UiLanguage>& uiLanguages() { return all; }

	std::string systemSetting(const std::string& key, const std::string& otherwise)
	{
		std::string value = otherwise, card = "/data/banana/settings.conf";
#ifdef TWINANA_TEST_HOOKS
		if (const char* e = getenv("TWINANA_TEST_SYSTEM")) card = e;
#endif
		// (the card's own settings over the image's)
		read("/etc/banana/settings.conf", key, value);
		read(card, key, value);
		return value;
	}

	const std::string& systemLanguage()
	{
		if (!asked) system = systemSetting("language", "en");
		asked = true;
		return system;
	}

	std::string nearest(const std::string& code, const std::vector<std::string>& codes)
	{
		auto place = [](const std::string& c) { return c.substr(0, c.find_first_of("-_")); };
		for (auto& c : codes)
			if (c == code) return c;
		for (auto& c : codes)
			if (!code.empty() && place(c) == place(code)) return c;
		return "";
	}

	std::string useLanguage(const std::string& code)
	{
		std::vector<std::string> codes;
		for (auto& l : all) codes.push_back(l.code);
		std::string to = nearest(code.empty() ? systemLanguage() : code, codes);
		if (to.empty()) to = "en";
		lines.clear();
		point = ".";
		myriad.clear();
		if (to == "en") return to;
		for (auto& folder : folders)
		{
			if (folder.empty()) continue;
			std::ifstream f(folder + "/" + to + ".tsv");
			for (std::string l; nextLine(f, l);)
			{
				header(l, "decimal", point);
				header(l, "ten thousands", myriad);
				const size_t tab = l.find('\t');
				if (l.empty() || l[0] == '#' || tab == std::string::npos || tab + 1 == l.size()) continue;
				lines[l.substr(0, tab)] = l.substr(tab + 1);
			}
		}
		logf("language: %s, %d lines", to.c_str(), (int)lines.size());
		return to;
	}

	std::string count(long long n)
	{
		if (n < (myriad.empty() ? 1000 : 10000)) return std::to_string(n);
		// (999,950 on is 1.0M, not 1000.0K)
		const bool millions = myriad.empty() && n >= 999950;
		char b[48];
		snprintf(b, sizeof b, "%.1f", n / (!myriad.empty() ? 10000.0 : millions ? 1000000.0 : 1000.0));
		std::string s = b;
		if (s[s.size() - 2] == '.') s.replace(s.size() - 2, 1, point);
		return s + (!myriad.empty() ? myriad.c_str() : millions ? "M" : "K");
	}

	const char* tr(const char* english)
	{
		auto it = lines.find(english);
		return it == lines.end() ? english : it->second.c_str();
	}
	std::string tr(const char* english, const std::string& a, const std::string& b)
	{
		std::string out;
		for (const char* s = tr(english); *s; s++)
		{
			if (s[0] == '{' && (s[1] == '1' || s[1] == '2') && s[2] == '}') { out += s[1] == '1' ? a : b; s += 2; }
			else out += *s;
		}
		return out;
	}
}
