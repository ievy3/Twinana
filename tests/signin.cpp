// The sign-in against tests/mock_twitch.py: TWINANA_TEST_API=http://127.0.0.1:<port> signin <empty folder>
#include "account.h"
#include "helix.h"
#include "json.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sys/stat.h>
#include <thread>

using namespace app;
static int failed = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

int main(int argc, char** argv)
{
	if (argc < 2 || !getenv("TWINANA_TEST_API")) return 2;
	httpInit();
	const std::string dir = argv[1], file = dir + "/account.conf", api = getenv("TWINANA_TEST_API");
	Http h;
	auto state = [&] { return Json::parse(h.get(api + "/test/state").body); };

	std::ofstream(dir + "/client_id.txt") << "wrongclient\n";
	{ Account a; a.load(dir); CHECK(a.available() && !a.signedIn()); CHECK(a.begin(h).error == "invalid client"); }
	std::ofstream(dir + "/client_id.txt") << " testclient\r\n";
	Account a;
	a.load(dir);
	CHECK(a.get(h, "/helix/users").status == 401);	// nobody signed in: not even asked

	auto c = a.begin(h);
	CHECK(c.error.empty() && c.user == "ABCDEFGH" && c.interval == 1 && c.uri == "https://www.twitch.tv/activate?public=true&device-code=ABCDEFGH");
	CHECK(a.poll(h, c.device) == Account::Step::Waiting && a.poll(h, c.device) == Account::Step::Waiting && !a.signedIn());
	CHECK(a.poll(h, c.device) == Account::Step::Done && a.signedIn() && a.name() == "바나나유저" && a.userId() == "42");
	CHECK(a.poll(h, c.device) == Account::Step::Expired && a.signedIn());	// a code works once; the sign-in stays
	CHECK(a.poll(h, "nonsense") == Account::Step::Expired);
	struct stat st = {};
	CHECK(stat(file.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);

	Helix x(h, a);
	auto f = x.followed();
	CHECK(f.error.empty() && f.items.size() == 12 && f.items[0].login == "mock_900" && f.items[0].id == "1900" && f.items[0].live);
	// every page once, in order, with what moved between pages left out
	std::vector<Stream> all;
	std::string next;
	int pages = 0;
	do { auto p = x.streams("KO", "7", next); CHECK(p.error.empty()); append(all, p.items); next = p.next; pages++; } while (!next.empty() && pages < 9);
	CHECK(pages == 3 && all.size() == 130 && all[0].title == "한국 방송 1" && all[129].login == "mock_130");
	auto g = x.categories("");
	CHECK(g.items.size() == 100 && g.next == "100" && g.items[0].art.find("144x192") != std::string::npos);
	auto s = x.search("한글 이름");
	CHECK(s.items.size() == 6 && s.items[0].live && s.items[0].name == "한글 이름 1");
	CHECK(x.say("12826", "안녕하세요 \"따옴표\" \\ 🍌") == "" && x.say("12826", "안녕하세요 \"따옴표\" \\ 🍌") == "msg_duplicate");
	auto said = state()["said"].items;
	CHECK(said.size() == 1 && said[0]["message"].str() == "안녕하세요 \"따옴표\" \\ 🍌" && said[0]["broadcaster_id"].str() == "12826");

	// the token ends while eight threads use it: renewed once, by one of them, and every call goes through
	h.get(api + "/test/expire");
	std::atomic<int> good{0};
	std::vector<std::thread> t;
	for (int i = 0; i < 8; i++)
		t.emplace_back([&] { Http own; if (Helix(own, a).followed().items.size() == 12) good++; });
	for (auto& i : t) i.join();
	CHECK(good == 8 && state()["renewals"].integer() == 1 && state()["reused"].integer() == 0);
	CHECK(a.validate(h) == Account::Check::Valid);
	h.get(api + "/test/expire");
	CHECK(a.validate(h) == Account::Check::Valid && state()["renewals"].integer() == 2);

	{ Account b; b.load(dir); CHECK(b.signedIn() && b.name() == "바나나유저" && b.validate(h) == Account::Check::Valid); }	// the next start
	// no network: still signed in
	setenv("TWINANA_TEST_API", "http://127.0.0.1:9", 1);
	CHECK(a.validate(h) == Account::Check::Unknown && a.signedIn() && !x.followed().error.empty() && a.signedIn());
	setenv("TWINANA_TEST_API", api.c_str(), 1);
	// the user disconnected the app on Twitch's page
	h.get(api + "/test/disconnect");
	CHECK(a.validate(h) == Account::Check::SignedOut && !a.signedIn() && stat(file.c_str(), &st) != 0);
	CHECK(x.say("1", "x") == "signed_out");

	c = a.begin(h);
	while (a.poll(h, c.device) == Account::Step::Waiting) {}
	CHECK(a.signedIn());
	a.signOut(h);
	CHECK(!a.signedIn() && stat(file.c_str(), &st) != 0 && state()["revoked"].integer() == 1 && state()["access"].items.empty());
	CHECK(state()["bad"].items.empty());
	printf("sign-in: %d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
