#pragma once
#include "http.h"
#include <mutex>
#include <string>

namespace app
{
	// The user's own sign-in, by Twitch's documented Device Code flow: the handheld shows a code, the user enters it on
	// twitch.tv on a phone, and no password ever comes near this app. What it may do is what SCOPES says and no more.
	// Blocking calls, for worker threads (any number of them: a token is refreshed by one, the others wait for it).
	class Account
	{
	public:
		static const char* const SCOPES;
		void load(const std::string& dir);
		bool available() const;	// this build (or client_id.txt in the state folder) has a Client ID to sign in with
		bool signedIn() const;
		std::string name() const, login() const, userId() const;

		struct Code { std::string device, user, uri, error; int interval = 5, expires = 0; };
		Code begin(Http& http);
		enum class Step { Waiting, Done, Expired, Failed };
		Step poll(Http& http, const std::string& device);	// asked every Code::interval seconds
		// Twitch's rule for every app with a sign-in: checked at the start and once an hour
		enum class Check { Valid, SignedOut, Unknown };	// Unknown: no answer, so nothing changes
		Check validate(Http& http);
		void signOut(Http& http);

		// the documented API (path: "/helix/..."), as the user. 401 with nobody signed in
		HttpResult get(Http& http, const std::string& path);
		HttpResult post(Http& http, const std::string& path, const std::string& json);

	private:
		struct Session { std::string access, refresh, id, login, name; };
		HttpResult call(Http& http, const std::string& path, const std::string* json);
		bool renew(Http& http, const std::string& used);	// false: the token that failed is still the one there is
		void keep(const Session& n);
		Session now() const;
		mutable std::mutex m;	// guards the fields
		std::mutex changing;	// held through a refresh or a sign-out, network and all
		std::string client, dir;
		Session s;
	};
}
