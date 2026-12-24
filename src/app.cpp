#include "app.h"
#include "applog.h"
#include "lang.h"
#include "menumem.h"
#include "../third_party/qrcodegen/qrcodegen.hpp"
#include "theme.h"
#include "version.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace app
{
	namespace
	{
		const SDL_Color &BG = theme.bg, &BAR = theme.bar, &CARD = theme.card, &FOCUS = theme.focus, &ACCENT = theme.accent, &INK = theme.ink,
			&DIM = theme.dim, &FAINT = theme.faint, &LILAC = theme.lilac;
		// on a picture or a strong colour: the same in both themes
		const SDL_Color WHITE = {240, 240, 245, 255}, GREY = {165, 165, 182, 255}, GOLD = {250, 204, 60, 255}, RED = {232, 58, 72, 255},
			BLACK = {0, 0, 0, 255}, SHADE = {0, 0, 0, 170};
		constexpr int HEAD = 44, FOOT = 30, ROW = 84;
		constexpr int BODY = H - HEAD - FOOT;	// a page's height between the tabs and the hints
		constexpr int COLS = 5, CELL_W = 124, CELL_H = 196;
		constexpr int KEYS_Y = 243, KEYS_ROW = 41;	// the search's keyboard
		constexpr int SETTING_H = 36;
		constexpr int RECENT_H = 26;	// the line over the channels watched lately

		struct Language { const char* code; const char* name; };
		const Language LANGUAGES[] = {{"", N_("All")}, {"KO", N_("Korean")}, {"JA", N_("Japanese")}, {"EN", N_("English")},
			{"ZH", N_("Chinese")}, {"ES", N_("Spanish")}, {"FR", N_("French")}, {"DE", N_("German")},
			{"RU", N_("Russian")}, {"PT", N_("Portuguese")}, {"IT", N_("Italian")}, {"FI", N_("Finnish")}};
		constexpr int LANGUAGE_COUNT = sizeof LANGUAGES / sizeof *LANGUAGES;
		int languageIndex(const std::string& code)
		{
			for (int i = 0; i < LANGUAGE_COUNT; i++)
				if (code == LANGUAGES[i].code) return i;
			return 0;
		}
		std::string languageName(const std::string& code) { return tr(LANGUAGES[languageIndex(code)].name); }

		const char* const QUALITIES[] = {"auto", "1080", "720", "480", "360", "160", "audio"};
		std::string qualityName(const std::string& q)
		{
			if (q == "auto") return tr("Auto");
			if (q == "audio" || q == "audio_only") return tr("Sound only");
			return q.find('p') == std::string::npos ? q + "p" : q;
		}

		std::string viewers(long long n) { return n == 1 ? tr("1 viewer") : tr("{1} viewers", count(n)); }
		// how many watch, and for how long it has been on
		std::string about(const Stream& s)
		{
			const std::string up = upFor(s.started, time(nullptr));
			return viewers(s.viewers) + (up.empty() ? "" : "  ·  " + up);
		}
		// the typing mark: on the left of a text that ends in Arabic (the mark after it says the line goes on that way)
		std::string marked(const std::string& s)
		{
			return s + (Fonts::endsRightToLeft(s) ? "_\u200F" : "_");
		}

		// why a message isn't in the chat
		std::string explainSay(const std::string& e)
		{
			struct { const char *code, *text; } const WHY[] = {
				{"msg_duplicate", N_("The same message was just sent")},
				{"slow_mode", N_("Slow mode: wait a moment")},
				{"too_fast", N_("Too fast: wait a moment")},
				{"followers_only_mode", N_("Followers only")},
				{"subs_only_mode", N_("Subscribers only")},
				{"emote_only_mode", N_("Emotes only")},
				{"unique_mode", N_("Only messages nobody sent yet")},
				{"verified_phone_number", N_("Needs a verified phone number")},
				{"verified_account", N_("Needs a verified account")},
				{"user_banned", N_("You're banned here")},
				{"user_timed_out", N_("You're timed out here")},
				{"automod_held", N_("Held for review")},
				{"signed_out", N_("Signed out")}};
			for (auto& w : WHY)
				if (e == w.code) return tr(w.text);
			logf("chat: not sent: %s", e.c_str());
			return tr("Not sent");
		}
		std::string trim(std::string s)
		{
			while (!s.empty() && s.back() == ' ') s.pop_back();
			size_t i = s.find_first_not_of(' ');
			return i == std::string::npos ? "" : s.substr(i);
		}
		std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
	}

	std::string explain(const std::string& e)
	{
		if (e == "offline") return tr("This channel is offline");
		if (e == "forbidden") return tr("This stream is restricted here");
		if (e.find("integrity") != std::string::npos) return tr("Twitch refused this request");
		if (e.find("resolve") != std::string::npos || e.find("connect") != std::string::npos) return tr("No internet connection");
		return tr("Couldn't load");
	}

	App::App(Panel& t, Panel& b, Jobs& j, Jobs& js, Player& p, Chat& c, BottomPanel& l, Uint32 ev)
		: top(t), bottom(b), jobs(j), aside(js), player(p), chat(c), light(l), evChat(ev) {}

	void App::trimMenu()
	{
		if (store.set.menuMemory && menuKnown) aside.run([path = helper](Http&) -> Jobs::Done { freeMenuMemory(path); return nullptr; });
	}

	void App::start(const std::string& dir, const std::string& programDir)
	{
		store.load(dir);
		helper = programDir + "menutrim";
#ifdef TWINANA_TEST_HOOKS
		if (const char* e = getenv("TWINANA_TEST_LIGHT")) { brightness.sysDir = e; brightness.store = std::string(e) + "/kept"; keys.path = std::string(e) + "/osd"; }
#endif
		menuKnown = menuMemoryKnown();
		trimMenu();
		folder = appFolder(programDir);
		if (!folder.empty())
		{
			update = updateReady(folder) ? Update::Ready : Update::Idle;
			if (update == Update::Idle && store.set.updates) updateAt = SDL_GetTicks() + 6000;
			jobs.run([to = folder](Http&) -> Jobs::Done { tidyUpdate(to); return nullptr; });
		}
		if (menuVolume() > 0) player.openAudio();
		speak();
		setTheme(store.set.light);
		battery = Battery::read();
		batteryAt = lastTick = SDL_GetTicks();
		account->load(dir);
		in = account->signedIn();
		view.me = account->login();
		view.shown = account->name();
		useKeyboards();
		say.most = 500;
		// someone with favorites wants to know who's on
		tab = store.favorites.empty() && !in ? LIVE : FAVORITES;
		refreshTab(true);
	}

	// the text in the language chosen, the characters as that country draws them, and its keyboard till another is picked
	void App::speak()
	{
		textCode = useLanguage(store.set.text);
		for (Panel* p : {&top, &bottom}) p->shapesFor(textCode);
		useKeyboards();
		refresh();
	}

	// ---- loading -----------------------------------------------------------------------------------------------------

	void App::fill(List& l, int asked, Page<Stream> p)
	{
		if (asked != l.asked) return;	// (another was asked for meanwhile)
		refresh();
		l.at = SDL_GetTicks();
		l.error = p.error;
		l.next = p.next;
		l.more = false;
		if (!p.error.empty()) { l.load = FAILED; logf("list: %s", p.error.c_str()); return; }
		// the one chosen stays chosen, wherever it is now
		std::string login = l.sel < (int)l.items.size() ? l.items[l.sel].login : "";
		const bool first = l.load != READY && l.items.empty();
		l.items = std::move(p.items);
		l.load = READY;
		int at = first ? 0 : l.sel;
		for (size_t i = 0; i < l.items.size(); i++)
			if (l.items[i].login == login) at = (int)i;
		l.sel = 0;
		moveTo(l, std::clamp(at, 0, std::max(0, (int)l.items.size() - 1)));
	}

	void App::loadLive()
	{
		live.load = LOADING;
		int n = ++live.asked;
		std::string lang = store.set.language;
		jobs.run([=, signedIn = in, acc = account](Http& h) -> Jobs::Done {
			Page<Stream> p;
			if (signedIn) p = Helix(h, *acc).streams(lang, "", "");
			if (!signedIn || !p.error.empty()) p = Twitch(h).top(lang);
			return [=] { fill(live, n, p); };
		});
		refresh();
	}

	void App::loadCategories()
	{
		catLoad = LOADING;
		jobs.run([=](Http& h) -> Jobs::Done {
			auto p = Twitch(h).categories();
			return [=] {
				catAt = SDL_GetTicks();
				catError = p.error;
				catLoad = p.error.empty() ? READY : FAILED;
				catNext.clear();
				catMore = NOT_YET;
				if (p.error.empty()) { categories = p.items; catSel = std::clamp(catSel, 0, std::max(0, (int)categories.size() - 1)); }
				refresh();
			};
		});
		refresh();
	}

	void App::openCategory(const Category& c)
	{
		category = c;
		if (!categoryOpen) inCategory = List::anew(inCategory.asked, NOT_YET);
		categoryOpen = true;
		inCategory.load = LOADING;
		int n = ++inCategory.asked;
		std::string lang = store.set.language, name = category.name, id = category.id;
		jobs.run([=, signedIn = in && !id.empty(), acc = account](Http& h) -> Jobs::Done {
			Page<Stream> p;
			if (signedIn) p = Helix(h, *acc).streams(lang, id, "");
			if (!signedIn || !p.error.empty()) p = Twitch(h).inCategory(name, lang);
			return [=] { fill(inCategory, n, p); };
		});
		refresh();
	}

	void App::loadMore()
	{
		if (!in || watching) return;
		if (tab == CATEGORIES && !categoryOpen)
		{
			const int rows = ((int)categories.size() + COLS - 1) / COLS;
			if (catLoad != READY || catMore == LOADING || (catMore == READY && catNext.empty()) || categories.size() >= 500) return;
			if (catSel / COLS + 3 < rows && catScroll + 2 * BODY < rows * CELL_H) return;
			catMore = LOADING;
			jobs.run([=, after = catNext, acc = account](Http& h) -> Jobs::Done {
				auto p = Helix(h, *acc).categories(after);
				return [=] {
					if (catMore != LOADING) return;	// (the list was fetched anew meanwhile)
					catMore = READY;
					catNext = p.next;
					append(categories, p.items);
					refresh();
				};
			});
			return;
		}
		List* l = tab == LIVE ? &live : tab == CATEGORIES ? &inCategory : nullptr;
		if (!l || l->load != READY || l->more || l->next.empty() || l->items.size() >= 500) return;
		if (l->sel + 8 < (int)l->items.size() && l->scroll + 2 * BODY < l->items.size() * ROW) return;
		l->more = true;
		std::string lang = store.set.language, id = tab == CATEGORIES ? category.id : "";
		jobs.run([=, n = l->asked, after = l->next, acc = account](Http& h) -> Jobs::Done {
			auto p = Helix(h, *acc).streams(lang, id, after);
			return [=] {
				if (n != l->asked) return;
				l->more = false;
				l->next = p.items.empty() || p.next == after ? "" : p.next;
				append(l->items, p.items);
				refresh();
			};
		});
	}

	void App::loadFavorites()
	{
		int n = ++favorites.asked;
		if (store.favorites.empty() && !in) { favorites.items.clear(); favorites.load = READY; favorites.at = SDL_GetTicks(); refresh(); return; }
		favorites.load = LOADING;
		auto logins = store.favorites;
		jobs.run([=, signedIn = in, acc = account](Http& h) -> Jobs::Done {
			// signed in: everyone followed who's live, and the favorites kept here
			Page<Stream> p;
			if (signedIn) p = Helix(h, *acc).followed();
			std::vector<std::string> missing;
			for (auto& l : logins)
				if (std::none_of(p.items.begin(), p.items.end(), [&](const Stream& s) { return s.login == l; })) missing.push_back(l);
			if (!missing.empty())
			{
				auto q = Twitch(h).channels(missing);
				append(p.items, q.items);
				if (!q.error.empty()) p.error = q.error;
			}
			if (!p.items.empty()) p.error.clear();
			// who's live first, the most watched first; the rest in the order they were added
			auto place = [&](const std::string& l) { return std::find(logins.begin(), logins.end(), l) - logins.begin(); };
			std::sort(p.items.begin(), p.items.end(), [&](const Stream& a, const Stream& b) {
				if (a.live != b.live) return a.live;
				if (a.live && a.viewers != b.viewers) return a.viewers > b.viewers;
				return place(a.login) < place(b.login);
			});
			return [=] { fill(favorites, n, p); };
		});
		refresh();
	}

	void App::search()
	{
		const std::string words = trim(ask.text()), q = lower(words);
		if (q.empty()) return;
		keyboard = recent = false;
		found = List::anew(found.asked + 1, LOADING);
		int n = found.asked;
		// what's already here and has the letters in its name; the channel of exactly that name; a category of that name
		std::vector<Stream> known;
		for (auto* l : {&live, &favorites, &inCategory})
			for (auto& s : l->items)
			{
				std::string name = lower(s.name);
				if (s.login.find(q) == std::string::npos && name.find(q) == std::string::npos) continue;
				if (std::none_of(known.begin(), known.end(), [&](const Stream& k) { return k.login == s.login; })) known.push_back(s);
			}
		std::string lang = store.set.language;
		jobs.run([=, signedIn = in, acc = account](Http& h) -> Jobs::Done {
			Twitch t(h);
			Page<Stream> out;
			if (signedIn && (out = Helix(h, *acc).search(words)).error.empty())
			{
				// the search doesn't say how many watch: the channels' own answers do
				std::vector<std::string> logins;
				if (validLogin(q)) logins.push_back(q);
				for (auto& s : out.items)
					if (s.login != q && logins.size() < 100) logins.push_back(s.login);
				std::vector<Stream> all = logins.empty() ? std::vector<Stream>() : t.channels(logins).items;
				append(all, out.items);
				std::stable_sort(all.begin(), all.end(), [&](const Stream& a, const Stream& b) {
					auto rank = [&](const Stream& s) { return s.login == q || lower(s.name) == q ? 0 : s.live ? 1 : 2; };
					return rank(a) != rank(b) ? rank(a) < rank(b) : a.viewers > b.viewers;
				});
				out.items = all;
				return [=] { fill(found, n, out); };
			}
			out = Page<Stream>();
			if (validLogin(q)) out = t.channels({q});
			auto add = [&](const std::vector<Stream>& more) {
				for (auto& s : more)
					if (std::none_of(out.items.begin(), out.items.end(), [&](const Stream& k) { return k.login == s.login; })) out.items.push_back(s);
			};
			add(known);
			auto cat = t.inCategory(q, lang);
			if (cat.error.empty()) add(cat.items);
			else if (cat.error != "empty answer") out.error = cat.error;	// (that one: there's no such category)
			if (!out.items.empty()) out.error.clear();
			return [=] { fill(found, n, out); };
		});
		refresh();
	}

	void App::loadRecent()
	{
		recent = true;
		found = List::anew(found.asked + 1, LOADING);
		int n = found.asked;
		jobs.run([=, logins = store.recent](Http& h) -> Jobs::Done {
			auto p = Twitch(h).channels(logins);
			auto place = [&](const std::string& l) { return std::find(logins.begin(), logins.end(), l) - logins.begin(); };
			std::sort(p.items.begin(), p.items.end(), [&](const Stream& a, const Stream& b) { return place(a.login) < place(b.login); });
			return [=] { fill(found, n, p); };
		});
		refresh();
	}

	void App::refreshTab(bool force)
	{
		const Uint32 t = SDL_GetTicks();
		if (tab == SEARCH && !recent && force) { search(); return; }
		auto stale = [&](Load l, Uint32 at) { return l != LOADING && (force || l == NOT_YET || l == FAILED || t - at > 60000); };
		if (tab == LIVE && stale(live.load, live.at)) loadLive();
		if (tab == SEARCH && recent && (force || stale(found.load, found.at))) loadRecent();
		if (tab == FAVORITES && stale(favorites.load, favorites.at)) loadFavorites();
		if (tab == CATEGORIES && categoryOpen && stale(inCategory.load, inCategory.at)) openCategory(category);
		if (tab == CATEGORIES && !categoryOpen && stale(catLoad, catAt)) loadCategories();
	}

	// ---- watching ----------------------------------------------------------------------------------------------------

	void App::watch(const List& from, int index)
	{
		if (index < 0 || index >= (int)from.items.size()) return;
		if (!from.items[index].live) { toast(explain("offline")); return; }
		around.clear();
		aroundAt = 0;
		for (int i = 0; i < (int)from.items.size(); i++)
		{
			if (!from.items[i].live) continue;
			if (i == index) aroundAt = (int)around.size();
			around.push_back(from.items[i]);
		}
		now = around[aroundAt];
		watching = true;
		tune();
	}

	void App::watchOne(const Stream& s)
	{
		List l;
		l.items.push_back(s);
		watch(l, 0);
	}

	void App::tune()
	{
		logf("watch: %s", now.login.c_str());
		paused = qualityOpen = writing = slept = false;
		store.watched(now.login);
		if (recent) found.at = SDL_GetTicks() - 100000;	// (its order has changed)
		say.clear();	// (never into another channel's chat)
		top.dropVideo();
		view.forget();
		// (a moment later: one who flicks through the channels needs none of them)
		emotesAt = store.set.emotes && store.set.moreEmotes ? SDL_GetTicks() + 1200 : 0;
		emotesWait = 15000;
		channels = nullptr;
		emotesShown = 0;
		++*emotesTurn;
		infoAt = SDL_GetTicks();
		// (the RG DS's panel shows 480 lines: a bigger picture would only be decoded to be thrown away)
		player.play(now.login, store.set.quality, top.scale > 1.2f ? 720 : 480);
		const Uint32 ev = evChat;
		chat.start(now.login, [ev] { SDL_Event e = {}; e.type = ev; SDL_PushEvent(&e); });
		osd(6000);
		refresh();
	}

	void App::leave()
	{
		player.stop();
		chat.stop();
		top.dropVideo();
		watching = paused = qualityOpen = writing = false;
		emotesAt = 0;
		++*emotesTurn;
		view.clear();
		light.set(true);
		refreshTab(false);
		refresh();
	}

	// Live: a pause lets the stream go, and going on takes it up where it is by then
	void App::pause()
	{
		if (!watching) return;
		qualityOpen = writing = false;	// (what A does now is written on the top screen)
		refresh();
		if (paused) return;
		paused = true;
		player.stop();
	}
	void App::resume()
	{
		paused = slept = false;
		player.play(now.login, store.set.quality, top.scale > 1.2f ? 720 : 480);
		if (!chat.connected())
		{
			const Uint32 ev = evChat;
			chat.start(now.login, [ev] { SDL_Event e = {}; e.type = ev; SDL_PushEvent(&e); });
		}
		if (emotesAt) { emotesAt = SDL_GetTicks() + 1200; emotesWait = 15000; }	// (they couldn't be had before)
		osd();
		refresh();
	}

	void App::loadEmotes()
	{
		emotesAt = 0;
		aside.run([=, id = now.id, channel = now.login, shared = everyones, before = channels, turn = emotesTurn, mine = emotesTurn->load()](Http& h) -> Jobs::Done {
			const auto late = [&] { return *turn != mine; };
			if (late()) return nullptr;
			std::string to = id;
			if (to.empty())
				if (auto p = Twitch(h).channels({channel}); !p.items.empty()) to = p.items[0].id;
			auto own = before ? std::make_shared<Gathered>(*before) : std::make_shared<Gathered>();
			auto common = shared ? std::make_shared<Gathered>(*shared) : std::make_shared<Gathered>();
			const bool its = channelEmotes(h, to, *own, late), whole = sharedEmotes(h, *common, late);
			auto all = std::make_shared<EmoteSet>(own->set);
			all->insert(common->set.begin(), common->set.end());	// (a name keeps the first it was given: the channel's own)
			return [=] {
				if (!everyones || (everyones->from | common->from) == common->from) everyones = common;
				if (*turn != mine) return;
				logf("emotes: %d of %s's, %d for everyone%s", (int)own->set.size(), channel.c_str(), (int)common->set.size(), its && whole ? "" : "; not all answered");
				channels = own;
				if (const unsigned from = own->from | common->from << 8; from != emotesShown)
				{
					emotesShown = from;
					view.know(bottom, all);
					bottom.dirty = true;
				}
				if (its && whole) return;
				emotesAt = SDL_GetTicks() + emotesWait;
				emotesWait = std::min<Uint32>(emotesWait * 2, 240000);
			};
		});
	}

	void App::zap(int by)
	{
		if (around.size() < 2) return;
		aroundAt = (aroundAt + by + (int)around.size()) % (int)around.size();
		now = around[aroundAt];
		tune();
	}

	void App::openQuality()
	{
		if (player.variants().empty() && !paused && player.state() == PlayState::Loading) return;	// (they aren't known yet)
		qualityOpen = true;
		const int now = player.current();	// (paused, the qualities aren't known: the timer is chosen, not another quality)
		qualitySel = store.set.quality == "auto" ? 0 : now >= 0 ? now + 1 : (int)player.variants().size() + 1;
		bottom.dirty = true;
	}

	void App::pickQuality(int i)
	{
		auto v = player.variants();
		qualityOpen = false;
		bottom.dirty = true;
		if (i < 0 || i > (int)v.size()) return;
		std::string q = i == 0 ? "auto" : v[i - 1].audioOnly() ? "audio" : v[i - 1].name;
		if (q == store.set.quality) return;
		store.set.quality = q;
		store.save();
		if (q == "audio") top.dropVideo();
		resume();
	}

	void App::refreshInfo()
	{
		infoAt = SDL_GetTicks();
		std::string login = now.login;
		jobs.run([=](Http& h) -> Jobs::Done {
			auto p = Twitch(h).channels({login});
			return [=] {
				if (!watching || now.login != login || p.items.empty() || !p.items[0].live) return;
				now = p.items[0];
				refresh();
			};
		});
	}

	void App::toast(const std::string& s, int ms, std::function<void()> tap)
	{
		toastText = s;
		toastTap = std::move(tap);
		toastUntil = SDL_GetTicks() + ms;
		refresh();
	}

	// ---- while time passes -------------------------------------------------------------------------------------------

	static int minuteMs()
	{
#ifdef TWINANA_TEST_HOOKS
		if (const char* e = getenv("TWINANA_TEST_MINUTE")) return atoi(e);
#endif
		return 60000;
	}

	void App::setSleep(int minutes)
	{
		sleepMinutes = minutes;
		sleepAt = SDL_GetTicks() + minutes * minuteMs();
		sleepSoon = false;
		refresh();
	}
	int App::sleepLeft() const { return sleepMinutes ? std::max(0, (int)(sleepAt - SDL_GetTicks()) - 1) / minuteMs() + 1 : 0; }
	void App::changeSleep(int by)
	{
		static const int STEPS[] = {0, 15, 30, 60, 90, 120};
		const int n = sizeof STEPS / sizeof *STEPS;
		int at = 0;
		for (int i = 0; i < n; i++)
			if (STEPS[i] == sleepMinutes) at = i;
		setSleep(STEPS[(at + by + n) % n]);
	}
	std::string App::sleepName() const { return sleepMinutes ? tr("{1} min", std::to_string(sleepLeft())) : tr("Off"); }

	void App::tickSleep(Uint32 t)
	{
		if (!sleepMinutes) return;
		const int left = (int)(sleepAt - t);
		if (left <= 0)
		{
			sleepMinutes = 0;
			refresh();
			logf("sleep timer: stopped");
			if (watching)
			{
				pause();
				chat.stop();
				slept = true;
			}
			light.set(false);	// (any button or touch lights it again)
		}
		else if (left < minuteMs() && !sleepSoon && watching)
		{
			sleepSoon = true;
			toast(tr("Sleep timer: stopping in a minute"), 5000);
		}
	}

	// milliseconds between two looks at who's live
	static int livesEvery()
	{
#ifdef TWINANA_TEST_HOOKS
		if (const char* e = getenv("TWINANA_TEST_ALERTS")) return atoi(e);
#endif
		return 180000;
	}

	void App::tickLives(Uint32 t)
	{
		if (!store.set.alerts || looking || (int)(t - livesAt) < 0 || (watching && paused) || (store.favorites.empty() && !in)) return;
		looking = true;
		jobs.run([=, turn = livesTurn, signedIn = in, logins = store.favorites, acc = account](Http& h) -> Jobs::Done {
			Page<Stream> p;
			if (signedIn) p = Helix(h, *acc).followed();
			if (!logins.empty())
			{
				auto q = Twitch(h).channels(logins);
				if (!q.error.empty()) p.error = q.error;
				for (auto& s : q.items)
					if (std::none_of(p.items.begin(), p.items.end(), [&](const Stream& k) { return k.login == s.login; })) p.items.push_back(s);
			}
			return [=] {
				looking = false;
				if (turn != livesTurn) return;	// (again at once, with those of now)
				livesAt = SDL_GetTicks() + livesEvery();
				if (!p.error.empty()) return;	// (half a list would bring false news next time)
				auto fresh = lives.look(p.items);
				const PlayState st = player.state();
				if (watching && st != PlayState::Ended && st != PlayState::Error) fresh.erase(std::remove_if(fresh.begin(), fresh.end(), [&](const Stream& s) { return s.login == now.login; }), fresh.end());
				if (fresh.empty()) return;
				logf("live now: %s", fresh[0].login.c_str());
				favorites.at = SDL_GetTicks() - 100000;
				if (fresh.size() == 1) toast(tr("{1} is live  ·  tap to watch", fresh[0].name), 7000, [this, s = fresh[0]] { watchOne(s); });
				else toast(tr("{1} and {2} more are live  ·  tap to see", fresh[0].name, std::to_string(fresh.size() - 1)), 7000, [this] { if (watching) leave(); setTab(FAVORITES); });
			};
		});
	}

	void App::toggleFavorite(const std::string& login)
	{
		if (login.empty()) return;
		store.toggle(login);
		toast(store.favorite(login) ? tr("Added to favorites") : tr("Removed from favorites"));
		favorites.at = SDL_GetTicks() - 100000;	// (looked up again when its page is next opened)
		store.favorite(login) ? lives.added(login) : lives.removed(login);
		livesTurn++;
		refresh();
	}

	// ---- the sign-in -------------------------------------------------------------------------------------------------

	void App::openAccount()
	{
		accountOpen = true;
		const bool fresh = login == Login::Code && (int)(codeEndsAt - SDL_GetTicks()) > 60000;
		if (!in && account->available() && !fresh && login != Login::Starting) beginLogin();
		refresh();
	}

	void App::beginLogin()
	{
		login = Login::Starting;
		qr.clear();
		jobs.run([=, acc = account](Http& h) -> Jobs::Done {
			auto c = acc->begin(h);
			return [=] {
				refresh();
				if (!c.error.empty()) { login = Login::Failed; loginError = c.error; return; }
				code = c;
				login = Login::Code;
				pollAt = SDL_GetTicks() + c.interval * 1000;
				codeEndsAt = SDL_GetTicks() + c.expires * 1000;
				auto q = qrcodegen::QrCode::encodeText(c.uri.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
				qrSize = q.getSize();
				qr.assign(qrSize * qrSize, 0);
				for (int y = 0; y < qrSize; y++)
					for (int x = 0; x < qrSize; x++) qr[y * qrSize + x] = q.getModule(x, y);
			};
		});
		refresh();
	}

	void App::signOut()
	{
		leaving = true;
		accountOpen = false;
		jobs.run([acc = account](Http& h) -> Jobs::Done { acc->signOut(h); return [] {}; });
		refresh();
	}

	// signed in, signed out, or found to be signed out by Twitch's side
	void App::accountChanged(bool now)
	{
		in = now;
		if (in) toast(tr("Signed in as {1}", account->name()));
		else toast(leaving ? tr("Signed out") : tr("Signed out by Twitch: sign in again in Settings"));
		leaving = writing = false;
		login = Login::None;
		validateAt = SDL_GetTicks() + 3600000;
		view.me = account->login();
		view.shown = account->name();
		useKeyboards();
		lives.reset();
		livesTurn++;
		for (auto* l : {&live, &inCategory, &favorites}) { l->load = NOT_YET; l->asked++; }	// (what's on its way is the other account's)
		catMore = NOT_YET;
		catNext.clear();
		if (!watching)
		{
			if (in && accountOpen) setTab(FAVORITES);
			else refreshTab(false);
		}
		accountOpen = false;
		refresh();
	}

	void App::tickAccount(Uint32 t)
	{
		if (bool now = account->signedIn(); now != in) accountChanged(now);
		if (login == Login::Code && (int)(t - codeEndsAt) >= 0) { login = Login::Expired; refresh(); }
		if (login == Login::Code && !polling && (int)(t - pollAt) >= 0)
		{
			polling = true;
			jobs.run([=, acc = account, device = code.device](Http& h) -> Jobs::Done {
				auto step = acc->poll(h, device);
				return [=] {
					polling = false;
					pollAt = SDL_GetTicks() + code.interval * 1000;
					if (login != Login::Code || device != code.device) return;
					if (step == Account::Step::Expired) login = Login::Expired;
					if (step == Account::Step::Failed) { login = Login::Failed; loginError.clear(); }
					if (step != Account::Step::Waiting) refresh();
				};
			});
		}
		if (in && !validating && (int)(t - validateAt) >= 0)
		{
			validating = true;
			jobs.run([=, acc = account](Http& h) -> Jobs::Done {
				auto c = acc->validate(h);
				return [=] { validating = false; validateAt = SDL_GetTicks() + (c == Account::Check::Unknown ? 60000 : 3600000); };
			});
		}
	}

	void App::actAccount(Button b)
	{
		if (b == Button::B) accountOpen = false;
		else if (b == Button::X && in) signOut();
		else if (b == Button::A && !in && (login == Login::Expired || login == Login::Failed)) beginLogin();
		refresh();
	}

	// ---- writing in chat ---------------------------------------------------------------------------------------------

	void App::openWriting()
	{
		if (!in) { toast(account->available() ? tr("Sign in (Settings) to chat") : tr("Chat is read only")); return; }
		writing = true;
		view.toEnd();
		refresh();
	}

	// a tap on the chat, signed in: an answer to whoever wrote there
	void App::answer()
	{
		if (!in || touched.empty()) { osd(); return; }
		if (!writing) openWriting();
		const std::string text = say.text(), name = (text.empty() || text.back() == ' ' ? "@" : " @") + touched + " ";
		if (countChars(text) + countChars(name) <= say.most) say.insert(name);
		refresh();
	}

	void App::useKeyboards()
	{
		const std::string own = ownKeyboard();
		const std::string first = !store.set.keyboard.empty() ? store.set.keyboard : own.empty() ? "en" : own, second = store.set.keyboard2.empty() ? own : store.set.keyboard2;
		// (signed out, only a channel's exact id or an English name can be found)
		ask.use(in ? first : "en", second);
		say.use(first, second);
	}
	// the one to begin with till another is picked: the text's language; the handheld's, when there's a keyboard for it but no text
	std::string App::ownKeyboard() const { return nearest(store.set.text.empty() ? systemLanguage() : store.set.text, Keyboard::languages()); }

	bool App::typed(Keyboard& k, const std::function<bool()>& press)
	{
		refresh();
		const std::string language = k.language(), second = k.second();
		const bool go = press();
		// a language picked on one keyboard is the other's too (signed out the search begins in English: the chat's stays)
		if (k.language() != language || k.second() != second)
		{
			// (kept as "the text's language" where it's that: a change of that language goes for the keyboard too)
			const std::string own = ownKeyboard();
			if (in) store.set.keyboard = k.language() == own ? "" : k.language();
			store.set.keyboard2 = k.second() == own ? "" : k.second();
			store.save();
			if (in) (&k == &ask ? say : ask).use(k.language(), k.second());
		}
		// with nothing left in the search box, what was watched lately is back
		if (&k == &ask && !recent && ask.text().empty() && !store.recent.empty()) loadRecent();
		return go;
	}

	void App::send()
	{
		const std::string text = trim(say.text());
		if (sending || text.empty()) return;
		sending = true;
		say.clear();	// (the next one can be written meanwhile)
		bottom.dirty = true;
		jobs.run([=, acc = account, id = now.id, channel = now.login](Http& h) -> Jobs::Done {
			std::string to = id;
			if (to.empty())
				if (auto p = Twitch(h).channels({channel}); !p.items.empty()) to = p.items[0].id;
			auto why = Helix(h, *acc).say(to, text);
			return [=] {
				sending = false;
				bottom.dirty = true;
				if (why.empty()) { view.toEnd(); return; }	// (it comes back with everyone else's)
				toast(explainSay(why));
				if (!watching || now.login != channel) return;
				const std::string since = say.text();
				say.clear();
				say.insert(since.empty() ? text : text + " " + since);
			};
		});
	}

	// ---- input -------------------------------------------------------------------------------------------------------

	int App::listHeight() const
	{
		if (tab == SEARCH) return (keyboard ? KEYS_Y - 4 : H - FOOT) - HEAD - 52 - (recent ? RECENT_H : 0);
		return BODY - (tab == CATEGORIES ? 34 : 0);
	}
	App::List* App::list()
	{
		if (tab == LIVE) return &live;
		if (tab == CATEGORIES) return categoryOpen ? &inCategory : nullptr;
		if (tab == FAVORITES) return &favorites;
		if (tab == SEARCH) return &found;
		return nullptr;
	}
	const Stream* App::focused()
	{
		List* l = list();
		return l && l->sel >= 0 && l->sel < (int)l->items.size() ? &l->items[l->sel] : nullptr;
	}

	void App::moveTo(List& l, int sel)
	{
		if (l.items.empty()) { l.sel = 0; l.target = 0; return; }
		l.sel = std::clamp(sel, 0, (int)l.items.size() - 1);
		const int h = listHeight();
		float up = (float)(l.sel * ROW), down = (float)((l.sel + 1) * ROW - h);
		l.target = std::clamp(l.target, down, std::max(up, down));
		l.target = std::clamp(l.target, 0.f, (float)std::max(0, (int)l.items.size() * ROW - h));
		fling = 0;
		refresh();
	}

	void App::toSetting(int row)
	{
		settingRow = (row + SETTING_ROWS) % SETTING_ROWS;
		const float up = (float)(settingRow * SETTING_H), down = (float)((settingRow + 1) * SETTING_H + 10 - BODY);
		setTarget = std::max(0.f, std::clamp(setTarget, down, up));
		fling = 0;
		refresh();
	}

	void App::setTab(int t)
	{
		tab = (t + TABS) % TABS;
		accountOpen = false;
		sub = 0;
		chosen.clear();
		fling = 0;
		if (tab == SEARCH && ask.text().empty() && !store.recent.empty() && !recent) { keyboard = true; loadRecent(); }
		else if (tab == SEARCH && found.items.empty()) keyboard = true;
		refreshTab(false);
		refresh();
	}

	void App::press(Button b, bool down)
	{
		if (!down) { if (b == held) held = Button::None; return; }
		const bool dark = !light.on();
		light.set(true);
		if (dark) refresh();
		bottom.dirty = true;
		if (dark && b == Button::Select) return;	// (that press only lit it again)
		held = b == Button::Up || b == Button::Down || b == Button::Left || b == Button::Right || (b == Button::B && typing()) ? b : Button::None;
		heldAt = repeatAt = SDL_GetTicks();
		act(b);
	}

	int App::menuVolume() const
	{
		static const std::string system = systemSetting("sounds", "on");
		if (store.set.menuVolume >= 0) return store.set.menuVolume;
		return system == "off" || system == "no" || system == "false" || system == "0" ? 0 : MenuSound::USUAL;
	}

	std::array<int, 15> App::place()
	{
		List* l = list();
		return {watching, tab, accountOpen, sub, categoryOpen, keyboard, recent, l ? l->sel : 0, catSel, settingRow, aboutRow, changes, ask.chosen, ask.picking(), (int)ask.text().size()};
	}

	void App::act(Button b)
	{
		if (b == Button::Select) { light.set(false); refresh(); return; }
		const bool before = watching, typed = typing();
		const auto was = place();
		if (watching && writing) actWriting(b);
		else if (watching) { osd(); actWatch(b); }
		else if (accountOpen && b != Button::L && b != Button::R) actAccount(b);
		else if (sub && b != Button::L && b != Button::R) actSub(b);
		else if (tab == SEARCH && keyboard && b != Button::L && b != Button::R) actKeyboard(b);
		else actBrowse(b);
		// (never over a stream)
		if (before && watching) return;
		const bool moved = place() != was;
		if (b == Button::A || b == Button::X || b == Button::Y || b == Button::Start) click(typed && typing() ? MenuSound::Move : MenuSound::Choose);
		else if (moved) click(b == Button::B && !(typed && typing()) ? MenuSound::Back : MenuSound::Move);
	}

	void App::actBrowse(Button b)
	{
		if (b == Button::L || b == Button::R) { setTab(tab + (b == Button::R ? 1 : -1)); return; }
		if (tab == SETTINGS) { actSettings(b); return; }
		if (b == Button::Y && tab != SEARCH && tab != FAVORITES)
		{
			changeLanguage(1);
			toast(tr("Stream language: {1}", languageName(store.set.language)));
			refreshTab(false);
			return;
		}
		if (b == Button::Start) { refreshTab(true); return; }
		if (b == Button::Y && tab == SEARCH && recent)
		{
			store.forgetWatched();
			found = List::anew(found.asked + 1, NOT_YET);
			recent = false;
			keyboard = true;
			toast(tr("Watch history cleared"));
			return;
		}
		if (tab == CATEGORIES && !categoryOpen)
		{
			int n = (int)categories.size();
			if (!n) { if (b == Button::A) loadCategories(); return; }
			int to = catSel;
			if (b == Button::Left) to--;
			else if (b == Button::Right) to++;
			else if (b == Button::Up) to -= COLS;
			else if (b == Button::Down) to = catSel / COLS < (n - 1) / COLS ? std::min(catSel + COLS, n - 1) : catSel;
			else if (b == Button::A) { openCategory(categories[catSel]); return; }
			if (to < 0 || to >= n) return;
			catSel = to;
			int row = catSel / COLS;
			float up = (float)(row * CELL_H), down = (float)((row + 1) * CELL_H - BODY);
			catTarget = std::clamp(catTarget, std::min(down, up), std::max(up, down));
			catTarget = std::max(0.f, std::min(catTarget, up));
			refresh();
			return;
		}
		List* l = list();
		if (!l) return;
		switch (b)
		{
		case Button::Up:
			if (tab == SEARCH && l->sel == 0) { keyboard = true; refresh(); }
			else moveTo(*l, l->sel - 1);
			break;
		case Button::Down: moveTo(*l, l->sel + 1); break;
		case Button::Left: moveTo(*l, l->sel - 4); break;
		case Button::Right: moveTo(*l, l->sel + 4); break;
		case Button::A:
			if (focused()) watch(*l, l->sel);
			else refreshTab(true);
			break;
		case Button::X: if (auto* s = focused()) toggleFavorite(s->login); break;
		case Button::B:
			if (tab == CATEGORIES) { categoryOpen = false; refreshTab(false); refresh(); }
			else if (tab == SEARCH) { keyboard = true; refresh(); }
			break;
		default: break;
		}
	}

	bool App::keyboardPress(Keyboard& k, Button b)
	{
		// (held stops where B closes something: a long press would go on to close what's behind it)
		if (k.picking() && b == Button::B) { k.closePicker(); held = Button::None; refresh(); return false; }
		return typed(k, [&] {
			switch (b)
			{
			case Button::Up: k.move(0, -1); break;
			case Button::Down: k.move(0, 1); break;
			case Button::Left: k.move(-1, 0); break;
			case Button::Right: k.move(1, 0); break;
			case Button::A: return k.press(k.chosen);
			case Button::B: k.erase(); break;
			case Button::X: k.nextScript(); break;
			case Button::Y: k.toggleShift(); break;
			case Button::Start: return k.go();
			default: break;
			}
			return false;
		});
	}

	void App::actKeyboard(Button b)
	{
		if (b == Button::B && ask.text().empty() && !ask.picking())
		{
			if (!repeating) keyboard = found.items.empty() && found.load != FAILED;
			held = Button::None;
			refresh();
		}
		else if (keyboardPress(ask, b)) search();
	}

	void App::actWriting(Button b)
	{
		if (b == Button::L || (b == Button::B && say.text().empty() && !say.picking())) { if (!repeating) writing = false; held = Button::None; refresh(); }
		else if (keyboardPress(say, b)) send();
	}

	void App::changeLanguage(int by)
	{
		store.set.language = LANGUAGES[(languageIndex(store.set.language) + by + LANGUAGE_COUNT) % LANGUAGE_COUNT].code;
		store.save();
		for (auto* l : {&live, &inCategory}) { l->load = NOT_YET; l->items.clear(); l->asked++; }	// (what's on its way is in the other one)
	}

	void App::changeSetting(int row, int by)
	{
		Settings& s = store.set;
		if (row == ACCOUNT) { openAccount(); return; }
		if (row == GUIDE || row == ABOUT) { openSub(row); return; }
		changes++;
		if (row == LANGUAGE)
		{
			// the handheld's own language, then each there is
			const auto& all = uiLanguages();
			const int n = (int)all.size() + 1;
			int at = 0;
			for (int i = 1; i < n; i++)
				if (all[i - 1].code == s.text) at = i;
			at = (at + by + n) % n;
			s.text = at ? all[at - 1].code : "";
			store.save();
			speak();
			return;
		}
		if (row == TOP_LIGHT || row == BOTTOM_LIGHT)
		{
			// kept by BananaOS, not in this app's settings. It stops at its ends: from the darkest to the brightest at
			// one touch would dazzle
			brightness.step(row == TOP_LIGHT ? Brightness::TOP : Brightness::BOTTOM, by);
			refresh();
			return;
		}
		if (row == QUALITY)
		{
			const int n = sizeof QUALITIES / sizeof *QUALITIES;
			int at = 0;
			for (int i = 0; i < n; i++)
				if (s.quality == QUALITIES[i] || (atoi(s.quality.c_str()) && atoi(s.quality.c_str()) == atoi(QUALITIES[i]))) at = i;
			s.quality = QUALITIES[(at + by + n) % n];
		}
		else if (row == STREAMS) changeLanguage(by);
		else if (row == CHAT_SIZE) s.chatSize = by > 0 ? (s.chatSize >= 25 ? 13 : s.chatSize + 2) : (s.chatSize <= 13 ? 25 : s.chatSize - 2);
		else if (row == EMOTES)
		{
			// all, Twitch's only, none
			const int at = ((!s.emotes ? 2 : !s.moreEmotes) + by + 3) % 3;
			s.emotes = at != 2;
			s.moreEmotes = at == 0;
		}
		else if (row == PICTURE) s.fillScreen = !s.fillScreen;
		else if (row == COLORS) { s.light = !s.light; setTheme(s.light); }
		else if (row == MENU_SOUND)
		{
			s.menuVolume = (menuVolume() / 20 + by + 6) % 6 * 20;
			if (s.menuVolume) player.openAudio();
		}
		else if (row == ALERTS) { s.alerts = !s.alerts; lives.reset(); livesTurn++; }
		else if (row == SLEEP) changeSleep(by);
		else if (row == MENU_MEMORY) { s.menuMemory = !s.menuMemory; trimMenu(); }
		store.save();
		refresh();
	}

	void App::actSettings(Button b)
	{
		if (b == Button::Up) toSetting(settingRow - 1);
		else if (b == Button::Down) toSetting(settingRow + 1);
		else if (b == Button::Left) changeSetting(settingRow, -1);
		else if (b == Button::Right || b == Button::A) changeSetting(settingRow, 1);
		refresh();
	}

	void App::actWatch(Button b)
	{
		if (qualityOpen)
		{
			const int n = (int)player.variants().size() + 2, sleep = n - 1;
			if (b == Button::Up) qualitySel = (qualitySel + n - 1) % n;
			else if (b == Button::Down) qualitySel = (qualitySel + 1) % n;
			else if (qualitySel == sleep && (b == Button::A || b == Button::Right)) changeSleep(1);
			else if (qualitySel == sleep && b == Button::Left) changeSleep(-1);
			else if (b == Button::A) pickQuality(qualitySel);
			else if (b == Button::B || b == Button::Y) qualityOpen = false;
			bottom.dirty = true;
			return;
		}
		const PlayState st = player.state();
		switch (b)
		{
		case Button::A:
			if (paused || st == PlayState::Ended || st == PlayState::Error) resume();
			else pause();
			break;
		case Button::B: leave(); break;
		case Button::X: toggleFavorite(now.login); break;
		case Button::Y: openQuality(); break;
		case Button::L: zap(-1); break;
		case Button::R: zap(1); break;
		case Button::Up: view.scroll(60, chatHeight() - 8); break;
		case Button::Down: view.scroll(-60, chatHeight() - 8); break;
		case Button::L2:
		case Button::R2:
			store.set.chatSize = std::clamp(store.set.chatSize + (b == Button::R2 ? 2 : -2), 13, 25);
			store.save();
			view.layoutAll(bottom, W - 24, store.set.chatSize, store.set.emotes);
			break;
		case Button::Start: openWriting(); break;
		case Button::L3:
			store.set.fillScreen = !store.set.fillScreen;
			store.save();
			break;
		default: break;
		}
		refresh();
	}

	void App::pointer(Pointer::Kind kind, float fx, float fy)
	{
		int x = (int)(fx * W), y = (int)(fy * H);
		if (kind == Pointer::Down)
		{
			touching = light.on();	// (a touch on the dark panel only lights it)
			if (!touching) refresh();
			light.set(true);
			bottom.dirty = true;
			dragging = false;
			touchX = x;
			touchY = touchY0 = y;
			touchedAt = SDL_GetTicks();
			fling = 0;
			onKeys = typing() && y >= (watching ? HEAD + chatHeight() : KEYS_Y - 4);
			touched = watching ? view.who(y - HEAD - 4, chatHeight() - 8) : "";	// (the chat can move on before the finger's up)
			return;
		}
		if (!touching) return;
		if (kind == Pointer::Move)
		{
			if (onKeys) return;	// (a quick thumb slides a little: still the key it came down on)
			if (!dragging && std::abs(y - touchY0) < 10) return;
			dragging = true;
			int by = touchY - y;
			Uint32 t = SDL_GetTicks();
			float speed = by * 16.f / std::max<Uint32>(1, t - touchedAt);
			fling = fling * 0.4f + speed * 0.6f;
			touchedAt = t;
			touchY = y;
			if (watching) view.scroll(-by, chatHeight() - 8);
			else if (tab == CATEGORIES && !categoryOpen) { catTarget += by; catScroll = catTarget; }
			else if (tab == SETTINGS)
			{
				if (accountOpen || sub) fling = 0;	// (nothing to scroll there)
				else { setTarget += by; setScroll = setTarget; }
			}
			else if (List* l = list()) { l->target += by; l->scroll = l->target; }
			bottom.dirty = true;
			return;
		}
		touching = false;
		if (dragging) { if (SDL_GetTicks() - touchedAt > 80) fling = 0; return; }
		fling = 0;
		for (size_t i = zones.size(); i-- > 0;)
		{
			const SDL_Rect& r = zones[i].r;
			if (touchX < r.x || touchX >= r.x + r.w || touchY0 < r.y || touchY0 >= r.y + r.h) continue;
			auto f = zones[i].f;	// (a copy: what it does can draw the zones anew)
			if (watching && !writing) osd();
			const bool before = watching;
			if (f) f();
			if (f && !(before && watching)) click(onKeys ? MenuSound::Move : MenuSound::Choose);
			bottom.dirty = true;
			return;
		}
		if (watching && !writing) osd();
	}

	void App::lid(bool closed) { shut = closed; if (closed) pause(); }

	void App::woke()
	{
		pause();
		chat.stop();	// (its connection didn't outlive the sleep; it's made again with the stream)
		battery = Battery::read();
		// everything that's old by now, once the Wi-Fi is back
		validateAt = livesAt = relistAt = SDL_GetTicks() + 5000;
		relists = 6;
		for (auto* l : {&live, &inCategory, &favorites, &found}) l->at = SDL_GetTicks() - 100000;
		catAt = SDL_GetTicks() - 100000;
		refresh();
	}

	// ---- time --------------------------------------------------------------------------------------------------------

	void App::tick()
	{
		const Uint32 t = SDL_GetTicks();
		const float step = std::min(4.f, (t - lastTick) / 16.f);
		if (step >= 1) lastTick = t;
		if (held == Button::B && !typing()) held = Button::None;
		if (held != Button::None && t - heldAt > 350 && t - repeatAt > 75) { repeatAt = t; repeating = true; act(held); repeating = false; }

		// lists glide to where they should be; a finger's fling runs out, and nothing stays past an end
		if (step >= 1)
		{
			auto glide = [&](float& at, float& target, float end) {
				if (!touching && std::fabs(fling) > 0.3f) { target += fling * step; at = target; fling *= std::pow(0.94f, step); }
				else if (!touching) fling = 0;
				if (!touching) target = std::clamp(target, 0.f, end);
				if (std::fabs(target - at) < 0.5f) { if (at != target) { at = target; bottom.dirty = true; } return; }
				at += (target - at) * (1 - std::pow(0.65f, step));
				bottom.dirty = true;
			};
			if (watching)
			{
				if (!touching && std::fabs(fling) > 1) { view.scroll(-(int)fling, chatHeight() - 8); fling *= std::pow(0.94f, step); bottom.dirty = true; }
				else if (!touching) fling = 0;
			}
			else if (tab == CATEGORIES && !categoryOpen)
				glide(catScroll, catTarget, (float)std::max(0, ((int)categories.size() + COLS - 1) / COLS * CELL_H - BODY));
			else if (tab == SETTINGS) glide(setScroll, setTarget, (float)std::max(0, SETTING_ROWS * SETTING_H + 10 - BODY));
			else if (List* l = list())
			{
				const int h = listHeight();
				glide(l->scroll, l->target, (float)std::max(0, (int)l->items.size() * ROW - h));
			}
		}

		tickAccount(t);
		tickSleep(t);
		tickLives(t);
		if (updateAt && (int)(t - updateAt) >= 0) lookForUpdate(false);
		if (emotesAt && !paused && (int)(t - emotesAt) >= 0) loadEmotes();
		if (!watching && tab == SETTINGS && !sub && !accountOpen && t - lightAt >= 300)
		{
			// (F + volume is BananaOS's, and says nothing to the app)
			lightAt = t;
			for (auto p : {Brightness::TOP, Brightness::BOTTOM})
				if (brightness.percent(p) != lightShown[p]) bottom.dirty = true;
		}
		if (!watching && sub == ABOUT && update == Update::Loading && percentShown != *updatePercent) bottom.dirty = true;
		if (relistAt && (int)(t - relistAt) >= 0)
		{
			relistAt = --relists > 0 && !watching ? t + 5000 : 0;
			if (!watching) refreshTab(false);	// (nothing, once it's here)
		}
		loadMore();

		if (chatWaiting && watching && t - chatDrawn >= 150)
		{
			chatWaiting = false;
			chatDrawn = t;
			auto news = chat.take();
			if (!news.empty()) { view.add(bottom, std::move(news), W - 24, store.set.chatSize, store.set.emotes); }
			bottom.dirty = true;
		}
		if (watching && view.overdue(bottom)) bottom.dirty = true;
		if (watching)
		{
			PlayState st = player.state();
			bool ad = player.ad();
			if (st != lastState || ad != lastAd)
			{
				if (st == PlayState::Ended && lastState == PlayState::Playing) logf("watch: ended");
				lastState = st;
				lastAd = ad;
				refresh();
			}
			if (osdUntil && t > osdUntil) { osdUntil = 0; top.dirty = true; }
			if (t - infoAt > 60000 && !paused) refreshInfo();
			// the waiting dots move
			if (!paused && (st == PlayState::Loading || st == PlayState::Buffering) && lastSecond != (int)(t / 400)) { lastSecond = t / 400; top.dirty = true; }
		}
		else if (lastSecond != (int)(t / 400))
		{
			lastSecond = t / 400;
			List* l = list();
			if ((l && l->load == LOADING) || (tab == CATEGORIES && catLoad == LOADING) || (accountOpen && login != Login::None)) bottom.dirty = true;
		}
		if (flowing() && (int)(t - bottom.shownAt) >= bottom.flows) bottom.dirty = true;
		if (toastUntil && t > toastUntil) { toastUntil = 0; refresh(); }
		if (keys.pressed()) { levelUntil = t + 1500; top.dirty = true; }
		else if (levelUntil && (int)(t - levelUntil) >= 0) { levelUntil = 0; top.dirty = true; }
		if (t - batteryAt > 30000) { batteryAt = t; battery = Battery::read(); top.dirty = true; }
		time_t c = time(nullptr);
		if (int m = (int)(c / 60); m != minute) { minute = m; top.dirty = true; }
	}

	int App::waitMs() const
	{
		int w = 60;	// (a volume key's level is to be seen as it's pressed, and nothing wakes the app for it)
		if (watching && !paused) w = std::min(w, player.msToNext());
		if (chatWaiting) w = std::min(w, 50);
		if (held != Button::None) w = std::min(w, 20);
		bool moving = std::fabs(fling) > 0.3f || std::fabs(catScroll - catTarget) >= 0.5f || std::fabs(setScroll - setTarget) >= 0.5f;
		for (auto* l : {&live, &inCategory, &favorites, &found}) moving |= std::fabs(l->scroll - l->target) >= 0.5f;
		if (moving && !(watching && std::fabs(fling) <= 1)) w = std::min(w, 12);
		if (flowing()) w = std::min(w, bottom.flows - (int)(SDL_GetTicks() - bottom.shownAt));
		if (top.dirty || bottom.dirty) w = 0;
		return std::max(0, w);
	}

	// ---- drawing -----------------------------------------------------------------------------------------------------

	void App::draw()
	{
		if (watching && !paused)
			if (const AVFrame* f = player.frame()) { top.updateVideo(f); top.dirty = true; }
		if (top.dirty)
		{
			if (watching) drawTopWatch();
			else drawTopBrowse();
			if (toastUntil && !light.on()) drawToast(top, 52);	// (nobody would see it on the dark panel)
			if (levelUntil) drawLevel();
			top.present();
		}
		if (bottom.dirty)
		{
			zones.clear();
			if (watching) drawBottomWatch();
			else drawBottomBrowse();
			if (!flowing()) chosen.clear();	// (what flows next begins with its rest)
			if (toastUntil) drawToast(bottom, !typing() ? H - 92 : watching ? HEAD + 12 : HEAD + 60);	// (not over the keys)
			bottom.present();
		}
	}

	void App::drawToast(Panel& p, int y)
	{
		const int size = p.sized(toastText, 18, W - 80);
		const std::string text = p.fit(toastText, size, W - 80);
		const int w = p.width(text, size) + 40, x = (W - w) / 2;
		p.round(x, y, w, 40, 10, {70, 70, 92, 255});
		p.text(x + 20, y + 6 + (18 - size) * 3 / 4, text, size, WHITE);
		// (a tap on it doesn't go to what it covers; only the quality's box is tapped through one that does nothing)
		if (&p == &bottom && (toastTap || !(watching && qualityOpen))) zone(x, y - 6, w, 52, [this, tap = toastTap] { if (tap) { toastUntil = 0; tap(); } });
	}

	// how loud, or how bright: on the top screen, which a stream is watched on, between the middle's words and the line
	// at the bottom
	void App::drawLevel()
	{
		const int w = 320, x = (W - w) / 2, y = 330, bar = 180;
		const std::string n = std::to_string(keys.percent) + "%";
		top.round(x, y, w, 46, 12, {24, 24, 32, 255});
		top.text(x + 14, y + 8, !keys.volume ? "🔆" : keys.percent ? "🔊" : "🔇", 20, WHITE);
		top.round(x + 54, y + 19, bar, 8, 4, {90, 90, 108, 255});
		if (keys.percent) top.round(x + 54, y + 19, std::max(8, bar * keys.percent / 100), 8, 4, GOLD);
		top.text(x + w - 16 - top.width(n, 18, true), y + 10, n, 18, WHITE, true);
	}

	void App::message(Panel& p, int y, int h, const std::string& s, const std::string& small)
	{
		int top0 = y + h / 2 - (small.empty() ? 16 : 30);
		const bool video = watching && &p == &top;	// (always a dark ground)
		p.label(20, top0, s, 21, W - 40, video ? WHITE : INK, false, 0);
		if (!small.empty()) p.label(20, top0 + 38, small, 15, W - 40, video ? GREY : DIM, false, 0);
	}

	// a row of them, the last one at the right end; smaller where a language's words need it
	void App::buttons(int y, std::vector<Choice> all)
	{
		int size = 16, edge = 12, gap = 8, whole;
		for (;; size--)
		{
			whole = 16 - gap;
			for (auto& b : all) whole += bottom.width(b.s, size) + 2 * edge + gap;
			if (whole <= W) break;
			if (size == 11) { logf("buttons: %d is too wide", whole); break; }
			edge = std::max(7, edge - 1);
			gap = std::max(4, gap - 1);
		}
		int x = 8;
		for (auto& b : all)
		{
			const int w = bottom.width(b.s, size) + 2 * edge;
			if (&b == &all.back()) x = W - 8 - w;
			bottom.round(x, y, w, 38, 8, CARD);
			bottom.text(x + edge, y + 7 + (16 - size) * 3 / 4, b.s, size, b.c);
			zone(x, y - 6, w, 50, std::move(b.f));
			x += w + gap;
		}
	}

	void App::hint(const std::string& s)
	{
		bottom.fill(0, H - FOOT, W, FOOT, BAR);
		bottom.label(12, H - FOOT + 4, s, 14, W - 24, DIM);
	}

	void App::drawStatus(int y)
	{
		time_t c = time(nullptr);
		tm t = {};
		localtime_r(&c, &t);
		char s[64];
		if (battery.percent >= 0) snprintf(s, sizeof s, "%02d:%02d  %d%%%s", t.tm_hour, t.tm_min, battery.percent, battery.charging ? "+" : "");
		else snprintf(s, sizeof s, "%02d:%02d", t.tm_hour, t.tm_min);
		const std::string all = (sleepMinutes ? tr("Sleep {1}m", std::to_string(sleepLeft())) + "   " : "") + s;
		int w = top.width(all, 15);
		top.round(W - w - 28, y, w + 16, 28, 8, SHADE);
		top.text(W - w - 20, y + 3, all, 15, WHITE);
	}

	void App::drawTopBrowse()
	{
		top.begin(BG);
		if (accountOpen && login == Login::Code) { drawQr(); drawStatus(12); return; }
		if (sub == GUIDE) { drawGuide(top, false); return; }
		if (sub == ABOUT) { drawCredits(); return; }
		const Stream* s = tab == SEARCH && keyboard ? nullptr : focused();
		if (s)
		{
			// asked for at about the size it's shown: 640x360 on the RG DS, more on the RG DS Plus
			int pw = top.scale > 1.2f ? 896 : 640, ph = pw * 9 / 16;
			if (!s->live || !top.image(previewUrl(*s, pw, ph), 0, 0, W, 360))
			{
				top.fill(0, 0, W, 360, BAR);
				if (!s->live)
				{
					top.image(s->avatar, W / 2 - 50, 90, 100, 100);
					message(top, 200, 80, tr("Offline"));
				}
			}
			if (s->live)
			{
				std::string n = about(*s);
				const std::string on = tr("LIVE");
				const int w = top.width(n, 15), lw = top.width(on, 14, true) + 16;
				top.round(12, 12, lw, 28, 6, RED);
				top.text(20, 15, on, 14, WHITE, true);
				top.round(18 + lw, 12, w + 20, 28, 6, SHADE);
				top.text(28 + lw, 15, n, 15, WHITE);
			}
			int x = top.text(16, 366, top.fit(s->name, 24, W - 90), 24, store.favorite(s->login) ? ACCENT : INK, true);
			if (store.favorite(s->login)) top.text(x + 8, 366, "★", 22, ACCENT);
			int y = 402;
			for (auto& l : top.wrap(s->title, 16, W - 32, s->game.empty() ? 3 : 2)) { top.text(16, y, l, 16, INK); y += 23; }
			if (!s->game.empty()) top.text(16, 450, top.fit(s->game, 15, W - 32), 15, LILAC);
		}
		else if (tab == CATEGORIES && catSel < (int)categories.size())
		{
			auto& c = categories[catSel];
			top.fill(0, 0, W, H, BAR);
			if (!top.image(c.art, 60, 90, 216, 288)) top.fill(60, 90, 216, 288, CARD);
			int y = 130;
			for (auto& l : top.wrap(c.title, 28, 300, 3)) { top.text(306, y, l, 28, INK, true); y += 42; }
			if (c.viewers) top.text(306, y + 12, viewers(c.viewers), 18, DIM);
		}
		else
		{
			const char* name = "Twinana";
			const SDL_Color purple = {76, 54, 128, 255};
			top.logo(W / 2 - 110, 28, 220, theme.light ? purple : WHITE);
			top.text((W - top.width(name, 54, true)) / 2, 244, name, 54, theme.light ? purple : ACCENT, true);
			top.label(20, 330, tr("Twitch on two screens"), 20, W - 40, DIM, false, 0);
			top.label(20, 430, tr("Unofficial, not made by Twitch · v{1}", VERSION), 14, W - 40, FAINT, false, 0);
		}
		drawStatus(12);
	}

	void App::drawTopWatch()
	{
		top.begin(BLACK);
		const PlayState st = player.state();
		auto variants = player.variants();
		int cur = player.current();
		const bool sound = cur >= 0 && cur < (int)variants.size() && variants[cur].audioOnly();
		if (top.hasVideo()) top.drawVideo(store.set.fillScreen);
		else if (sound || st == PlayState::Loading)
		{
			top.image(previewUrl(now, 640, 360), 0, 60, W, 360);
			top.fill(0, 60, W, 360, {0, 0, 0, 150});
		}
		auto middle = [&](const std::string& s, const std::string& small = "") {
			int w = std::min(W - 8, std::max(top.width(s, 21), top.width(small, 15)) + 48), h = small.empty() ? 56 : 92;
			top.round((W - w) / 2, H / 2 - h / 2, w, h, 12, {0, 0, 0, 200});
			message(top, H / 2 - h / 2, h, s, small);
		};
		std::string dots(1 + SDL_GetTicks() / 400 % 3, '.');
		const char* back = writing ? tr("L close the keyboard, then A: back to the live stream") : tr("A: back to the live stream");
		if (slept) middle(tr("Stopped by the sleep timer"), back);
		else if (paused) middle(tr("Paused"), back);
		else if (st == PlayState::Error) middle(explain(player.error()), writing ? tr("L close the keyboard, then A try again") : tr("A try again · B back"));
		else if (st == PlayState::Ended) middle(tr("The stream has ended"), writing ? tr("L close the keyboard, then A check again") : tr("A check again · B back"));
		else if (st == PlayState::Loading) middle(tr("Connecting") + dots);
		else if (st == PlayState::Buffering) middle(tr("Buffering") + dots);
		else if (sound) middle(tr("Sound only"));
		if (!paused && player.ad() && (st == PlayState::Playing || st == PlayState::Buffering))
		{
			const char* s = tr("Ad");
			int w = top.width(s, 15, true);
			top.round(12, 12, w + 20, 28, 6, GOLD);
			top.text(22, 15, s, 15, BLACK, true);
		}
		if (osdUntil || paused)
		{
			top.fill(0, H - 60, W, 60, SHADE);
			int x = top.text(14, H - 57, top.fit(now.name, 19, 280), 19, WHITE, true) + 12;
			top.text(14, H - 29, top.fit(now.title, 14, W - 28), 14, WHITE);
			int right = 0;	// what the quality takes
			if (cur >= 0 && cur < (int)variants.size())
			{
				auto stats = player.stats();
				std::string q = qualityName(variants[cur].name);
				if (stats.late) q = tr("Too slow, try a lower quality") + ("  " + q);
				right = std::min(top.width(q, 14), W - 28 - x);
				top.label(W - 14 - right, H - 53, q, 14, right, stats.late ? GOLD : GREY);
			}
			if (W - 28 - right > x + 40) top.text(x, H - 53, top.fit(about(now), 14, W - 28 - right - x), 14, GREY);
			drawStatus(12);
		}
	}

	Uint32 App::chosenFor(const std::string& what)
	{
		const Uint32 t = SDL_GetTicks();
		if (what != chosen) { chosen = what; chosenAt = t; }
		return t - chosenAt;
	}

	void App::drawList(List& l, int y, int h, const char* none)
	{
		if (l.items.empty())
		{
			std::string dots(1 + SDL_GetTicks() / 400 % 3, '.');
			if (l.load == LOADING || l.load == NOT_YET) message(bottom, y, h, tr("Loading") + dots);
			else if (l.load == FAILED) message(bottom, y, h, explain(l.error), typing() ? tr("Tap to try again") : tr("Press A or tap to try again"));
			else message(bottom, y, h, none);
			if (l.load == FAILED) zone(0, y, W, h, [this] { refreshTab(true); });
			return;
		}
		bottom.clip(0, y, W, h);
		const int off = (int)std::lround(l.scroll);
		const int tw = bottom.scale > 1.2f ? 208 : 128, th = tw * 9 / 16;
		for (int i = std::max(0, off / ROW); i < (int)l.items.size(); i++)
		{
			int ry = y + i * ROW - off;
			if (ry >= y + h) break;
			const Stream& s = l.items[i];
			const bool on = i == l.sel;
			if (on) bottom.round(6, ry + 2, W - 12, ROW - 4, 8, FOCUS);
			bottom.fill(12, ry + 6, 128, 72, CARD);
			if (s.live) bottom.image(previewUrl(s, tw, th), 12, ry + 6, 128, 72);
			else bottom.image(s.avatar, 58, ry + 24, 36, 36);
			const int x = 152, w = W - x - 16;
			// what doesn't fit is cut; in the chosen row it flows by (not under a keyboard: that's where one looks then)
			const bool flows = on && !typing();
			const Uint32 ms = flows ? chosenFor(s.login) : 0;
			auto line = [&](int at, const std::string& t, int size, int room, SDL_Color c, bool bold = false) {
				return flows ? bottom.flow(x, at, t, size, room, c, ms, bold) : bottom.text(x, at, bottom.fit(t, size, room), size, c, bold);
			};
			std::string n = s.live ? count(s.viewers) : std::string(tr("Offline"));
			int nw = bottom.width(n, 14);
			const bool fav = store.favorite(s.login);
			int e = line(ry + 5, s.name, 18, w - nw - 40, s.live ? INK : on ? DIM : FAINT, true);
			if (fav) bottom.text(e + 6, ry + 6, "★", 16, ACCENT);
			if (s.live) bottom.round(W - nw - 32, ry + 14, 7, 7, 3, RED);
			bottom.text(W - nw - 18, ry + 7, n, 14, s.live ? INK : on ? DIM : FAINT);
			line(ry + 32, s.title, 15, w, on ? INK : DIM);
			line(ry + 55, s.game, 13, w, LILAC);
			int from = std::max(ry, y), to = std::min(ry + ROW, y + h);
			zone(0, from, W, to - from, [this, i] { if (List* q = list()) { moveTo(*q, i); watch(*q, i); } });
		}
		bottom.unclip();
		const int whole = (int)l.items.size() * ROW;
		if (whole > h) bottom.round(W - 5, y + 2 + (int)((h - 4) * (off / (float)whole)), 3, std::max(20, h * h / whole), 1, FAINT);
	}

	void App::drawCategories(int y, int h)
	{
		if (categories.empty())
		{
			std::string dots(1 + SDL_GetTicks() / 400 % 3, '.');
			if (catLoad == FAILED) { message(bottom, y, h, explain(catError), tr("Press A or tap to try again")); zone(0, y, W, h, [this] { loadCategories(); }); }
			else message(bottom, y, h, tr("Loading") + dots);
			return;
		}
		bottom.clip(0, y, W, h);
		const int off = (int)std::lround(catScroll);
		for (int i = 0; i < (int)categories.size(); i++)
		{
			int cy = y + i / COLS * CELL_H - off, cx = 10 + i % COLS * CELL_W;
			if (cy + CELL_H <= y) continue;
			if (cy >= y + h) break;
			auto& c = categories[i];
			if (i == catSel) bottom.round(cx, cy + 2, CELL_W - 2, CELL_H - 4, 8, FOCUS);
			bottom.fill(cx + 7, cy + 8, 108, 144, CARD);
			bottom.image(c.art, cx + 7, cy + 8, 108, 144);
			if (i == catSel) bottom.flow(cx + 7, cy + 153, c.title, 13, 108, INK, chosenFor(c.title));
			else bottom.text(cx + 7, cy + 153, bottom.fit(c.title, 13, 108), 13, INK);
			if (c.viewers) bottom.label(cx + 7, cy + 172, viewers(c.viewers), 11, 110, DIM);
			int from = std::max(cy, y), to = std::min(cy + CELL_H, y + h);
			zone(cx, from, CELL_W, to - from, [this, i] { if (i < (int)categories.size()) { catSel = i; openCategory(categories[i]); } });
		}
		bottom.unclip();
	}

	void App::drawKeyboard(Keyboard& k, int y0, int rowHeight, const char* go, std::function<void()> done)
	{
		bottom.fill(0, y0 - 4, W, rowHeight * Keyboard::ROWS + 6, BAR);
		constexpr float UNIT = 62;
		for (int i = 0; i < (int)k.keys().size(); i++)
		{
			const auto& key = k.keys()[i];
			const int x = 12 + (int)(key.x * UNIT), y = y0 + key.row * rowHeight, w = (int)(key.w * UNIT) - 4, h = rowHeight - 4;
			const std::string s = key.kind == Keyboard::Go ? go : key.kind == Keyboard::Letter || key.kind == Keyboard::Word || key.kind == Keyboard::Pick || key.kind == Keyboard::Toggle ? key.label : tr(key.label.c_str());	// (a language is called by its own name)
			int size = key.kind == Keyboard::Letter || key.kind == Keyboard::Word || (key.kind == Keyboard::Mark && w < 60) ? 20 : key.kind == Keyboard::Pick ? 18 : 15;
			while (size > 9 && bottom.width(s, size) > w - 4) size--;
			const bool lit = (key.kind == Keyboard::Shift && k.shifted()) || (key.kind == Keyboard::Pick && key.out == k.language());
			bottom.round(x, y, w, h, 7, i == k.chosen ? FOCUS : key.kind == Keyboard::Go || lit ? theme.key : CARD);
			bottom.text(x + (w - bottom.width(s, size)) / 2, y + (h - size * 3 / 2) / 2, s, size, INK);
			// (the key itself, not its place: another touch may have turned the page before this one counts)
			zone(x - 2, y - 2, w + 4, rowHeight, [this, key, done, kb = &k] {
				if (typed(*kb, [&] { return kb->press(kb->find(key)); })) done();
			});
		}
	}

	void App::drawQr()
	{
		// the quiet edge a camera needs is four cells
		const int cells = qrSize + 8, cell = std::max(1, 330 / cells), size = cells * cell, x0 = (W - size) / 2, y0 = 24;
		top.fill(x0, y0, size, size, {255, 255, 255, 255});
		for (int y = 0; y < qrSize; y++)
			for (int x = 0; x < qrSize; x++)
				if (qr[y * qrSize + x]) top.fill(x0 + (x + 4) * cell, y0 + (y + 4) * cell, cell, cell, BLACK);
		auto line = [&](const std::string& s, int y, int px, SDL_Color c) { top.label(16, y, s, px, W - 32, c, false, 0); };
		line(tr("Scan this with your phone to sign in"), y0 + size + 14, 21, INK);
		line(tr("Check what the app may do on Twitch's page, and allow it"), y0 + size + 50, 15, DIM);
	}

	void App::drawAccount()
	{
		auto line = [&](const std::string& s, int y, int px, SDL_Color c, bool bold = false) { bottom.label(16, y, s, px, W - 32, c, bold, 0); };
		auto choice = [&](const std::string& s, int y, std::function<void()> f) {
			int w = std::min(W - 40, bottom.width(s, 18) + 48);
			bottom.round((W - w) / 2, y, w, 46, 10, FOCUS);
			bottom.label((W - w) / 2 + 16, y + 9, s, 18, w - 32, INK, false, 0);
			zone((W - w) / 2, y - 4, w, 54, std::move(f));
		};
		line(tr("Twitch account"), 62, 22, ACCENT, true);
		if (in)
		{
			line(account->name(), 120, 30, INK, true);
			line(tr("Followed channels, full search and chatting are on"), 176, 16, DIM);
			choice(tr("X  Sign out"), 240, [this] { signOut(); });
			line(tr("Signing out also deletes the sign-in kept on this handheld"), 304, 14, FAINT);
			hint(tr("X sign out   B back"));
			return;
		}
		if (!account->available())
		{
			line(tr("This build has no Client ID yet"), 130, 20, INK);
			line(tr("Register an app at dev.twitch.tv/console, and put its"), 180, 16, DIM);
			line(tr("Client ID in home/.config/twinana/client_id.txt"), 206, 16, DIM);
			hint(tr("B back"));
			return;
		}
		if (login == Login::Code)
		{
			line(tr("1. Scan the code above, or open this address"), 112, 16, DIM);
			line("twitch.tv/activate", 138, 24, INK, true);
			line(tr("2. Check or enter this code"), 196, 16, DIM);
			line(code.user, 222, 46, ACCENT, true);
			std::string dots(1 + SDL_GetTicks() / 400 % 3, '.');
			int left = std::max(0, (int)(codeEndsAt - SDL_GetTicks()) / 60000);
			line(tr("Waiting for you") + dots, 312, 17, INK);
			line(tr("The code works for {1} more min", std::to_string(left + 1)), 342, 14, FAINT);
			line(tr("Your password is never entered here"), 372, 14, FAINT);
			hint(tr("B back"));
			return;
		}
		if (login == Login::Starting || login == Login::None) { message(bottom, HEAD, BODY, tr("Getting a code")); hint(tr("B back")); return; }
		line(login == Login::Expired ? tr("The code has expired") : loginError == "invalid client" ? tr("The Client ID is wrong") :
			loginError.empty() ? tr("Not signed in") : explain(loginError), 150, 21, INK);
		choice(tr("A  Get a new code"), 220, [this] { beginLogin(); });
		hint(tr("A new code   B back"));
	}

	void App::drawSettings(int y)
	{
		const Settings& s = store.set;
		std::string textName = "English";
		for (auto& l : uiLanguages())
			if (l.code == textCode) textName = l.name;
		struct Row { std::string name, value; };
		const int volume = menuVolume();
		auto lightName = [this](Brightness::Panel p) {
			lightShown[p] = brightness.percent(p);
			return lightShown[p] < 0 ? std::string("–") : std::to_string(lightShown[p]) + "%";
		};
		const Row rows[SETTING_ROWS] = {
			{tr("Twitch account"), in ? account->name() : tr("Sign in")},
			{"🌐 " + std::string(tr("Language")), s.text.empty() ? tr("System ({1})", textName) : textName},
			{tr("Quality"), qualityName(s.quality)},
			{tr("Stream language"), languageName(s.language)},
			{tr("Chat text size"), std::to_string(s.chatSize)},
			{tr("Emotes in chat"), !s.emotes ? tr("Off") : !s.moreEmotes ? tr("Twitch's only") : tr("All") + std::string(" (7TV, BTTV, FFZ)")},
			{tr("Picture"), s.fillScreen ? tr("Fill the screen") : tr("Whole picture")},
			{tr("Colors"), s.light ? tr("Light") : tr("Dark")},
			{tr("Top brightness"), lightName(Brightness::TOP)},
			{tr("Bottom brightness"), lightName(Brightness::BOTTOM)},
			{tr("Menu sounds"), volume ? std::to_string(volume) + "%" : tr("Off")},
			{tr("Say when a favorite goes live"), s.alerts ? tr("On") : tr("Off")},
			{tr("Sleep timer"), sleepName()},
			{tr("Reclaim menu memory"), s.menuMemory ? tr("On") : tr("Off")},
			{tr("Button guide"), ""},
			{tr("About and updates"), update == Update::Found ? tr("{1} is out", release.version) : update == Update::Ready ? std::string(tr("Restart to update")) : VERSION},
		};
		bottom.clip(0, y, W, BODY);
		const int off = (int)std::lround(setScroll);
		for (int i = 0; i < SETTING_ROWS; i++)
		{
			const bool opens = i == ACCOUNT || i == GUIDE || i == ABOUT;
			const std::string v = opens ? rows[i].value + "  ▶" : "◀  " + rows[i].value + "  ▶";
			drawRow(y + 5 + i * SETTING_H - off, i == settingRow, rows[i].name, v, [this, i](int by) { toSetting(i); changeSetting(i, by); }, y, y + BODY);
		}
		bottom.unclip();
		const int whole = SETTING_ROWS * SETTING_H + 10;
		if (whole > BODY) bottom.round(W - 5, y + 2 + (int)((BODY - 4) * (off / (float)whole)), 3, BODY * BODY / whole, 1, FAINT);
	}

	// one line of a page of choices; a tap on its left half goes back a step (-1), on its right one on (1)
	void App::drawRow(int ry, bool on, const std::string& name, const std::string& value, std::function<void(int)> change, int from, int to)
	{
		if (ry + SETTING_H <= from || ry >= to) return;
		bottom.round(10, ry, W - 20, SETTING_H - 4, 7, on ? FOCUS : CARD);
		const int vw = std::min(bottom.width(value, 16), 330);
		bottom.label(24, ry + 4, name, 16, W - 64 - vw, INK);
		bottom.label(W - 26 - vw, ry + 4, value, 16, vw, ACCENT);
		const int top0 = std::max(ry, from), h = std::min(ry + SETTING_H, to) - top0;
		zone(10, top0, W / 2, h, [change] { change(-1); });
		zone(W / 2, top0, W / 2, h, [change] { change(1); });
	}

	void App::drawBottomBrowse()
	{
		bottom.begin(BG);
		const char* names[TABS] = {tr("Live"), tr("Browse"), in ? tr("Following") : tr("Favorites"), tr("Search"), tr("Settings")};
		const std::string of = languageName(store.set.language);
		if (tab == LIVE) { drawList(live, HEAD, BODY, tr("Nobody is live in this language")); hint(tr("A watch   X favorite   Y language: {1}   L/R tabs   Start refresh", of)); }
		else if (tab == FAVORITES) { drawList(favorites, HEAD, BODY, in ? tr("Nobody you follow is live") : tr("Add channels with X in any list")); hint(in ? tr("A watch   X favorite   L/R tabs   Start refresh") : tr("A watch   X remove   L/R tabs   Start refresh")); }
		else if (tab == CATEGORIES && !categoryOpen) { drawCategories(HEAD, BODY); hint(tr("A open   L/R tabs   Start refresh")); }
		else if (tab == CATEGORIES)
		{
			drawList(inCategory, HEAD + 34, BODY - 34, tr("Nobody is live in this language"));
			bottom.fill(0, HEAD, W, 34, BAR);
			bottom.text(14, HEAD + 4, bottom.fit("◀  " + category.title, 17, W - 28), 17, ACCENT);
			zone(0, HEAD, W, 34, [this] { categoryOpen = false; refreshTab(false); refresh(); });
			hint(tr("A watch   X favorite   Y language: {1}   B back", of));
		}
		else if (tab == SEARCH)
		{
			if (!found.items.empty() || found.load != NOT_YET) {
				const int y = HEAD + 52 + (recent ? RECENT_H : 0);
				drawList(found, y, (keyboard ? KEYS_Y - 4 : H - FOOT) - y, tr("Nothing found"));
				if (recent) bottom.fill(0, HEAD + 52, W, RECENT_H, BG);
				if (recent) bottom.label(16, HEAD + 52, tr("Recently watched"), 14, W - 32, DIM);
			}
			else
			{
				if (in) bottom.label(20, HEAD + 66, tr("The start of a channel's or category's name will do."), 16, W - 40, DIM);
				else bottom.label(20, HEAD + 66, tr("Type a channel's exact id to find it."), 16, W - 40, DIM);
				if (!in) bottom.label(20, HEAD + 92, tr("A category's name works too: minecraft"), 16, W - 40, DIM);
			}
			bottom.fill(0, HEAD, W, 52, BG);
			bottom.round(10, HEAD + 6, W - 20, 40, 8, CARD);
			if (keyboard) bottom.frame(10, HEAD + 44, W - 20, 2, 2, ACCENT);
			if (ask.text().empty()) bottom.label(22, HEAD + 14, in ? tr("Channel or category") : tr("Exact channel id, or a category"), 17, W - 44, FAINT);
			else bottom.text(22, HEAD + 12, keyboard ? marked(bottom.tail(ask.text(), 19, W - 70)) : bottom.tail(ask.text(), 19, W - 70), 19, INK);
			zone(0, HEAD, W, 52, [this] { keyboard = true; refresh(); });
			if (keyboard) drawKeyboard(ask, KEYS_Y, KEYS_ROW, tr("Search"), [this] { search(); });
			hint(keyboard ? ask.picking() ? tr("A choose   B back") : ask.spelling() ? tr("A type   B delete   X language   Y first word   Start search   L/R tabs") :
				recent && ask.text().empty() ? tr("A type   B to the list   X language   Y shift   Start search   L/R tabs") : tr("A type   B delete   X language   Y shift   Start search   L/R tabs") :
				recent ? tr("A watch   X favorite   Y clear this list   B type   L/R tabs") : tr("A watch   X favorite   B type again   L/R tabs"));
		}
		else if (accountOpen) drawAccount();
		else if (sub == GUIDE) { drawGuide(bottom, true); hint(tr("B back")); }
		else if (sub == ABOUT) { drawAbout(); hint(update == Update::Off ? tr("B back") : tr("A choose   B back")); }
		else
		{
			drawSettings(HEAD);
			hint(settingRow == QUALITY ? tr("Auto goes up to 480p on the RG DS, 720p30 on the RG DS Plus.") :
				settingRow == TOP_LIGHT || settingRow == BOTTOM_LIGHT ? lightShown[0] >= 0 ? tr("F+volume changes both screens at any time.") : tr("Not used on this handheld or this BananaOS.") :
				settingRow == MENU_MEMORY ? menuKnown ? tr("Takes back memory the home menu has finished with.") : tr("Not used on this handheld or this BananaOS.") : tr("Up/Down choose   Left/Right change   L/R tabs   F+Start quit"));
		}

		bottom.fill(0, 0, W, HEAD, BAR);
		// all as wide as each other; where a word is too long for that, each as its word needs
		int size = 17, most = 0, all = 0;
		for (;; size--)
		{
			most = all = 0;
			for (auto& n : names) { const int w = bottom.width(n, size, true); most = std::max(most, w); all += w; }
			if (all + TABS * 12 <= W || size == 11) break;
		}
		const int share = W / TABS, spare = (W - all) / TABS;
		for (int i = 0, x = 0; i < TABS; i++)
		{
			const int w = bottom.width(names[i], size, true), tw = most <= share - 28 ? share : w + spare, line = std::max(tw - 28, w + 4);
			bottom.label(x + 6, 8 + (17 - size) * 3 / 4, names[i], size, tw - 12, i == tab ? INK : FAINT, i == tab, 0);
			if (i == tab) bottom.fill(x + (tw - line) / 2, HEAD - 4, line, 4, ACCENT);
			zone(x, 0, tw, HEAD, [this, i] { setTab(i); });
			x += tw;
		}
	}

	void App::drawBottomWatch()
	{
		bottom.begin(BG);
		const int chatH = chatHeight(), barY = HEAD + chatH;
		if (view.empty())
			message(bottom, HEAD, chatH, chat.connected() ? tr("Waiting for chat") : paused ? tr("Paused") : tr("Connecting to chat"));
		else view.draw(bottom, 12, HEAD + 4, W - 24, chatH - 8);
		zone(0, HEAD, W, chatH, [this] { answer(); });
		if (!view.atEnd())
		{
			const char* s = tr("Newest ▼");
			int w = bottom.width(s, 15) + 28;
			bottom.round((W - w) / 2, barY - 44, w, 34, 10, {90, 68, 150, 255});
			bottom.text((W - w) / 2 + 14, barY - 39, s, 15, WHITE);
			zone((W - w) / 2 - 10, barY - 50, w + 20, 46, [this] { view.toEnd(); });
		}
		bottom.fill(0, 0, W, HEAD, BAR);
		int nw = bottom.width(viewers(now.viewers), 14);
		int x = bottom.text(14, 7, bottom.fit(now.name, 19, W - nw - 60), 19, INK, true);
		bottom.text(x + 12, 12, bottom.fit(now.game, 13, std::max(0, W - nw - x - 40)), 13, LILAC);
		bottom.text(W - nw - 14, 11, viewers(now.viewers), 14, DIM);

		if (writing)
		{
			// what's written, over the keyboard; the chat goes on above
			bottom.fill(0, barY, W, H - barY, BAR);
			std::string shut = tr("L Close");
			const int cw = bottom.width(shut, 15) + 20;
			bottom.round(8, barY + 3, W - cw - 24, 36, 8, BG);
			if (say.text().empty()) bottom.text(18, barY + 9, bottom.fit(sending ? std::string(tr("Sending")) : tr("Say something as {1}", account->name()), 15, W - cw - 50), 15, FAINT);
			else bottom.text(18, barY + 6, marked(bottom.tail(say.text(), 18, W - cw - 70)), 18, INK);
			bottom.round(W - cw - 8, barY + 3, cw, 36, 8, CARD);
			bottom.text(W - cw + 2, barY + 10, shut, 15, INK);
			zone(W - cw - 12, barY, cw + 12, 42, [this] { writing = false; });
			drawKeyboard(say, H - 5 * 42 + 1, 42, sending ? "…" : tr("Send"), [this] { send(); });
			return;
		}
		bottom.fill(0, barY, W, 52, BAR);
		const PlayState st = player.state();
		const bool stopped = paused || st == PlayState::Ended || st == PlayState::Error;
		auto v = player.variants();
		int c = player.current();
		std::string q = c >= 0 && c < (int)v.size() ? qualityName(v[c].name) : qualityName(store.set.quality);
		q.resize(std::min(q.size(), q.find(" (")));	// ("720p60 (source)")
		const bool fav = store.favorite(now.login);
		std::vector<Choice> all = {{stopped ? tr("A Play") : tr("A Pause"), INK, [this] { actWatch(Button::A); }},
			{"Y " + bottom.fit(q, 16, 180), INK, [this] { openQuality(); }},
			{fav ? "X ★" : "X ☆", fav ? ACCENT : INK, [this] { toggleFavorite(now.login); }},
			{"L ◀", INK, [this] { zap(-1); }}, {"R ▶", INK, [this] { zap(1); }}};
		if (account->available()) all.push_back({tr("Start Chat"), in ? INK : FAINT, [this] { openWriting(); }});
		all.push_back({tr("B Back"), INK, [this] { leave(); }});
		buttons(barY + 7, std::move(all));
		if (qualityOpen) drawQuality();
	}

	void App::drawQuality()
	{
		auto v = player.variants();
		const int n = (int)v.size() + 1, rh = std::min(42, (H - 90) / (n + 1)), h = (n + 1) * rh + 56, w = 340, x = (W - w) / 2, y = (H - h) / 2;
		bottom.fill(0, 0, W, H, {0, 0, 0, 150});
		zone(0, 0, W, H, [this] { qualityOpen = false; });
		bottom.round(x, y, w, h, 12, BAR);
		zone(x, y, w, h, nullptr);
		bottom.label(x + 18, y + 8, tr("Quality"), 18, w - 36, ACCENT, true);
		for (int i = 0; i < n; i++)
		{
			int ry = y + 40 + i * rh;
			if (i == qualitySel) bottom.round(x + 8, ry, w - 16, rh - 2, 7, FOCUS);
			std::string s = i == 0 ? tr("Auto") : qualityName(v[i - 1].name);
			// what the four small cores can't keep up with is said beforehand
			bool heavy = i > 0 && v[i - 1].height > 720;	// (720p60 kept up on both handhelds)
			bottom.text(x + 22, ry + (rh - 27) / 2, s, 17, INK);
			if (heavy) bottom.label(x + w / 2 - 10, ry + (rh - 21) / 2, tr("may stutter"), 13, w / 2 - 12, DIM, false, 1);
			zone(x, ry, w, rh, [this, i] { pickQuality(i); });
		}
		const int ry = y + 48 + n * rh;
		bottom.fill(x + 14, ry - 5, w - 28, 1, FAINT);
		if (qualitySel == n) bottom.round(x + 8, ry, w - 16, rh - 2, 7, FOCUS);
		const std::string left = "◀  " + sleepName() + "  ▶";
		const int lw = bottom.width(left, 16);
		bottom.text(x + w - 22 - lw, ry + (rh - 25) / 2, left, 16, ACCENT);
		bottom.label(x + 22, ry + (rh - 27) / 2, tr("Sleep timer"), 17, w - 54 - lw, INK);
		zone(x, ry, w, rh, [this, n] { qualitySel = n; changeSleep(1); });
	}
}
