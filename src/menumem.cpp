#include "menumem.h"
#include "applog.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace app
{
	static std::string word(const std::string& path)
	{
		std::ifstream f(path);
		std::string s;
		f >> s;
		return s;
	}

	bool menuMemoryKnown(const std::string& root)
	{
		const std::string os = word(root + "/etc/banana/version");
		return word(root + "/etc/banana/board") == "rgds-plus" && (os == "0.7.0" || os == "0.8.0" || os == "0.8.1");
	}

	std::vector<int> menuPids(const std::string& root)
	{
		std::vector<int> pids;
		DIR* d = opendir((root + "/proc").c_str());
		if (!d) return pids;
		while (dirent* e = readdir(d))
		{
			const int pid = atoi(e->d_name);
			char exe[64];
			if (pid < 2) continue;
			const ssize_t n = readlink((root + "/proc/" + e->d_name + "/exe").c_str(), exe, sizeof exe);
			if (n > 0 && std::string(exe, n) == "/usr/bin/banana-ui") pids.push_back(pid);
		}
		closedir(d);
		std::sort(pids.begin(), pids.end());
		return pids;
	}

	long residentKb(int pid, const std::string& root)
	{
		std::ifstream f(root + "/proc/" + std::to_string(pid) + "/status");
		for (std::string l; std::getline(f, l);)
			if (l.compare(0, 6, "VmRSS:") == 0) return atol(l.c_str() + 6);
		return -1;
	}

	void freeMenuMemory(const std::string& helper)
	{
		if (access(helper.c_str(), F_OK)) { logf("menu memory: no %s", helper.c_str()); return; }
		posix_spawn_file_actions_t quiet;
		posix_spawn_file_actions_init(&quiet);
		posix_spawn_file_actions_addopen(&quiet, 0, "/dev/null", O_RDONLY, 0);
		posix_spawn_file_actions_addopen(&quiet, 1, "/dev/null", O_WRONLY, 0);
		posix_spawn_file_actions_adddup2(&quiet, 1, 2);
		// (in a session of its own: BananaOS ends an app with all of its session, and the menu must not be left in the
		// middle of the call)
		posix_spawnattr_t apart;
		posix_spawnattr_init(&apart);
		posix_spawnattr_setflags(&apart, POSIX_SPAWN_SETSID);
		for (int menu : menuPids())
		{
			const long before = residentKb(menu);
			std::string id = std::to_string(menu), path = helper;
			char* argv[] = {&path[0], &id[0], nullptr};
			pid_t pid;
			if (const int e = posix_spawn(&pid, path.c_str(), &quiet, &apart, argv, environ)) { logf("menu memory: %s", strerror(e)); continue; }
			int status = 0;
			while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
			if (WIFEXITED(status) && WEXITSTATUS(status) == 0) logf("menu memory: %ld KB before, %ld KB after", before, residentKb(menu));
			else logf("menu memory: left alone (%d)", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
		}
		posix_spawnattr_destroy(&apart);
		posix_spawn_file_actions_destroy(&quiet);
	}
}
