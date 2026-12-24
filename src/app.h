#pragma once
#include "account.h"
#include "chat.h"
#include "chatview.h"
#include "gfx.h"
#include "helix.h"
#include "input.h"
#include "jobs.h"
#include "keyboard.h"
#include "levels.h"
#include "player.h"
#include "store.h"
#include "touch.h"
#include "twitch.h"
#include "update.h"
#include <array>

namespace app
{
	// The app itself: what's chosen, what's shown, and what a button or a finger does. All of it on the main thread;
	// Jobs, Chat, Player and ImageLoader do their waiting elsewhere.
	std::string explain(const std::string& error);	// an error's word from below, as a sentence for a person

	class App
	{
	public:
		App(Panel& top, Panel& bottom, Jobs& jobs, Jobs& aside, Player& player, Chat& chat, BottomPanel& light, Uint32 evChat);
		void start(const std::string& stateDir, const std::string& programDir);	// programDir: the folder of bin/twinana, with a / at its end
		void press(Button b, bool down);
		void pointer(Pointer::Kind kind, float x, float y);	// 0..1 across the bottom panel
		void lid(bool closed);
		void woke();
		void pictured(const std::string& url) { view.pictured(bottom, url); }	// (on the bottom panel)
		void chatNews() { chatWaiting = true; }
		void tick();	// time passing: repeats, scrolling, refreshes
		int waitMs() const;	// how long nothing will happen by itself
		void draw();	// the panels that changed
		void refresh() { top.dirty = bottom.dirty = true; }
		bool quit = false, restart = false;	// restart: quit, and begin again with the update

	private:
		enum Tab { LIVE, CATEGORIES, FAVORITES, SEARCH, SETTINGS, TABS };
		enum Load { NOT_YET, LOADING, READY, FAILED };
		enum Setting { ACCOUNT, LANGUAGE, QUALITY, STREAMS, CHAT_SIZE, EMOTES, PICTURE, COLORS, TOP_LIGHT, BOTTOM_LIGHT, MENU_SOUND, ALERTS, SLEEP, MENU_MEMORY, GUIDE, ABOUT, SETTING_ROWS };
		struct List
		{
			std::vector<Stream> items;
			Load load = NOT_YET;
			std::string error;
			int sel = 0, asked = 0;
			float scroll = 0, target = 0;
			Uint32 at = 0;
			std::string next;	// signed in: where the next page starts
			bool more = false;	// being fetched
			static List anew(int asked, Load load) { List l; l.asked = asked; l.load = load; return l; }
		};

		// loading
		void loadLive();
		void loadCategories();
		void openCategory(const Category& c);
		void loadFavorites();
		void search();
		void loadRecent();
		void fill(List& l, int asked, Page<Stream> p);
		void refreshTab(bool force);
		void loadMore();	// signed in: the next page, once the end of the list comes near

		// the sign-in
		enum class Login { None, Starting, Code, Expired, Failed };
		void openAccount();
		void beginLogin();
		void actAccount(Button b);
		void signOut();
		void accountChanged(bool in);
		void tickAccount(Uint32 t);
		void drawAccount();
		void drawQr();

		// writing in chat
		void openWriting();
		void send();
		void answer();
		void useKeyboards();
		std::string ownKeyboard() const;
		bool typing() const { return watching ? writing : tab == SEARCH && keyboard; }	// a keyboard is open
		bool typed(Keyboard& k, const std::function<bool()>& press);	// a press on one; true: its go key
		int chatHeight() const { return (writing ? 226 : H - 52) - HEAD_H; }
		static constexpr int HEAD_H = 44;

		// watching
		void watch(const List& from, int index);
		void watchOne(const Stream& s);
		void tune();
		void leave();
		void pause();
		void resume();
		void zap(int by);
		void openQuality();
		void pickQuality(int i);
		void refreshInfo();
		void osd(int ms = 4000) { osdUntil = SDL_GetTicks() + ms; top.dirty = true; }
		void toast(const std::string& s, int ms = 2000, std::function<void()> tap = nullptr);
		void drawToast(Panel& p, int y);
		void drawLevel();
		void setSleep(int minutes);	// 0: off
		void changeSleep(int by);
		int sleepLeft() const;	// minutes
		std::string sleepName() const;
		void tickSleep(Uint32 t);
		void tickLives(Uint32 t);	// has a favorite gone live?
		void toggleFavorite(const std::string& login);

		// input
		void act(Button b);	// a press, or a held direction again
		void actBrowse(Button b);
		void actWatch(Button b);
		void actKeyboard(Button b);
		void actWriting(Button b);
		bool keyboardPress(Keyboard& k, Button b);	// true: the go key
		void actSettings(Button b);
		void setTab(int t);
		void changeSetting(int row, int by);
		void toSetting(int row);
		void trimMenu();	// the home menu's unused memory, back to the system (menumem.h)
		void openSub(int page);	// GUIDE or ABOUT; 0: back to the settings
		void actSub(Button b);

		// the menu's sounds
		int menuVolume() const;
		void click(MenuSound::Kind k) { player.click(k, menuVolume()); }
		std::array<int, 15> place();	// where one is: a press that changes nothing of it makes no sound

		// a new version of the app
		enum class Update { Off, Idle, Looking, Latest, None, Found, Loading, Ready, Failed };
		void lookForUpdate(bool asked);
		void pressUpdate();	// what its row does now
		void drawAbout();
		void drawCredits();
		void drawGuide(Panel& p, bool watching);
		void loadEmotes();
		void changeLanguage(int by);	// the streams'
		void speak();	// the app's own language, as it's set
		int listHeight() const;	// the room for the list on screen
		List* list();	// the list on screen, nullptr on the pages without one
		const Stream* focused();
		Uint32 chosenFor(const std::string& what);	// how long that has been what's chosen, in ms
		bool flowing() const { return bottom.flows && light.on() && !shut; }	// a text flows, and someone may see it
		void moveTo(List& l, int sel);

		// drawing
		void drawTopBrowse();
		void drawTopWatch();
		void drawStatus(int y);
		void drawBottomBrowse();
		void drawBottomWatch();
		void drawList(List& l, int y, int h, const char* none);
		void drawCategories(int y, int h);
		void drawKeyboard(Keyboard& k, int y, int rowHeight, const char* go, std::function<void()> done);
		void drawSettings(int y);
		void drawRow(int y, bool on, const std::string& name, const std::string& value, std::function<void(int)> change, int from = HEAD_H, int to = H);
		void drawQuality();
		void hint(const std::string& s);
		void message(Panel& p, int y, int h, const std::string& s, const std::string& small = "");
		struct Zone { SDL_Rect r; std::function<void()> f; };
		void zone(int x, int y, int w, int h, std::function<void()> f) { zones.push_back({{x, y, w, h}, std::move(f)}); }
		struct Choice { std::string s; SDL_Color c; std::function<void()> f; };
		void buttons(int y, std::vector<Choice> all);

		Panel &top, &bottom;
		Jobs &jobs, &aside;	// aside: emotes and updates, so that a slow service holds up no list and no message
		Player& player;
		Chat& chat;
		BottomPanel& light;
		Brightness brightness;
		LevelKeys keys;
		Uint32 levelUntil = 0;	// the level a key has set stays on the top screen until then; 0: not shown
		int lightShown[2] = {-1, -1};	// percent, as the settings were last drawn
		Uint32 lightAt = 0;	// when they were last compared with what the panels have
		Uint32 evChat;
		Store store;
		std::string textCode = "en";	// the language the app speaks now

		int tab = LIVE;
		List live, inCategory, favorites, found;
		std::vector<Category> categories;
		Load catLoad = NOT_YET;
		std::string catError;
		int catSel = 0;
		float catScroll = 0, catTarget = 0;
		Uint32 catAt = 0;
		bool categoryOpen = false;
		Category category;
		Load catMore = NOT_YET;	// LOADING: the next page is being fetched
		std::string catNext;
		Keyboard ask;	// the search's
		bool keyboard = true, recent = false;	// recent: found holds the channels watched lately
		int settingRow = 0, sub = 0, aboutRow = 0;	// sub: GUIDE or ABOUT, open over the settings
		float setScroll = 0, setTarget = 0;
		int changes = 0;	// how often a setting has been changed

		std::string folder;	// the app's own, where it can update itself, or ""
		std::string helper;	// bin/menutrim
		bool menuKnown = false;	// it has been tried with this BananaOS on this handheld
		Update update = Update::Off;
		Release release;
		std::string updateError;
		std::shared_ptr<std::atomic<int>> updatePercent = std::make_shared<std::atomic<int>>(0);
		int percentShown = 0;
		Uint32 updateAt = 0;	// when to look by itself; 0: not

		std::shared_ptr<Account> account = std::make_shared<Account>();	// (shared with the workers' jobs)
		bool in = false, accountOpen = false, leaving = false, polling = false, validating = false;
		Login login = Login::None;
		Account::Code code;
		std::string loginError;
		Uint32 pollAt = 0, codeEndsAt = 0, validateAt = 0;
		std::vector<char> qr;	// size x size cells
		int qrSize = 0;
		Keyboard say;
		bool writing = false, sending = false, repeating = false;

		bool watching = false, paused = false, qualityOpen = false;
		int qualitySel = 0;
		Stream now;
		std::vector<Stream> around;	// the list it was opened from, for L and R
		int aroundAt = 0;
		ChatView view;
		Uint32 emotesAt = 0, emotesWait = 0;	// when to ask for the channel's other emotes; 0: not. How long till the next try
		std::shared_ptr<std::atomic<int>> emotesTurn = std::make_shared<std::atomic<int>>(0);	// (another: what's under way is for nobody now)
		std::shared_ptr<const Gathered> channels, everyones;	// what has come of them so far, and of those every channel has
		unsigned emotesShown = 0;	// from which services the chat has them
		bool chatWaiting = false;
		Uint32 chatDrawn = 0, osdUntil = 0, infoAt = 0;
		PlayState lastState = PlayState::Idle;
		bool lastAd = false;
		int lastSecond = -1;
		std::string chosen;	// what's chosen on the page: its long texts flow
		Uint32 chosenAt = 0;
		bool shut = false;	// the lid

		std::string toastText;
		std::function<void()> toastTap;	// what a tap on it does
		Uint32 toastUntil = 0;
		int sleepMinutes = 0;	// 0: no timer
		Uint32 sleepAt = 0;
		bool sleepSoon = false, slept = false;	// slept: the timer has stopped the stream
		LiveWatch lives;
		bool looking = false;
		int livesTurn = 0;	// another account or other favorites: a look begun before doesn't count
		Uint32 livesAt = 0, relistAt = 0;	// relistAt: after a sleep, when the list on screen is fetched anew; 0: it isn't
		int relists = 0;	// how often that's still tried: the Wi-Fi may take its time
		Battery battery;
		Uint32 batteryAt = 0;
		int minute = -1;

		Button held = Button::None;
		Uint32 heldAt = 0, repeatAt = 0, lastTick = 0;
		std::vector<Zone> zones;
		bool touching = false, dragging = false, onKeys = false;	// onKeys: the touch began on a keyboard
		std::string touched;	// who wrote the chat message under the finger as it came down
		int touchX = 0, touchY = 0, touchY0 = 0;
		float fling = 0;
		Uint32 touchedAt = 0;
	};
}
