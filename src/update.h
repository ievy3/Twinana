#pragma once
#include "http.h"
#include <atomic>
#include <string>

namespace app
{
	// New versions of the app itself, from its releases on GitHub (version.h's REPOSITORY), on the Apps shelf as on the
	// Ports shelf. The Store reads the app's version from its VERSION file, so it sees one the app has updated itself to.
	//   look() asks for the latest, fetch() downloads it, checks it against GitHub's SHA-256 of it and unpacks it into
	//   .update in the app's folder (which goes with the folder when the Store removes or replaces it); at the next start
	//   launch.sh has it put in place (packaging/put.sh). Until then nothing of the installed app has changed. Both block:
	//   for a worker thread.
	struct Release
	{
		std::string version, url, sha256;	// version: "0.5.1"
		long long size = 0;
	};
	bool parseRelease(const std::string& json, Release& out);	// false: no release with this app's zip in it
	int compareVersions(const std::string& a, const std::string& b);	// "0.10.0" after "0.9.2"; < 0, 0, > 0

	// the folder of the app, for its program's folder ("/data/store/apps/twinana/bin/"); "": not laid out as the bundle is, or it can't be written
	std::string appFolder(const std::string& programDir);
	void tidyUpdate(const std::string& folder);	// what a download cut short has left
	bool updateReady(const std::string& folder);	// one is waiting for the next start

	std::string look(Http& http, Release& out);	// "" or an error's word: "none" where nothing has been released
	std::string fetch(Http& http, const std::string& folder, const Release& r, std::atomic<int>& percent);	// "" or "space", "damaged", "unpack", a network error
}
