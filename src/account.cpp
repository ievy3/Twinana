#include "account.h"
#include "applog.h"
#include "json.h"
#include "store.h"
#include "version.h"
#include <algorithm>
#include <fstream>
#include <unistd.h>

namespace app
{
	// who's followed (read), and writing in chat. Nothing else: no e-mail, no changing of anything
	const char* const Account::SCOPES = "user:read:follows user:write:chat";

	namespace
	{
		const std::string id() { return server("https://id.twitch.tv"); }
		const std::vector<std::string> FORM = {"Content-Type: application/x-www-form-urlencoded"};
		std::string clean(const std::string& t)	// a Client ID or a token: nothing that could end a header line
		{
			std::string o;
			for (char c : t)
				if (c > ' ' && c < 127) o += c;
			return o;
		}
	}

	void Account::load(const std::string& d)
	{
		std::lock_guard<std::mutex> g(m);
		dir = d;
		client = clean(CLIENT_ID);
		std::string l;
		std::ifstream own(dir + "/client_id.txt");
		if (std::getline(own, l) && !clean(l).empty()) client = clean(l);
		std::ifstream in(dir + "/account.conf");
		while (std::getline(in, l))
		{
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			if (k == "access") s.access = clean(v);
			else if (k == "refresh") s.refresh = clean(v);
			else if (k == "id") s.id = clean(v);
			else if (k == "login") s.login = clean(v);
			else if (k == "name") s.name = v;
		}
		if (client.empty() || s.access.empty() || s.id.empty()) s = Session();
	}

	bool Account::available() const { std::lock_guard<std::mutex> g(m); return !client.empty(); }
	bool Account::signedIn() const { std::lock_guard<std::mutex> g(m); return !s.access.empty(); }
	std::string Account::login() const { std::lock_guard<std::mutex> g(m); return s.login; }
	std::string Account::name() const { std::lock_guard<std::mutex> g(m); return s.name.empty() ? s.login : s.name; }
	std::string Account::userId() const { std::lock_guard<std::mutex> g(m); return s.id; }
	Account::Session Account::now() const { std::lock_guard<std::mutex> g(m); return s; }

	void Account::keep(const Session& n)
	{
		std::lock_guard<std::mutex> g(m);
		s = n;
		const std::string file = dir + "/account.conf";
		if (n.access.empty()) unlink(file.c_str());
		// (a refresh token works once: the new one is on the card before anything else happens)
		else if (!writeWhole(file, "access=" + n.access + "\nrefresh=" + n.refresh + "\nid=" + n.id + "\nlogin=" + n.login + "\nname=" + n.name + "\n", 0600))
			logf("account: can't be saved: the sign-in ends with the app");
	}

	Account::Code Account::begin(Http& http)
	{
		Code c;
		auto r = http.post(id() + "/oauth2/device", "client_id=" + urlEncode(client) + "&scopes=" + urlEncode(SCOPES), FORM);
		Json j = Json::parse(r.body);
		if (!r.ok())
		{
			c.error = r.status ? j["message"].str() : r.error;
			if (c.error.empty()) c.error = "HTTP " + std::to_string(r.status);
			logf("account: no code: %ld %s", r.status, c.error.c_str());
			return c;
		}
		c.device = j["device_code"].str();
		c.user = j["user_code"].str();
		c.uri = j["verification_uri"].str();
		c.interval = std::clamp((int)j["interval"].integer(), 1, 60);
		c.expires = std::clamp((int)j["expires_in"].integer(), 60, 3600);
		if (c.device.empty() || c.user.empty()) c.error = "bad answer";
		// (it becomes a QR code: only ever Twitch's own page)
		if (c.uri.compare(0, 22, "https://www.twitch.tv/") != 0 || c.uri.size() > 200) c.uri = "https://www.twitch.tv/activate";
		return c;
	}

	Account::Step Account::poll(Http& http, const std::string& device)
	{
		auto r = http.post(id() + "/oauth2/token", "client_id=" + urlEncode(client) + "&scopes=" + urlEncode(SCOPES) + "&device_code=" + urlEncode(device) +
			"&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code", FORM);
		Json j = Json::parse(r.body);
		if (!r.ok())
		{
			const std::string& why = j["message"].str();
			if (r.status == 0 || r.status >= 500 || r.status == 429 || why == "authorization_pending" || why == "slow_down") return Step::Waiting;
			logf("account: not signed in: %ld %s", r.status, why.c_str());
			return why == "invalid device code" || why == "expired_token" ? Step::Expired : Step::Failed;
		}
		Session n;
		n.access = clean(j["access_token"].str());
		n.refresh = clean(j["refresh_token"].str());
		if (n.access.empty()) return Step::Failed;
		// whose token it is. The code is used up by now, so this is tried a few times
		for (int i = 0; i < 3 && n.id.empty(); i++)
		{
			Json v = Json::parse(http.get(id() + "/oauth2/validate", {"Authorization: OAuth " + n.access}).body);
			n.id = clean(v["user_id"].str());
			n.login = clean(v["login"].str());
		}
		if (n.id.empty()) return Step::Failed;
		Json u = Json::parse(http.get(server("https://api.twitch.tv") + "/helix/users", {"Authorization: Bearer " + n.access, "Client-Id: " + client}).body);
		if (!u["data"].items.empty())
			for (char c : u["data"].items[0]["display_name"].str())
				if (c != '\n' && c != '\r') n.name += c;
		std::lock_guard<std::mutex> g(changing);
		keep(n);
		logf("account: signed in");
		return Step::Done;
	}

	bool Account::renew(Http& http, const std::string& used)
	{
		std::lock_guard<std::mutex> g(changing);
		Session n = now();
		if (n.access.empty()) return false;
		if (n.access != used) return true;	// (another thread did it while this one waited)
		if (n.refresh.empty()) { keep(Session()); return false; }
		auto r = http.post(id() + "/oauth2/token", "grant_type=refresh_token&refresh_token=" + urlEncode(n.refresh) + "&client_id=" + urlEncode(client), FORM);
		if (r.status == 400 || r.status == 401)
		{
			logf("account: the sign-in has ended (%ld)", r.status);
			keep(Session());
			return false;
		}
		Json j = Json::parse(r.body);
		if (!r.ok() || j["access_token"].str().empty()) return false;	// (no network: signed in still, for another try)
		n.access = clean(j["access_token"].str());
		if (!j["refresh_token"].str().empty()) n.refresh = clean(j["refresh_token"].str());
		keep(n);
		logf("account: token renewed");
		return true;
	}

	Account::Check Account::validate(Http& http)
	{
		for (int i = 0; i < 2; i++)
		{
			Session n = now();
			if (n.access.empty()) return Check::SignedOut;
			auto r = http.get(id() + "/oauth2/validate", {"Authorization: OAuth " + n.access});
			if (r.ok())
			{
				if (Json::parse(r.body)["client_id"].str() == client) return Check::Valid;
				std::lock_guard<std::mutex> g(changing);	// (a token of another Client ID is no use with this one)
				keep(Session());
				return Check::SignedOut;
			}
			if (r.status != 401) return Check::Unknown;
			if (!renew(http, n.access)) return signedIn() ? Check::Unknown : Check::SignedOut;
		}
		return Check::Unknown;
	}

	void Account::signOut(Http& http)
	{
		std::lock_guard<std::mutex> g(changing);
		Session n = now();
		keep(Session());	// (here at once, whether Twitch answers or not)
		if (!n.access.empty()) http.post(id() + "/oauth2/revoke", "client_id=" + urlEncode(client) + "&token=" + urlEncode(n.access), FORM);
		logf("account: signed out");
	}

	HttpResult Account::call(Http& http, const std::string& path, const std::string* json)
	{
		HttpResult r;
		for (int i = 0; i < 2; i++)
		{
			Session n = now();
			if (n.access.empty()) { r = HttpResult(); r.status = 401; return r; }
			std::vector<std::string> h = {"Authorization: Bearer " + n.access, "Client-Id: " + client};
			const std::string url = server("https://api.twitch.tv") + path;
			if (json) { h.push_back("Content-Type: application/json"); r = http.post(url, *json, h); }
			else r = http.get(url, h);
			if (r.status != 401 || !renew(http, n.access)) return r;
		}
		return r;
	}
	HttpResult Account::get(Http& http, const std::string& path) { return call(http, path, nullptr); }
	HttpResult Account::post(Http& http, const std::string& path, const std::string& json) { return call(http, path, &json); }
}
