#include "update.h"
#include "applog.h"
#include "json.h"
#include "sha256.h"
#include "store.h"
#include "version.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <chrono>
#include <mutex>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

extern char** environ;

namespace app
{
	namespace
	{
		// (it becomes part of file names: digits and dots, nothing else)
		bool plain(const std::string& v)
		{
			return !v.empty() && v.size() < 20 && isdigit((unsigned char)v[0]) && isdigit((unsigned char)v.back()) && v.find("..") == std::string::npos &&
				std::all_of(v.begin(), v.end(), [](unsigned char c) { return isdigit(c) || c == '.'; });
		}
		bool there(const std::string& p) { return access(p.c_str(), F_OK) == 0; }
		std::string firstLine(const std::string& p)
		{
			std::ifstream f(p);
			std::string s;
			std::getline(f, s);
			while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
			return s;
		}
		// a program run without a shell: its exit status, -1 where it couldn't be started
		int run(std::vector<std::string> words)
		{
			std::vector<char*> argv;
			for (auto& w : words) argv.push_back(&w[0]);
			argv.push_back(nullptr);
			posix_spawn_file_actions_t quiet;
			posix_spawn_file_actions_init(&quiet);
			posix_spawn_file_actions_addopen(&quiet, 0, "/dev/null", O_RDONLY, 0);
			posix_spawn_file_actions_addopen(&quiet, 1, "/dev/null", O_WRONLY, 0);
			posix_spawn_file_actions_adddup2(&quiet, 1, 2);
			pid_t pid;
			const int failed = posix_spawnp(&pid, argv[0], &quiet, nullptr, argv.data(), environ);
			posix_spawn_file_actions_destroy(&quiet);
			if (failed) return -1;
			int status = 0;
			while (waitpid(pid, &status, 0) < 0)
				if (errno != EINTR) return -1;
			return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
		}
	}

	bool parseRelease(const std::string& json, Release& out)
	{
		const Json j = Json::parse(json);
		Release r;
		r.version = j["tag_name"].str();
		if (!r.version.empty() && r.version[0] == 'v') r.version.erase(0, 1);
		if (!plain(r.version) || j["draft"].boolean || j["prerelease"].boolean) return false;
		for (auto& a : j["assets"].items)
		{
			if (a["name"].str() != "Twinana-" + r.version + "-aarch64.zip") continue;
			const std::string sum = a["digest"].str();
			r.url = a["browser_download_url"].str();
			r.size = a["size"].integer();
			if (sum.compare(0, 7, "sha256:") == 0) r.sha256 = sum.substr(7);
			std::string safe = "https://";
#ifdef TWINANA_TEST_HOOKS
			if (getenv("TWINANA_TEST_API")) safe = "http://127.0.0.1:";
#endif
			if (r.url.compare(0, safe.size(), safe) != 0 || r.size <= 0 || r.size > 300 << 20 || r.sha256.size() != 64) return false;
			out = r;
			return true;
		}
		return false;
	}

	int compareVersions(const std::string& a, const std::string& b)
	{
		const char *p = a.c_str(), *q = b.c_str();
		while (*p || *q)
		{
			char *pe, *qe;
			const long x = strtol(p, &pe, 10), y = strtol(q, &qe, 10);
			if (x != y) return x < y ? -1 : 1;
			p = *pe ? pe + 1 : pe;
			q = *qe ? qe + 1 : qe;
		}
		return 0;
	}

	std::string appFolder(const std::string& programDir)
	{
		std::string d = programDir;
		while (!d.empty() && d.back() == '/') d.pop_back();
		const std::string end = "/bin";
		if (d.size() <= end.size() || d.compare(d.size() - end.size(), end.size(), end)) return "";
		d.resize(d.size() - end.size());
		// (the script that starts it must be one that puts an update in place)
		std::ifstream f(d + "/launch.sh");
		const std::string script{std::istreambuf_iterator<char>(f), {}};
		return script.find("/.update/ready") != std::string::npos && !firstLine(d + "/VERSION").empty() && access(d.c_str(), W_OK) == 0 ? d : "";
	}

	static std::mutex files;	// (.update is one thread's at a time)
	static std::string waiting(const std::string& folder) { return folder + "/.update"; }

	bool updateReady(const std::string& folder)
	{
		const std::string u = waiting(folder);
		return !folder.empty() && !firstLine(u + "/ready").empty() && !firstLine(u + "/Twinana/VERSION").empty() && there(u + "/Twinana/put.sh");
	}

	void tidyUpdate(const std::string& folder)
	{
		std::lock_guard<std::mutex> own(files);
		if (!folder.empty() && there(waiting(folder)) && !updateReady(folder)) run({"rm", "-rf", waiting(folder)});
	}

	std::string look(Http& http, Release& out)
	{
		HttpResult r = http.get(server("https://api.github.com") + "/repos/" + REPOSITORY + "/releases/latest", {"Accept: application/vnd.github+json"});
		if (!r.status) return r.error;
		if (r.status == 404) return "none";
		if (!r.ok()) return "GitHub: " + std::to_string(r.status);
		return parseRelease(r.body, out) ? "" : "none";
	}

	std::string fetch(Http& http, const std::string& folder, const Release& r, std::atomic<int>& percent)
	{
		std::lock_guard<std::mutex> own(files);
		const std::string in = waiting(folder), zip = in + "/update.zip";
		auto clean = [&] { unlink((in + "/ready").c_str()); run({"rm", "-rf", in}); };
		auto fail = [&](const std::string& why) { clean(); logf("update: %s", why.c_str()); return why; };
		percent = 0;
		clean();
		struct statvfs fs;
		// (the zip, and what's in it: about twice that)
		if (statvfs(folder.c_str(), &fs) == 0 && (long long)fs.f_bavail * (long long)fs.f_frsize < r.size * 4) return fail("space");
		if (mkdir(in.c_str(), 0755)) return fail("space");

		Sha256 sum;
		long long got = 0;
		{
			std::ofstream f(zip, std::ios::binary);
			bool whole = f.good();
			HttpResult h;
			// (the handheld's Wi-Fi naps: a transfer that stops is taken up where it was, until several in a row bring nothing)
			for (int tries = 0; tries < 6 && whole && !http.stopped(); tries++)
			{
				const long long had = got;
				if (tries) std::this_thread::sleep_for(std::chrono::seconds(tries < 3 ? 1 : 3));
				h = http.download(r.url, got, [&](const char* p, size_t n) {
					got += (long long)n;
					if (got > r.size || !f.write(p, (std::streamsize)n)) { whole = false; return false; }
					sum.add(p, n);
					percent = (int)(got * 100 / r.size);
					return true;
				});
				if (h.ok()) break;
				if (whole) logf("update: at %lld of %lld: %s", got, r.size, h.error.c_str());
				if (got > had) tries = 0;
			}
			f.close();
			if (!whole) return fail(got > r.size ? "damaged" : "space");
			if (!h.ok()) return fail(h.error.empty() ? "damaged" : h.error);	// (416, the file has shrunk: curl gives no error)
			if (!f) return fail("space");
		}
		if (got != r.size || sum.hex() != r.sha256) return fail("damaged");
		// BananaOS's unzip, or its Python
		if (run({"unzip", "-q", "-o", zip, "-d", in}) != 0 && run({"python3", "-I", "-m", "zipfile", "-e", zip, in}) != 0) return fail("unpack");
		for (const char* f : {"/Twinana/bin/twinana", "/Twinana/launch.sh", "/Twinana/run.sh", "/Twinana/put.sh"})
			if (!there(in + f)) return fail("unpack");
		if (firstLine(in + "/Twinana/VERSION") != r.version) return fail("damaged");
		unlink(zip.c_str());
		sync();	// (all of it is on the card before the file that says so)
		// which version it's to follow: one put on the card by hand meanwhile isn't replaced by it
		if (!writeWhole(in + "/ready", std::string(VERSION) + "\n")) return fail("space");
		sync();
		logf("update: %s is ready for the next start", r.version.c_str());
		return "";
	}
}
