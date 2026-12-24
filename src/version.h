#pragma once

namespace app
{
	// Written into the build folder by the Makefile (version.cpp): the commit lives in that one file, so a new
	// commit recompiles one file, not every file that a -D define would have reached.
	extern const char* const VERSION;
	extern const char* const COMMIT;
	// this app's own Client ID at Twitch, from the file CLIENT_ID (public by design, not a secret). Empty: no sign-in
	extern const char* const CLIENT_ID;
	extern const char* const REPOSITORY;	// where its releases are on GitHub, "user/name": from the file REPOSITORY
	extern const char* const AUTHOR;	// who made it, for the credits: from the file AUTHOR
}
