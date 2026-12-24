// The parts that need no window, no network and no handheld: make test
#include "arabic.h"
#include "buffering.h"
#include "chat.h"
#include "emotes.h"
#include "flow.h"
#include "helix.h"
#include "hls.h"
#include "json.h"
#include "keyboard.h"
#include "lang.h"
#include "levels.h"
#include "menumem.h"
#include "pinyin.h"
#include "sha256.h"
#include "sound.h"
#include "store.h"
#include "touch.h"
#include "twitch.h"
#include "update.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <linux/input.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace app;
static int failed = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static void json()
{
	bool ok = false;
	Json j = Json::parse(R"({"a":[1,-2.5e1,true,null,"x\n\"\u00e9\ud83d\ude00"],"b":{}})", &ok);
	CHECK(ok);
	CHECK(j["a"].items.size() == 5);
	CHECK(j["a"].items[1].number == -25);
	CHECK(j["a"].items[4].str() == "x\n\"\xC3\xA9\xF0\x9F\x98\x80");
	CHECK(!j["missing"]["deeper"]);
	for (const char* bad : {"", "{", "[1,", "{\"a\"}", "\"abc", "tru", "[1] x", "\"\\u12", "{\"a\":\"\\"}) { Json::parse(bad, &ok); CHECK(!ok); }
	Json::parse(std::string(100000, '['), &ok);	// no endless descent
	CHECK(!ok);
	std::string odd = "a\"b\\c\n\x01";
	CHECK(Json::parse(Json::quote(odd)).str() == odd);
}

static void hls()
{
	auto v = parseMaster("#EXTM3U\n"
		"#EXT-X-MEDIA:TYPE=VIDEO,GROUP-ID=\"audio_only\",NAME=\"audio_only\",AUTOSELECT=NO\n"
		"#EXT-X-STREAM-INF:BANDWIDTH=160000,CODECS=\"mp4a.40.2\",VIDEO=\"audio_only\"\nhttps://x/a.m3u8\n"
		"#EXT-X-MEDIA:TYPE=VIDEO,GROUP-ID=\"480p30\",NAME=\"480p\"\n"
		"#EXT-X-STREAM-INF:BANDWIDTH=1427999,RESOLUTION=852x480,CODECS=\"avc1.4D401F,mp4a.40.2\",VIDEO=\"480p30\",FRAME-RATE=30.000\nhttps://x/480.m3u8\n"
		"#EXT-X-MEDIA:TYPE=VIDEO,GROUP-ID=\"chunked\",NAME=\"1080p60 (source)\"\r\n"
		"#EXT-X-STREAM-INF:BANDWIDTH=6000000,RESOLUTION=1920x1080,CODECS=\"avc1.64002A,mp4a.40.2\",VIDEO=\"chunked\",FRAME-RATE=60.000\r\nhttps://x/src.m3u8\r\n"
		"#EXT-X-STREAM-INF:BANDWIDTH=3422999,RESOLUTION=1280x720,VIDEO=\"720p60\",FRAME-RATE=60.000\nhttps://x/720.m3u8\n"
		"#EXT-X-STREAM-INF:BANDWIDTH=1,RESOLUTION=1x1,VIDEO=\"evil\"\nfile:///etc/passwd\n");
	CHECK(v.size() == 4);
	CHECK(v[0].name == "1080p60 (source)" && v[0].url == "https://x/src.m3u8");
	CHECK(v[1].name == "720p60" && v[1].height == 720);
	CHECK(v[3].audioOnly());
	CHECK(v[chooseVariant(v, "auto", 480)].height == 480);
	CHECK(v[chooseVariant(v, "auto", 720)].height == 480);	// 720p60 is too much for auto
	CHECK(v[chooseVariant(v, "720", 480)].height == 720);
	CHECK(v[chooseVariant(v, "1080p60 (source)", 480)].height == 1080);
	CHECK(v[chooseVariant(v, "720p30", 480)].height == 720);	// not here by that name: by its height
	CHECK(v[chooseVariant(v, "160", 480)].height == 480);	// nothing that small: the smallest
	CHECK(v[chooseVariant(v, "audio", 480)].audioOnly());
	CHECK(chooseVariant({}, "auto", 480) == -1);
	CHECK(chooseVariant({v[0]}, "auto", 480) == 0);	// a channel with its source only
	CHECK(chooseVariant({v[3]}, "auto", 480) == 0);

	Playlist p = parseMedia("#EXTM3U\n#EXT-X-TARGETDURATION:6\n#EXT-X-MEDIA-SEQUENCE:100\n"
		"#EXT-X-DATERANGE:ID=\"stitched-ad-1\",CLASS=\"twitch-stitched-ad\",START-DATE=\"2026-12-23T09:00:02.000Z\",DURATION=4.000\n"
		"#EXT-X-PROGRAM-DATE-TIME:2026-12-23T09:00:00.000Z\n#EXTINF:2.000,live\nhttps://x/1.ts\n"
		"#EXT-X-DISCONTINUITY\n#EXTINF:2.000,\nhttps://x/2.ts\n#EXTINF:2.000,\nhttps://x/3.ts\n"
		"#EXT-X-DISCONTINUITY\n#EXTINF:2.000,live\nhttps://x/4.ts\n#EXTINF:2.0,Amazon|1\nhttps://x/5.ts\n");
	CHECK(p.valid && !p.ended && p.segments.size() == 5 && p.target == 6);
	CHECK(p.segments[0].seq == 100 && p.segments[4].seq == 104);
	CHECK(!p.segments[0].discontinuity && p.segments[1].discontinuity && !p.segments[2].discontinuity && p.segments[3].discontinuity);
	CHECK(!p.segments[0].ad && p.segments[1].ad && p.segments[2].ad && !p.segments[3].ad && p.segments[4].ad);
	CHECK(parseMedia("#EXTM3U\n#EXT-X-MAP:URI=\"https://x/i.mp4\"\n#EXTINF:2,\nhttps://x/1.mp4\n#EXT-X-ENDLIST\n").segments[0].map == "https://x/i.mp4");
	CHECK(parseMedia("#EXTM3U\n#EXT-X-ENDLIST\n").ended);
	CHECK(!parseMedia("<html>").valid);
}

static void chat()
{
	ChatMessage m;
	bool ping = false;
	CHECK(!parseChatLine("PING :tmi.twitch.tv", m, ping) && ping);
	CHECK(parseChatLine("@badges=moderator/1;color=#1E90FF;display-name=\xED\x95\x9C\xEA\xB8\x80;emotes=25:3-7/emotesv2_ab:9-10;id=abc;mod=1;subscriber=1 "
		":u!u@u.tmi.twitch.tv PRIVMSG #ch :\xEC\x95\x88\xEB\x85\x95 Kappa :) end", m, ping));
	CHECK(m.name == "\xED\x95\x9C\xEA\xB8\x80" && m.login == "u" && m.color == "#1E90FF" && m.moderator && m.subscriber && m.id == "abc");
	CHECK(m.parts.size() == 5);
	CHECK(m.parts[1].emote == "25" && m.parts[1].text == "Kappa");
	CHECK(m.parts[3].emote == "emotesv2_ab" && m.parts[3].text == ":)");
	CHECK(m.parts[4].text == " end");
	// places outside the text, back to front, or an id that isn't one: the text is still all there
	for (const char* e : {"25:0-99", "25:3-1", "../x:0-1", "25:", ":0-1", "25:a-b", "25:0-0,0-0"})
	{
		CHECK(parseChatLine(std::string("@emotes=") + e + " :u!u@u PRIVMSG #c :hey", m, ping));
		std::string all;
		for (auto& p : m.parts) all += p.text;
		CHECK(all == "hey");
	}
	CHECK(parseChatLine(":u!u@u PRIVMSG #c :\001ACTION waves\001", m, ping) && m.action && m.parts[0].text == "waves");
	CHECK(parseChatLine("@ban-duration=1 :tmi.twitch.tv CLEARCHAT #c :bad", m, ping) && m.kind == ChatMessage::Clear && m.login == "bad");
	CHECK(parseChatLine("@target-msg-id=zz :tmi.twitch.tv CLEARMSG #c :x", m, ping) && m.kind == ChatMessage::Delete && m.id == "zz");
	CHECK(parseChatLine("@system-msg=A\\ssubscribed :tmi.twitch.tv USERNOTICE #c", m, ping) && m.parts[0].text == "A subscribed");
	for (const char* l : {"", "@", ":", "@a=b", ":x", "PRIVMSG", ":tmi.twitch.tv 001 j :Welcome", "@x :y PRIVMSG #c :"}) CHECK(!parseChatLine(l, m, ping));
}

static void twitch()
{
	auto p = parseStreams(R"({"data":{"streams":{"edges":[{"cursor":"c1","node":{"title":"T","viewersCount":5,"previewImageURL":"https://p/{width}x{height}.jpg",)"
		R"("game":null,"broadcaster":{"login":"abc","displayName":"","profileImageURL":null}}},{"cursor":"c2","node":{"broadcaster":{"login":"../x"}}},{"node":null}],)"
		R"("pageInfo":{"hasNextPage":true}}}})", nullptr);
	CHECK(p.error.empty() && p.items.size() == 1);
	CHECK(p.items[0].name == "abc" && p.items[0].live && p.items[0].game.empty());
	CHECK(previewUrl(p.items[0], 320, 180).rfind("https://p/320x180.jpg?t=", 0) == 0);
	CHECK(parseStreams(R"({"errors":[{"message":"failed integrity check"}],"data":{"streams":null}})", nullptr).error == "failed integrity check");
	CHECK(!parseStreams("<html>", nullptr).error.empty());
	auto u = parseChannels(R"({"data":{"users":[{"login":"on","displayName":"On","stream":{"title":"x","viewersCount":1}},null,{"login":"off","displayName":"Off","stream":null}]}})");
	CHECK(u.items.size() == 2 && u.items[0].live && !u.items[1].live);
	CHECK(validLogin("a_1") && !validLogin("") && !validLogin("A") && !validLogin("a b") && !validLogin(std::string(26, 'a')));
}

static void store()
{
	char dir[] = "/tmp/twinana-test-XXXXXX";
	if (!mkdtemp(dir)) { CHECK(false); return; }
	{
		Store s;
		s.load(dir);
		CHECK(s.set.quality == "auto" && s.favorites.empty());
		CHECK(s.set.menuVolume == -1 && s.set.moreEmotes && s.set.updates && s.set.menuMemory);
		s.set.menuMemory = false;
		s.set.menuVolume = 40;
		s.set.moreEmotes = s.set.updates = false;
		s.set.quality = "480";
		s.set.chatSize = 20;
		s.save();
		s.toggle("aaa");
		s.toggle("bbb");
		s.toggle("aaa");
		s.toggle("ccc");
	}
	{
		std::ofstream(std::string(dir) + "/favorites.txt", std::ios::app) << "NOT VALID\nbbb\n";
		Store s;
		s.load(dir);
		CHECK(s.set.quality == "480" && s.set.chatSize == 20 && !s.set.menuMemory && !s.set.updates && s.set.menuVolume == 40);
		CHECK(s.favorites.size() == 2 && s.favorites[0] == "ccc" && s.favorite("bbb"));
	}
	for (const char* f : {"/settings.conf", "/favorites.txt"}) unlink((std::string(dir) + f).c_str());
	rmdir(dir);
}

// A stream decoded as fast as it can be, its sound coming `lag` after its pictures: it has to start, and get to its end
static bool playsThrough(int fps, int64_t lag, int64_t heldAtStart, size_t picturesAtStart)
{
	const int64_t END = 20000000, FRAME = 1000000 / fps, SOUND = 21333;
	int64_t picture = 0, sound = 0, held = heldAtStart;
	size_t pictures = picturesAtStart;
	bool playing = false, ever = false;
	int64_t due = 0;
	auto play = [&](int64_t t) {	// time passes: sound and pictures are used up
		held -= t;
		for (due += t; due >= FRAME; due -= FRAME)
			if (pictures) pictures--;
		if (held <= 0) { held = 0; playing = false; }
	};
	for (long steps = 0; picture < END; steps++)
	{
		if (steps > 100000 || pictures > 90) return false;
		if (sound + lag <= picture) { sound += SOUND; held += SOUND; if (held >= PREBUFFER) playing = ever = true; continue; }
		Room r = roomForPicture(pictures, playing, true, held, false);
		if (r == Room::Wait) { if (!playing) return false; play(20000); }	// (nothing playing makes no room: stuck for good)
		else if (r == Room::DropOldest) pictures--;
		else { pictures++; picture += FRAME; }
	}
	return ever;
}

// The same against a clock, with a screen that looks for pictures only every `ui` ms and once stands still for four
// seconds. Returns how often the sound ran dry, which it must not: the pictures wait for the sound, never the reverse
static int timesDry(int fps, int64_t lag, int64_t ui)
{
	const int64_t END = 60000000, FRAME = 1000000 / fps, SOUND = 21333, TICK = 10000;
	std::deque<int64_t> pictures;
	int64_t picture = 0, sound = 0, held = 0, time = 0;
	bool playing = false;
	int dry = 0;
	while (picture < END && dry < 1000)
	{
		Room r = Room::Take;
		if (sound + lag <= picture)
		{
			sound += SOUND;
			held += SOUND;
			if (held >= PREBUFFER) playing = true;
		}
		else if ((r = roomForPicture(pictures.size(), playing, true, held, playing && pictures.size() > 1 && pictures[1] <= sound - held)) == Room::DropOldest) pictures.pop_front();
		else if (r == Room::Take) { pictures.push_back(picture); picture += FRAME; }
		if (r != Room::Wait) continue;	// (decoding is faster than playing: no time to speak of)
		time += TICK;
		if (!playing) return 1000;
		if (time / ui != (time - TICK) / ui && (time < 5000000 || time > 9000000))
			while (!pictures.empty() && pictures.front() <= sound - held) pictures.pop_front();
		held -= std::min(held, TICK);
		if (!held) { playing = false; dry++; }
	}
	return dry;
}

static void buffering()
{
	for (int fps : {24, 25, 30, 50, 60})
		for (int lag : {0, 100, 300, 500, 700, 1000, 1400, 1600, 2500})
			for (int held : {0, 350, 790})
				for (size_t pictures : {0, 23, 24, 60, 90}) CHECK(playsThrough(fps, lag * 1000, held * 1000, pictures));
	for (int fps : {30, 60})
		for (int lag : {0, 200, 500, 700})
			for (int ui : {10, 50, 100, 200}) CHECK(timesDry(fps, lag * 1000, ui * 1000) == 0);
	CHECK(roomForPicture(24, true, true, 500000, false) == Room::Wait && roomForPicture(24, true, true, 200000, false) == Room::Take);
	CHECK(roomForPicture(90, true, true, 0, false) == Room::Wait && roomForPicture(24, true, false, 0, false) == Room::Wait && roomForPicture(90, false, true, 0, false) == Room::DropOldest);
}

// typed as on a Korean keyboard; '<' is the delete key
static std::string hangul(const std::u32string& keys)
{
	Hangul h;
	for (char32_t c : keys)
		if (c == U'<') h.erase();
		else if (c < 128) h.plain(std::string(1, (char)c));
		else h.letter(c);
	return h.text();
}

static void korean()
{
	CHECK(hangul(U"ㅎㅏㄴㄱㅡㄹ") == "한글");
	CHECK(hangul(U"ㅇㅏㄴㄴㅕㅇㅎㅏㅅㅔㅇㅛ") == "안녕하세요");
	CHECK(hangul(U"ㅎㅏㄴㅏ") == "하나" && hangul(U"ㅇㅣㅆㅓㅇㅛ") == "이써요" && hangul(U"ㅇㅣㅆㅇㅓㅇㅛ") == "있어요");
	CHECK(hangul(U"ㄷㅏㄹㄱ") == "닭" && hangul(U"ㄷㅏㄹㄱㅣ") == "달기" && hangul(U"ㄷㅏㄹㄱㅇㅣ") == "닭이");
	CHECK(hangul(U"ㅇㅗㅐ") == "왜" && hangul(U"ㅇㅜㅣ") == "위" && hangul(U"ㅇㅡㅣㅅㅏ") == "의사" && hangul(U"ㅇㅝㄴ") == "원");
	CHECK(hangul(U"ㅇㅓㅄㄷㅏ") == "없다" && hangul(U"ㅇㅓㅂㅅㄷㅏ") == "없다" && hangul(U"ㅇㅓㅂㅅㅓ") == "업서");
	CHECK(hangul(U"ㅃㅏㄹㄹㅣ") == "빨리" && hangul(U"ㅏㅃㅏ") == "ㅏ빠" && hangul(U"ㅇㅏㅃㅏ") == "아빠");
	CHECK(hangul(U"ㅋㅋㅋ") == "ㅋㅋㅋ" && hangul(U"ㅠㅠ") == "ㅠㅠ" && hangul(U"ㅇㅋ") == "ㅇㅋ" && hangul(U"ㅎㅏㅎㅎㅎ") == "핳ㅎㅎ");
	CHECK(hangul(U"ㅎㅏㄴ a1") == "한 a1" && hangul(U"ㅗㅏㄱ") == "ㅘㄱ");
	// the delete key goes back a letter within the syllable, then a character
	CHECK(hangul(U"ㄷㅏㄹㄱ<") == "달" && hangul(U"ㄷㅏㄹㄱ<<") == "다" && hangul(U"ㄷㅏㄹㄱ<<<") == "ㄷ" && hangul(U"ㄷㅏㄹㄱ<<<<") == "" && hangul(U"<") == "");
	CHECK(hangul(U"ㅇㅘ<") == "오" && hangul(U"ㅎㅏㄴㄱㅡㄹ<<<<") == "" && hangul(U"ㅎㅏㄴㄱㅡㄹ<<<ㄱㅜㄱ") == "한국");

}

static void keyboard()
{
	Keyboard k;
	auto find = [&](const std::string& out) { for (size_t i = 0; i < k.keys().size(); i++) if (k.keys()[i].out == out) return (int)i; return -1; };
	auto kind = [&](Keyboard::Kind w) { for (size_t i = 0; i < k.keys().size(); i++) if (k.keys()[i].kind == w) return (int)i; return -1; };
	// each character by its own key, as a finger would; a capital through shift
	auto type = [&](const std::string& s) {
		for (size_t i = 0; i < s.size();)
		{
			size_t n = i + 1;
			while (n < s.size() && (s[n] & 0xC0) == 0x80) n++;
			const std::string c = s.substr(i, n - i);
			i = n;
			int key = find(c);
			if (key < 0) { k.toggleShift(); key = find(c); }
			if (key < 0) { k.press(kind(Keyboard::Symbols)); key = find(c); }
			if (key < 0) { printf("no key for %s\n", c.c_str()); return false; }
			k.press(key);
			while (kind(Keyboard::Shift) < 0 && k.keys()[kind(Keyboard::Symbols)].label == "ABC") k.press(kind(Keyboard::Symbols));
		}
		return true;
	};
	auto typed = [&](const char* lang, const std::string& s) { k.use(lang, ""); k.clear(); k.most = 500; bool ok = type(s) && k.text() == s; if (!ok) printf("%s: %s, not %s\n", lang, k.text().c_str(), s.c_str()); return ok; };

	CHECK(k.language() == "en" && k.second().empty() && kind(Keyboard::Toggle) < 0);
	k.press(find("h")); k.toggleShift(); k.press(find("I")); k.press(find("i"));	// (shift is for one letter)
	CHECK(k.text() == "hIi" && !k.shifted());
	k.nextScript();	// no second language yet: the page to pick one from
	CHECK(k.picking() && k.keys().size() == Keyboard::languages().size() && !k.go() && !k.picking() && k.text() == "hIi");
	k.nextScript();
	k.press(find("ko"));
	CHECK(!k.picking() && k.language() == "ko" && k.second() == "ko" && k.keys()[kind(Keyboard::Toggle)].label == "English");
	for (const char* c : {"ㅎ", "ㅏ", "ㄴ"}) k.press(find(c));
	CHECK(k.text() == "hIi한" && k.press(kind(Keyboard::Go)) && !k.press(find("ㄱ")) && k.text() == "hIi한ㄱ");
	k.most = 5;
	k.press(find("ㅏ")); k.press(find("1"));
	CHECK(k.text() == "hIi한ㄱ" && countChars(k.text()) == 5);
	k.nextScript();
	CHECK(k.language() == "en" && k.second() == "ko" && k.keys()[kind(Keyboard::Toggle)].label == "한국어");
	k.press(kind(Keyboard::Languages)); k.press(find("en"));
	CHECK(k.language() == "en" && k.second() == "ko");
	k.press(kind(Keyboard::Toggle));
	CHECK(k.language() == "ko");
	k.use("en", "nonsense");
	CHECK(k.language() == "en" && k.second().empty());
	k.use("nonsense", "ru");
	CHECK(k.language() == "en" && k.second() == "ru");

	CHECK(typed("en", "Don't_stop, me 24/7!") && typed("es", "¿Qué tal, señor? ¡Ñandú!") && typed("pt", "Coração, não é útil. Àquilo") && typed("fr", "Ça, c'est où? Œuvre dès Noël, ex æquo, L'Haÿ"));
	CHECK(typed("de", "Grüße, Äpfel & Öl für 5€") && typed("it", "Perché no? È così, più giù") && typed("fi", "Hyvää yötä, Åke-setä! ÄÖ_ 7") && typed("pl", "Zażółć gęślą jaźń. ŁÓDŹ") && typed("tr", "Işık, İğde ğüşöç ıI, kâğıt, rüzgâr 7, Âlâ"));
	CHECK(typed("ru", "Съешь ещё этих мягких булок, Ёж") && typed("uk", "Їжак, ґанок, Єва з'їла і") && typed("ar", "مرحبا، كيف الحال؟ أهلا لا إ آ ئ ؤ"));
	CHECK(typed("th", "สวัสดีครับ ที่นี่กำลังเล่นเกม ๒๕ ฿ญี่ปุ่น") && typed("ja", "こんにちは、ケームヲ。！？w「」・") && typed("vi", "ăâđêôơư ĂĐ"));

	// letters that change
	k.use("ja", ""); k.clear();
	k.press(find("か")); k.press(kind(Keyboard::Mark));
	CHECK(k.text() == "が");
	k.press(find("は")); k.press(kind(Keyboard::Mark)); k.press(kind(Keyboard::Mark));
	CHECK(k.text() == "がぱ");
	k.toggleShift(); k.press(find("ツ")); k.press(kind(Keyboard::Mark)); k.press(find("ウ"));	// (katakana stays till it's put away)
	CHECK(k.text() == "がぱッウ" && k.shifted() && nextKana(U'ウ') == U'ゥ' && nextKana(U'ゥ') == U'ヴ' && nextKana(U'ヴ') == U'ウ' && nextKana(U'ん') == U'ん' && nextKana(U'a') == U'a');
	k.use("vi", ""); k.clear();
	int tones = 0;
	for (auto& key : k.keys()) tones += key.kind == Keyboard::Mark;
	const int tone = kind(Keyboard::Mark);
	k.press(tone);	// (nothing to stand on)
	k.press(find("t")); k.press(tone);
	k.press(find("i")); k.press(find("ê")); k.press(tone); k.press(find("n")); k.press(find("g"));
	CHECK(tones == 5 && k.text() == "tiếng");
	CHECK(withTone(U'ê', 4) == U'ệ' && withTone(U'ệ', 0) == U'ế' && withTone(U'ế', 0) == U'ê' && withTone(U'Ư', 1) == U'Ừ' && withTone(U'y', 3) == U'ỹ' && withTone(U'b', 2) == U'b' && withTone(U'o', 9) == U'o');

	// a tone from behind the consonants a word can end in; and none where there's no vowel before them
	k.clear();
	for (const char* c : {"t", "i", "ê", "n", "g"}) k.press(find(c));
	k.press(tone);
	CHECK(k.text() == "tiếng" && (k.press(tone), k.text() == "tiêng") && (k.press(find("t")), k.press(tone), k.text() == "tiêngt"));
	auto toned = [](std::string s, int tone) { addTone(s, tone); return s; };
	CHECK(toned("cua", 2) == "của" && toned("ngươi", 1) == "người" && toned("noi", 0) == "nói" && toned("mơi", 0) == "mới" && toned("nay", 1) == "này" && toned("qua", 1) == "quà" && toned("gia", 1) == "già");
	CHECK(toned("hoa", 1) == "hòa" && toned("hoan", 1) == "hoàn" && toned("ngoai", 1) == "ngoài" && toned("quyên", 1) == "quyền" && toned("Quôc", 0) == "Quốc" && toned("gi", 1) == "gì" && toned("giêng", 0) == "giếng" && toned("cưa", 2) == "cửa");
	CHECK(toned("xin chao", 1) == "xin chào" && toned("tiếng", 4) == "tiệng" && toned("hòan", 1) == "hoan" && toned("", 1).empty() && toned("ng", 1) == "ng" && toned("a b", 1) == "a b" && toned("MUA", 0) == "MÚA" && toned("다", 1) == "다");
	// katakana is still there after the page of signs
	k.use("ja", ""); k.clear(); k.toggleShift();
	k.press(kind(Keyboard::Symbols)); k.press(find("?")); k.press(kind(Keyboard::Symbols));
	CHECK(k.shifted() && find("カ") >= 0 && k.text() == "?" && nextKana(U'ガ') == U'ヵ' && nextKana(U'ヵ') == U'カ' && nextKana(U'ヶ') == U'ケ' && nextKana(U'ゖ') == U'け');

	// Chinese by its sound: the words take the digits' row, and go away with the last letter
	auto letters = [&](const char* s) { for (; *s; s++) k.press(find(std::string(1, *s))); };
	auto first = [&] { return k.keys()[0].kind == Keyboard::Word ? k.keys()[0].label : ""; };
	k.use("zh-cn", ""); k.clear(); k.most = 50;
	CHECK(find("1") == 0 && kind(Keyboard::Word) < 0 && !k.spelling());
	letters("ni"); CHECK(k.text() == "ni" && k.spelling() && first() == "你" && kind(Keyboard::More) >= 0 && find("1") >= 0 && k.keys()[find("1")].kind == Keyboard::Word);
	letters("hao"); CHECK(first() == "你好" && k.keys()[k.chosen].out == "o");
	k.press(0); CHECK(k.text() == "你好" && !k.spelling() && k.keys()[0].label == "1");
	letters("woxihuanni"); CHECK(first() == "我" || first() == "我喜欢");
	for (int i = 0; i < 4 && k.spelling(); i++) k.press(0);
	CHECK(k.text() == "你好我喜欢你");
	letters("zh"); CHECK(first() == "这"); k.erase(); k.erase(); CHECK(k.text() == "你好我喜欢你" && k.keys()[0].label == "1");
	letters("hao"); k.press(find("！")); letters("hao"); k.press(kind(Keyboard::Space)); k.press(kind(Keyboard::Space));	// (a sign and the space take the first)
	CHECK(k.text() == "你好我喜欢你好！好 ");
	k.clear(); letters("shi");
	const std::string page = first();
	k.press(kind(Keyboard::More)); CHECK(first() != page && k.keys()[k.chosen].kind == Keyboard::Word);
	k.toggleShift(); CHECK(k.text() == page && !k.spelling());	// (Y: the very first)
	letters("lol"); CHECK(k.press(kind(Keyboard::Go)) && k.text() == page + "lol" && !k.spelling());	// (sent as it's typed)
	k.clear(); letters("vvv"); CHECK(!first().empty()); k.press(0); CHECK(k.text() == "vvv" && !k.spelling());	// no such word
	k.clear(); letters("ni"); k.press(kind(Keyboard::Languages)); CHECK(k.picking() && k.text() == "ni"); k.closePicker();
	k.clear(); letters("ni"); k.insert("@someone "); CHECK(k.text() == "ni@someone " && k.keys()[0].label == "1");
	k.clear(); k.most = 3; letters("nihao"); CHECK(k.text() == "nih"); k.press(0); CHECK(k.text() == "你h");
	// words whose characters have several readings, and letters that can be parted in more than one way
	k.most = 50;
	auto best = [&](const char* s) { k.clear(); letters(s); const std::string w = first(); k.clear(); return w; };
	CHECK(best("yinyue") == "音乐" && best("yinhang") == "银行" && best("shuijiao") == "睡觉" && best("chongxin") == "重新" && best("shoudu") == "首都" && best("liaojie") == "了解" && best("pianyi") == "便宜");
	CHECK(best("kanguo") == "看" && best("hengui") == "很" && best("taigui") == "太" && best("bugui") == "不" && best("en") == "嗯" && best("fo") == "佛" && best("difang") == "地方");
	CHECK(best("xian") == "现" && best("fangan").size() == 6 && best("lvse") == "绿色" && best("dizhi") == "地址" && best("woaini") == "我爱你" && best("tiananmen") == "天安门" && best("nv") == "女" && best("zh") == "这");
	letters("woxihuankanzhegezhubodezhibo"); CHECK(k.text() == "woxihuankanzhegezhubodezhibo");	// (as long as the box takes)
	k.clear(); letters("woxihuankanzhegezhubo");
	while (k.spelling()) k.press(0);
	CHECK(k.text() == "我喜欢看这个主播");
	k.clear(); letters("haha"); k.chosen = kind(Keyboard::Go); CHECK(k.press(k.chosen) && k.keys()[k.chosen].kind == Keyboard::Go);
	k.clear(); letters("haha"); k.insert("@a "); CHECK(k.keys()[k.chosen].out == "a");
	// a touch meant for a key of the page before
	k.clear(); letters("haha");
	const Keyboard::Key n = k.keys()[find("n")], word = k.keys()[0];
	k.press(0); CHECK(k.keys()[k.find(n)].out == "n" && k.find(word) < 0 && !k.press(k.find(word)) && k.text() == "哈哈");
	k.use("zh-hant", ""); k.clear(); k.most = 50; CHECK(best("yinyue") == "音樂" && best("chongqing") == "重慶" && best("ganjing") == "乾淨" && best("wanguo").size() == 3 && best("nimen") == "你們");
	letters("women"); CHECK(first() == "我們"); k.press(0); letters("shuo"); CHECK(first() == "說"); k.press(0); CHECK(k.text() == "我們說");
	k.clear(); letters("taiwan"); CHECK(first() == "台灣" || first() == "臺灣"); k.clear();

	// on another page the same key stays chosen, or one at the same place
	k.use("en", "ko");
	for (auto& l : Keyboard::languages())
	{
		if (l == "en") continue;
		k.use("en", l);
		for (auto w : {Keyboard::Toggle, Keyboard::Languages, Keyboard::Symbols, Keyboard::Space, Keyboard::Delete, Keyboard::Go})
		{
			k.chosen = kind(w);
			bool ok = true;
			for (int i = 0; i < 2; i++) { k.nextScript(); ok = ok && k.keys()[k.chosen].kind == w; }
			for (int i = 0; i < 2; i++) { k.press(kind(Keyboard::Symbols)); ok = ok && k.keys()[k.chosen].kind == Keyboard::Symbols; }
			CHECK(ok);
		}
		k.chosen = find("g");
		const auto was = k.keys()[k.chosen];
		k.nextScript();
		const auto& is = k.keys()[k.chosen];
		CHECK(is.row == was.row && is.x < was.x + was.w && was.x < is.x + is.w);
	}

	// on every page of every language: keys inside the width and none over another; from any key every direction leads to
	// a key, and none is out of reach
	auto sound = [&] {
		bool ok = k.keys().back().row == Keyboard::ROWS - 1;
		for (size_t i = 0; i < k.keys().size(); i++)
		{
			auto& a = k.keys()[i];
			ok = ok && a.x > -.01f && a.x + a.w < 10.01f && a.w > .5f && (a.kind == Keyboard::Go || !a.label.empty());
			if (i && k.keys()[i - 1].row == a.row) ok = ok && k.keys()[i - 1].x + k.keys()[i - 1].w < a.x + .01f;
			else if (i) ok = ok && a.row == k.keys()[i - 1].row + 1;
		}
		std::vector<bool> seen(k.keys().size());
		std::vector<int> todo = {0};
		seen[0] = true;
		while (!todo.empty())
		{
			int from = todo.back();
			todo.pop_back();
			for (auto d : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
			{
				k.chosen = from;
				k.move(d.first, d.second);
				if (k.chosen >= 0 && k.chosen < (int)seen.size() && !seen[k.chosen]) { seen[k.chosen] = true; todo.push_back(k.chosen); }
			}
		}
		return ok && std::count(seen.begin(), seen.end(), true) == (long)seen.size();
	};
	CHECK(Keyboard::languages().size() == 18);
	for (auto& l : Keyboard::languages())
	{
		k.use(l, "");
		CHECK(k.language() == l && sound());
		k.toggleShift(); CHECK(sound());
		k.press(kind(Keyboard::Symbols)); CHECK(sound() && find("_") >= 0 && find("7") >= 0);
		k.press(kind(Keyboard::Languages)); CHECK(sound() && k.picking());
		k.closePicker();
	}
}

static void texts(const std::string& dir)
{
	auto write = [&](const char* name, const char* text) { std::ofstream(dir + "/" + name) << text; };
	CHECK(nearest("de", {"en", "de"}) == "de" && nearest("pt-br", {"en", "pt"}) == "pt" && nearest("pt", {"en", "pt-br"}) == "pt-br" && nearest("zh-hant", {"zh-cn", "zh-hant"}) == "zh-hant");
	CHECK(nearest("xx", {"en"}).empty() && nearest("", {"en"}).empty() && nearest("en", {}).empty());
	write("de.tsv", "# x\n#: language = Deutsch\n#: decimal = ,\nOff\tAus\r\n{1} and {2} more\t{2} mehr als {1}\nEmpty\t\nnothing\n");
	write("pt-br.tsv", "#: language = Português (Brasil)\n#: ten thousands = 만\nOff\tDesligado\n");
	write("notes.txt", "Off\tNo\n");
	write("en.tsv", "#: language = Mine\nOff\tNo\n");
	write("sv.tsv", "\xEF\xBB\xBF#: language = Svenska\r\n#: decimal = ,\r\nOff\tAv\r\n");	// (as an editor on a PC may write it)
	write("nl.tsv", "\n#: language = Nederlands\n");
	findLanguages(dir);
	CHECK(uiLanguages().size() == 5 && uiLanguages()[0].name == "English" && uiLanguages()[1].name == "Deutsch" && uiLanguages()[2].name == "Nederlands" && uiLanguages()[3].name == "Português (Brasil)" && uiLanguages()[4].name == "Svenska");
	CHECK(useLanguage("sv") == "sv" && tr("Off") == std::string("Av") && count(1500) == "1,5K");
	Pinyin none;
	CHECK(!none.load(dir) && none.look("ni").empty() && !none.load(dir + "/not there"));
	useLanguage("en");
	CHECK(count(0) == "0" && count(999) == "999" && count(1000) == "1.0K" && count(45949) == "45.9K" && count(999949) == "999.9K" && count(999950) == "1.0M" && count(1234567) == "1.2M");
	CHECK(useLanguage("de") == "de" && count(45949) == "45,9K" && count(12) == "12" && tr("Off") == std::string("Aus") && tr("On") == std::string("On") && tr("Empty") == std::string("Empty") && tr("{1} and {2} more", "{2}", "7") == "7 mehr als {2}");
	CHECK(useLanguage("pt") == "pt-br" && count(9999) == "9999" && count(45949) == "4.6만" && count(1234567) == "123.5만" && tr("Off") == std::string("Desligado") && useLanguage("fr") == "en" && tr("Off") == std::string("Off") && tr("{1} min", "5") == "5 min" && count(45949) == "45.9K");
#ifdef TWINANA_TEST_HOOKS
	write("card.conf", "# language = fi\ntheme = dark\nlanguage = xx\n language =  \"de\" \r\nlanguages = it\n");
	setenv("TWINANA_TEST_SYSTEM", (dir + "/card.conf").c_str(), 1);
	CHECK(systemLanguage() == "de" && useLanguage("") == "de" && tr("Off") == std::string("Aus"));
#endif
	// the user's own folder: its lines go first, the app's fill what it hasn't, and it can bring a language
	const std::string own = dir + "/own";
	mkdir(own.c_str(), 0755);
	write("own/de.tsv", "Off\tNicht an\n");
	write("own/pl.tsv", "#: language = Polski\nOff\tWył.\n");
	findLanguages(dir, own);
	CHECK(uiLanguages().size() == 6 && useLanguage("de") == "de" && tr("Off") == std::string("Nicht an") && tr("{1} and {2} more", "2", "7") == "7 mehr als 2" && count(1500) == "1,5K");
	CHECK(uiLanguages()[1].name == "Deutsch" && useLanguage("pl") == "pl" && tr("Off") == std::string("Wył.") && useLanguage("sv") == "sv" && tr("Off") == std::string("Av"));
	findLanguages(dir, dir + "/not there");
	CHECK(uiLanguages().size() == 5 && useLanguage("de") == "de" && tr("Off") == std::string("Aus"));
	for (auto n : {"own/de.tsv", "own/pl.tsv"}) unlink((dir + "/" + n).c_str());
	rmdir(own.c_str());
	useLanguage("en");
	for (auto n : {"en.tsv", "sv.tsv", "nl.tsv", "de.tsv", "pt-br.tsv", "notes.txt", "card.conf"}) unlink((dir + "/" + n).c_str());
}

// BananaOS turns the bottom panel's light off for a port: the app turns it on, whatever the launcher made of it
static void bottomLight(const std::string& dir)
{
	auto write = [&](const char* name, const std::string& text) { std::ofstream(dir + "/" + name) << text; };
	auto read = [&](const char* name) { std::ifstream f(dir + "/" + name); return std::string(std::istreambuf_iterator<char>(f), {}); };
	mkdir((dir + "/backlight0").c_str(), 0755);
	const std::string light = dir + "/backlight0";
	write("backlight0/bl_power", "4"); write("backlight-bottom", light + "\n"); write("panel-off", light + "\nDSI-1\n");
	auto there = [&] { return access((dir + "/panel-off").c_str(), F_OK) == 0; };
	{
		BottomPanel p; p.run = dir; p.sys = dir + "/";
		p.init();
		CHECK(p.on() && read("backlight0/bl_power") == "0" && !there());
		p.set(false); CHECK(!p.on() && read("backlight0/bl_power") == "4" && read("panel-off") == light + "\n");
		p.set(true); CHECK(p.on() && read("backlight0/bl_power") == "0" && !there());
		p.set(false);
	}
	CHECK(read("backlight0/bl_power") == "0" && !there());	// (lit again when the app ends)
	// a file that names something else, and none at all (a computer): nothing is written
	write("backlight0/bl_power", "4"); write("backlight-bottom", "/etc/../" + light + "\n");
	{ BottomPanel p; p.run = dir; p.sys = dir + "/"; p.init(); CHECK(p.on()); p.set(false); p.set(true); }
	CHECK(read("backlight0/bl_power") == "4");
	unlink((dir + "/backlight-bottom").c_str());
	{ BottomPanel p; p.run = dir; p.sys = dir + "/"; p.init(); CHECK(p.on()); }
	CHECK(read("backlight0/bl_power") == "4");
	unlink((light + "/bl_power").c_str()); rmdir(light.c_str());
}

// The panels' brightness from Settings, in tens of a percent, with BananaOS's own file for the next start
static void brightness(const std::string& dir)
{
	auto write = [&](const char* name, const std::string& text) { std::ofstream(dir + "/" + name) << text; };
	auto read = [&](const char* name) { std::ifstream f(dir + "/" + name); return std::string(std::istreambuf_iterator<char>(f), {}); };
	Brightness b; b.sysDir = dir; b.store = dir + "/kept";
	CHECK(!b.present(Brightness::TOP) && b.percent(Brightness::TOP) == -1 && !b.step(Brightness::TOP, 1));	// (a computer)
	CHECK(access(b.store.c_str(), F_OK) != 0);
	for (auto n : {"/backlight0", "/backlight1"}) mkdir((dir + n).c_str(), 0755);
	for (int max : {255, 100, 1023, 4095})
	{
		for (auto n : {"backlight0", "backlight1"}) { write((std::string(n) + "/max_brightness").c_str(), std::to_string(max)); write((std::string(n) + "/brightness").c_str(), std::to_string(max * 43 / 100)); }
		write("kept", "430 430\n");
		for (int want : {50, 60, 70, 80, 90, 100, 100}) { CHECK(b.step(Brightness::TOP, 1)); CHECK(b.percent(Brightness::TOP) == want); }
		CHECK(read("backlight1/brightness") == std::to_string(max) + "\n" && read("kept") == "1000 430\n");
		CHECK(b.percent(Brightness::BOTTOM) == (max * 43 / 100 * 1000 / max + 5) / 10);
		for (int want : {40, 30, 20, 10, 10}) { CHECK(b.step(Brightness::BOTTOM, -1)); CHECK(b.percent(Brightness::BOTTOM) == want); }
		CHECK(b.percent(Brightness::TOP) == 100 && read("kept") == "1000 100\n");
		write("backlight0/brightness", std::to_string(max / 20));	// (F + volume goes lower: from 5% to 10%, either way)
		CHECK(b.step(Brightness::BOTTOM, -1) && b.percent(Brightness::BOTTOM) == 10);
		write("backlight0/brightness", std::to_string(max / 20));
		CHECK(b.step(Brightness::BOTTOM, 1) && b.percent(Brightness::BOTTOM) == 10);
	}
	// the level a key has set, for the top screen: only what is written while the app runs
	LevelKeys k; k.path = dir + "/osd";
	auto osd = [&](const std::string& text) { usleep(12000); write("osd.new", text); rename((dir + "/osd.new").c_str(), k.path.c_str()); };
	osd("volume 50\n"); CHECK(!k.pressed() && k.percent == -1); CHECK(!k.pressed());
	osd("volume 55\n"); CHECK(k.pressed() && k.volume && k.percent == 55); CHECK(!k.pressed());
	osd("volume 55\n"); CHECK(k.pressed() && k.percent == 55);	// (at an end the same again)
	osd("brightness 8\n"); CHECK(k.pressed() && !k.volume && k.percent == 8);
	osd("volume 0\n"); CHECK(k.pressed() && k.volume && k.percent == 0);
	for (auto t : {"", "volume", "volume x", "volume 101", "volume -1", "contrast 5"}) { osd(t); CHECK(!k.pressed() && k.percent == 0); }
	unlink(k.path.c_str()); CHECK(!k.pressed());
	osd("volume 10\n"); CHECK(k.pressed() && k.percent == 10);
	LevelKeys none; none.path = dir + "/osd2"; CHECK(!none.pressed()); std::ofstream(none.path) << "volume 5"; CHECK(none.pressed() && none.percent == 5);
	unlink(k.path.c_str()); unlink(none.path.c_str());
	for (auto n : {"/backlight0", "/backlight1"}) { for (auto f : {"/brightness", "/max_brightness"}) unlink((dir + n + f).c_str()); rmdir((dir + n).c_str()); }
	unlink(b.store.c_str());
}

static void remembered(const std::string& dir)
{
	{
		Store s;
		s.load(dir);
		CHECK(!s.set.light && s.set.alerts && s.set.keyboard.empty() && s.set.text.empty() && s.recent.empty());
		s.set.light = true; s.set.alerts = false; s.set.keyboard = "ja"; s.set.keyboard2 = "ja"; s.set.quality = "480"; s.set.text = "pt-br";
		s.save();
		s.toggle("some_one");
		for (int i = 0; i < 25; i++) s.watched("chan" + std::to_string(i));
		s.watched("chan10"); s.watched("chan10");
	}
	Store s;
	s.load(dir);
	CHECK(s.set.light && !s.set.alerts && s.set.keyboard == "ja" && s.set.keyboard2 == "ja" && s.set.quality == "480" && s.set.text == "pt-br" && s.favorite("some_one"));
	CHECK(s.recent.size() == 20 && s.recent[0] == "chan10" && s.recent[1] == "chan24" && std::count(s.recent.begin(), s.recent.end(), "chan10") == 1);
	s.forgetWatched();
	s.set.keyboard = "en"; s.set.keyboard2 = ""; s.save();	// picked: X on a German handheld
	{ Store e; e.load(dir); CHECK(e.set.keyboard == "en"); }
	std::ofstream(dir + "/settings.conf") << "quality=auto\nkeyboard=en\nkeyboard2=\n";	// (what 0.3.0 leaves there: no keyboard was picked)
	Store n;
	n.load(dir);
	CHECK(n.recent.empty() && n.favorite("some_one") && n.set.keyboard.empty());
	unlink((dir + "/settings.conf").c_str()); unlink((dir + "/favorites.txt").c_str()); rmdir(dir.c_str());
}

static void news()
{
	CHECK(parseTime("1970-01-02T00:00:01Z") == 86401 && parseTime("2026-12-23T06:02:50Z") == 1798005770 && !parseTime("") && !parseTime("yesterday"));
	CHECK(upFor(1000, 1000 + 59 * 60) == "59m" && upFor(1000, 1000 + 125 * 60) == "2h 05m" && upFor(0, 99999).empty() && upFor(2000, 1000).empty() && upFor(1, 1798005770).empty());
	auto on = [](const char* l, long long at) { Stream s; s.login = l; s.live = at > 0; s.started = at; return s; };
	LiveWatch w;
	CHECK(w.look({on("a", 5), on("b", 0)}).empty());	// who's on already isn't news
	auto f = w.look({on("a", 5), on("b", 9)});
	CHECK(f.size() == 1 && f[0].login == "b");
	CHECK(w.look({on("a", 0), on("b", 9)}).empty() && w.look({on("a", 5), on("b", 9)}).empty());	// gone for a moment, the same stream again
	CHECK(w.look({on("a", 50)}).size() == 1);
	// one just made a favourite isn't news if it's on already, and is once it comes on later
	w.added("e"); w.added("g");
	CHECK(w.look({on("a", 50), on("e", 3), on("g", 0)}).empty() && w.look({on("e", 4), on("g", 6)}).size() == 2);
	w.added("h"); w.removed("h");	// (followed all the same)
	CHECK(w.look({on("h", 8)}).size() == 1);
	w.reset();
	CHECK(w.look({on("c", 7)}).empty() && w.look({on("c", 7), on("d", 8)}).size() == 1);

	CHECK(mentions("hey @Banana_User, hi", "banana_user") && mentions("banana_user", "banana_user") && mentions("ㅎㅇ @banana_user님", "banana_user") && mentions("xbanana_user banana_user", "banana_user"));
	CHECK(!mentions("banana_user2 hi", "banana_user") && !mentions("my_banana_user", "banana_user") && !mentions("banana", "banana_user") && !mentions("anything", ""));
}

static void fingers()
{
	std::string got;
	Fingers f;
	auto out = [&](Pointer::Kind k, int x, int y) { got += (k == Pointer::Down ? "D" : k == Pointer::Up ? "U" : "M") + std::to_string(x) + "," + std::to_string(y) + " "; };
	auto abs = [&](int code, int v) { f.event(EV_ABS, code, v, out); };
	auto syn = [&] { f.event(EV_SYN, SYN_REPORT, 0, out); };
	auto down = [&](int slot, int x, int y) { abs(ABS_MT_SLOT, slot); abs(ABS_MT_TRACKING_ID, 7 + slot); abs(ABS_MT_POSITION_X, x); abs(ABS_MT_POSITION_Y, y); };
	auto up = [&](int slot) { abs(ABS_MT_SLOT, slot); abs(ABS_MT_TRACKING_ID, -1); };
	auto is = [&](const char* s) { bool ok = got == s; if (!ok) printf("fingers: %s\n", got.c_str()); got.clear(); return ok; };
	down(0, 1, 2); f.event(EV_KEY, BTN_TOUCH, 1, out); abs(ABS_X, 1); syn(); abs(ABS_MT_POSITION_X, 5); syn(); syn(); up(0); f.event(EV_KEY, BTN_TOUCH, 0, out); syn();
	CHECK(is("D1,2 M5,2 U5,2 "));
	// two thumbs: the second down before the first is up; the first then lifts, or comes down again in the same place
	down(0, 10, 10); syn(); down(1, 20, 20); syn(); up(0); syn(); up(1); syn();
	CHECK(is("D10,10 U10,10 D20,20 U20,20 "));
	down(1, 20, 20); syn(); abs(ABS_MT_SLOT, 0); abs(ABS_MT_TRACKING_ID, 9); syn(); abs(ABS_MT_SLOT, 1); abs(ABS_MT_POSITION_X, 21); syn(); up(1); syn(); up(0); syn();
	CHECK(is("D20,20 U20,20 D10,10 U10,10 "));
	// both in one report; one up as the other comes down; a new finger in a slot nobody was seen to leave
	down(0, 1, 1); down(1, 2, 2); syn(); up(1); down(0, 3, 3); syn(); up(0); syn();
	CHECK(is("D1,1 U1,1 D2,2 U2,2 D3,3 U3,3 "));
	// a screen for one finger
	f = Fingers(); f.slots = false;
	f.event(EV_KEY, BTN_TOUCH, 1, out); abs(ABS_X, 4); abs(ABS_Y, 5); syn(); abs(ABS_Y, 6); syn(); f.event(EV_KEY, BTN_TOUCH, 0, out); syn();
	CHECK(is("D4,5 M4,6 U4,6 "));
	// (one without slots names the finger again in every report)
	for (int y : {5, 6, 6}) { f.event(EV_KEY, BTN_TOUCH, 1, out); abs(ABS_MT_TRACKING_ID, 3); abs(ABS_MT_POSITION_X, 4); abs(ABS_MT_POSITION_Y, y); syn(); }
	f.event(EV_KEY, BTN_TOUCH, 0, out); syn();
	CHECK(is("D4,5 M4,6 M4,6 U4,6 "));
}

static void helix()
{
	CHECK(!parseHelixStreams("").error.empty() && !parseHelixStreams("{\"error\":\"x\"}").error.empty() && parseHelixStreams("{\"data\":[]}").error.empty());
	auto p = parseHelixStreams(R"({"data":[{"user_id":"5","user_login":"abc","user_name":"","viewer_count":7,"thumbnail_url":""},{"user_login":"no good"}],"pagination":{"cursor":"zz"}})");
	CHECK(p.items.size() == 1 && p.items[0].name == "abc" && p.items[0].viewers == 7 && p.next == "zz" && previewUrl(p.items[0], 10, 20).find("live_user_abc-10x20.jpg") != std::string::npos);
	HttpResult r;
	CHECK(!parseSaid(r).empty());
	r.status = 429; CHECK(parseSaid(r) == "too_fast");
	r.status = 200; CHECK(!parseSaid(r).empty());
	r.body = R"({"data":[{"is_sent":true,"drop_reason":null}]})"; CHECK(parseSaid(r).empty());
	r.body = R"({"data":[{"is_sent":false,"drop_reason":{"code":"slow_mode","message":"m"}}]})"; CHECK(parseSaid(r) == "slow_mode");
}

// a text too long for its place: at rest, once round, at rest again
static void flows()
{
	const int whole = 720, round = 1500 + 10000;	// 72 in a second
	Flow f = Flow::at(0, whole, 72); CHECK(f.off == 0 && f.next == 1500);
	f = Flow::at(1499, whole, 72); CHECK(f.off == 0 && f.next == 1);
	f = Flow::at(1500, whole, 72); CHECK(f.off == 1 && f.next == 33);
	CHECK(Flow::at(2500, whole, 72).off == 72 && Flow::at(6500, whole, 72).off == 360);
	f = Flow::at(round, whole, 72); CHECK(f.off == 0 && f.next == 1500);
	CHECK(Flow::at(round + 2500, whole, 72).off == 72);
	int last = 0, most = 0;
	for (int ms = 1500; ms < round; ms++) { int o = Flow::at(ms, whole, 72).off; if (o < last || o - last > 1) most = 1000; last = o; most = std::max(most, o); }
	CHECK(most == 719);	// (never back, never by more than one, to the end)
	for (int w : {-5, 0, 1, 2}) for (uint32_t ms : {0u, 1500u, 1501u, 1530u, 4000000000u, 4294967295u}) { f = Flow::at(ms, w, 45); CHECK(f.off >= 0 && f.off <= 1 && f.next > 0); }
}

// the menu's sounds: as loud as asked, over what's there, never past the loudest, and over soon
static void sounds()
{
	auto heard = [](MenuSound& s, int n = 512, int16_t under = 0) {
		std::vector<int16_t> o((size_t)n * 2, under);
		s.mix(o.data(), n);
		return o;
	};
	auto peak = [](const std::vector<int16_t>& o) { int p = 0; for (int x : o) p = std::max(p, std::abs(x)); return p; };
	for (int k = 0; k < MenuSound::KINDS; k++)
	{
		const auto& w = MenuSound::wave((MenuSound::Kind)k);
		CHECK(w.size() > 1000 && w.size() < MenuSound::RATE / 5);
		CHECK(std::abs(w.front()) < .01f && std::abs(w.back()) < .01f);	// (no click where it begins and ends)
		float most = 0, jump = 0;
		for (size_t i = 0; i < w.size(); i++) { most = std::max(most, std::abs(w[i])); if (i) jump = std::max(jump, std::abs(w[i] - w[i - 1])); }
		CHECK(most > .1f && most < .45f && jump < .15f);
		int whole[3];
		for (int v = 0; v < 3; v++) { MenuSound s; s.play((MenuSound::Kind)k, v * 50); whole[v] = peak(heard(s, 9600)); CHECK(peak(heard(s)) == 0); }
		CHECK(whole[0] == 0 && whole[1] > 1000 && std::abs(whole[2] - 2 * whole[1]) < 5);
	}
	MenuSound s;
	s.play(MenuSound::Choose, 100);
	auto o = heard(s, 4000, 32767);
	CHECK(peak(o) <= 32768 && *std::min_element(o.begin(), o.end()) > 0);
	MenuSound a, b;	// in pieces as at once
	a.play(MenuSound::Back, 60);
	b.play(MenuSound::Back, 60);
	std::vector<int16_t> one = heard(a, 7000), many;
	for (int i = 0; i < 7; i++) { auto p = heard(b, 1000); many.insert(many.end(), p.begin(), p.end()); }
	CHECK(one == many);
	for (int i = 0; i < 50; i++) s.play(MenuSound::Move, 100);
	CHECK(peak(heard(s)) <= 32768);
}

static void updates(const std::string& dir)
{
	auto sum = [](const std::string& s, size_t piece) { Sha256 h; for (size_t i = 0; i < s.size(); i += piece) h.add(s.data() + i, std::min(piece, s.size() - i)); return h.hex(); };
	CHECK(sum("", 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	CHECK(sum("abc", 1) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	CHECK(sum("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 9) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
	const std::string million(1000000, 'a');
	for (size_t piece : {1u, 63u, 64u, 65u, 1000000u}) CHECK(sum(million, piece) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

	CHECK(compareVersions("0.5.0", "0.5.0") == 0 && compareVersions("0.10.0", "0.9.9") > 0 && compareVersions("0.5", "0.5.1") < 0 && compareVersions("1.0.0", "0.99.99") > 0);
	const std::string x(64, 'a');
	auto json = [&](const std::string& tag, const std::string& name, const std::string& more, const std::string& url = "https://github.com/x/y/z.zip") {
		return "{\"tag_name\":\"" + tag + "\",\"draft\":false,\"assets\":[{\"name\":\"notes.txt\"},{\"name\":\"" + name + "\",\"size\":28,\"browser_download_url\":\"" + url + "\"" + more + "}]}";
	};
	const std::string digest = ",\"digest\":\"sha256:" + x + "\"";
	Release r;
	CHECK(parseRelease(json("v0.5.1", "Twinana-0.5.1-aarch64.zip", digest), r) && r.version == "0.5.1" && r.size == 28 && r.sha256 == x && r.url == "https://github.com/x/y/z.zip");
	Release none;
	CHECK(!parseRelease(json("v0.5.1", "Twinana-0.5.1-aarch64.zip", ""), none));	// no checksum: not taken
	CHECK(!parseRelease(json("v0.5.1", "Twinana-0.5.0-aarch64.zip", digest), none) && !parseRelease(json("v0.5.1", "Twinana-0.5.1-aarch64.zip", digest, "http://x/z.zip"), none));
	for (const char* t : {"", "v", "../0.5", "0..5", "0.5.1-beta", ".5", "5.", "0.5.1/x"}) CHECK(!parseRelease(json(t, std::string("Twinana-") + (*t == 'v' ? t + 1 : t) + "-aarch64.zip", digest), none));
	CHECK(!parseRelease("", none) && !parseRelease("[]", none) && !parseRelease("{\"message\":\"Not Found\"}", none) && none.version.empty());

	const std::string own = dir + "/twinana", wait = own + "/.update";
	auto there = [](const std::string& p) { return access(p.c_str(), F_OK) == 0; };
	for (const std::string& d : {own, own + "/bin", wait, wait + "/Twinana"}) mkdir(d.c_str(), 0755);
	CHECK(appFolder(own + "/bin/").empty());	// (no launch.sh: a build by itself)
	std::ofstream(own + "/launch.sh") << "exec bin/twinana\n";
	std::ofstream(own + "/VERSION") << "0.5.0\n";
	CHECK(appFolder(own + "/bin/").empty());	// (0.5.0's, which wouldn't put an update in place)
	std::ofstream(own + "/launch.sh") << "[ -s \"$D/.update/ready\" ]\n";
	CHECK(appFolder(own + "/bin/") == own && appFolder(own + "/bin") == own);
	unlink((own + "/VERSION").c_str());
	CHECK(appFolder(own + "/bin/").empty());
	CHECK(appFolder("").empty() && appFolder("/").empty() && appFolder("/bin/").empty() && appFolder("/usr/bin/").empty() && appFolder(own).empty());
	CHECK(!updateReady(own) && !updateReady(""));
	std::ofstream(wait + "/Twinana/VERSION") << "0.5.1\n";
	std::ofstream(wait + "/Twinana/put.sh") << "#\n";
	CHECK(!updateReady(own));	// (a download that was cut short, or a delete)
	std::ofstream(wait + "/ready") << "0.5.0\n";
	CHECK(updateReady(own));
	tidyUpdate(own);
	CHECK(updateReady(own));
	unlink((wait + "/Twinana/put.sh").c_str());
	CHECK(!updateReady(own));
	tidyUpdate(own);
	CHECK(!there(wait) && there(own + "/launch.sh") && there(own + "/bin"));
	tidyUpdate("");
	unlink((own + "/launch.sh").c_str());
	rmdir((own + "/bin").c_str()); rmdir(own.c_str());
}

// words from right to left where SDL_ttf can't shape them. The answers are read from their end, as they're drawn
static void turned()
{
	CHECK(turnedRound("") == "" && turnedRound("\u05E9\u05DC\u05D5\u05DD") == "\u05DD\u05D5\u05DC\u05E9");	// shalom
	CHECK(turnedRound("\u0645\u0628\u0627\u0634\u0631") == "\uFEAE\uFEB7\uFE8E\uFE92\uFEE3");	// mubashir: beginning, middle, end, beginning, end
	CHECK(turnedRound("\u062F\u0627\u0631") == "\uFEAD\uFE8D\uFEA9");	// dar: none joins the next
	CHECK(turnedRound("\u0644\u0627") == "\uFEFB" && turnedRound("\u0628\u0644\u0627") == "\uFEFC\uFE91" && turnedRound("\u0627\u0644\u0625") == "\uFEF9\uFE8D");	// lam and alef
	CHECK(turnedRound("\u0628\u064E\u0628") == "\uFE90\uFE91\u064E");	// a mark doesn't part them, and stays behind its letter
	CHECK(turnedRound("\u0628\u200C\u0628") == "\uFE8F\uFE8F" && turnedRound("\u0628\u0640\u0628") == "\uFE90\u0640\uFE91");
	CHECK(turnedRound("\u0621\u0628") == "\uFE8F\uFE80" && turnedRound("\u06AF\u06CC") == "\uFBFD\uFB94" && turnedRound("\xD8") != "x");
}

// the home menu's memory: which handheld, which program (a made-up system)
static void menuMemory(const std::string& dir)
{
	const std::string r = dir + "/sys";
	for (const char* d : {"", "/etc", "/etc/banana", "/proc", "/proc/220", "/proc/99", "/proc/31", "/proc/self"}) mkdir((r + d).c_str(), 0755);
	auto is = [&](const char* board, const char* os) {
		std::ofstream(r + "/etc/banana/board") << board << "\n";
		std::ofstream(r + "/etc/banana/version") << os << "\n";
		return menuMemoryKnown(r);
	};
	CHECK(is("rgds-plus", "0.8.1") && is("rgds-plus", "0.7.0") && is("rgds-plus", "0.8.0"));
	CHECK(!is("rgds", "0.8.1") && !is("rgds-plus", "0.8.2") && !is("rgds-plus", "0.8.10") && !is("", "") && !menuMemoryKnown(dir + "/nowhere"));
	CHECK(symlink("/usr/bin/banana-ui", (r + "/proc/220/exe").c_str()) == 0 && symlink("/usr/bin/banana-ui-session", (r + "/proc/99/exe").c_str()) == 0 && symlink("/usr/bin/banana-ui", (r + "/proc/self/exe").c_str()) == 0);
	std::ofstream(r + "/proc/220/status") << "Name:\tbanana-ui\nVmHWM:\t  320000 kB\nVmRSS:\t  128008 kB\n";
	CHECK(menuPids(r) == std::vector<int>{220} && menuPids(dir + "/nowhere").empty());
	CHECK(residentKb(220, r) == 128008 && residentKb(99, r) == -1 && residentKb(1, r) == -1);
	for (const char* f : {"/proc/220/exe", "/proc/99/exe", "/proc/self/exe", "/proc/220/status", "/etc/banana/board", "/etc/banana/version"}) unlink((r + f).c_str());
	for (const char* d : {"/proc/220", "/proc/99", "/proc/31", "/proc/self", "/proc", "/etc/banana", "/etc", ""}) rmdir((r + d).c_str());
}

static void emotes()
{
	EmoteSet s;
	parse7tv(R"({"id":"g","emotes":[{"id":"01A","name":"Clap","flags":0,"data":{"animated":true,"host":{"files":[{"width":96,"height":32}]}}},)"
		R"({"id":"01B","name":"Snow","flags":1,"data":{"animated":false}},{"id":"../x","name":"evil"},{"id":"01C","name":"two words"},{"id":"01D"}]})", s);
	CHECK(s.size() == 2 && s["Clap"]->small == "https://cdn.7tv.app/emote/01A/1x_static.png" && s["Clap"]->big == "https://cdn.7tv.app/emote/01A/2x_static.png" && s["Clap"]->wide == 3 && !s["Clap"]->over);
	CHECK(s["Snow"]->small == "https://cdn.7tv.app/emote/01B/1x.png" && s["Snow"]->over && s["Snow"]->wide == 1);
	parseBttv(R"([{"id":"5f","code":":ditto:","width":56,"height":28},{"id":"60","code":"w!","modifier":true},{"id":"61","code":"Clap"}])", s);
	CHECK(s.size() == 3 && s[":ditto:"]->big == "https://cdn.betterttv.net/emote/5f/2x.png" && s[":ditto:"]->wide == 2 && s["Clap"]->wide == 3);	// (the first of a name stays)
	parseBttv(R"({"id":"x","channelEmotes":[{"id":"62","code":"Own"}],"sharedEmotes":[{"id":"63","code":"Shared"}]})", s);
	CHECK(s.count("Own") && s.count("Shared"));
	parseFfz(R"({"default_sets":[3],"sets":{"3":{"emoticons":[{"id":9,"name":"Z","width":33,"height":30,"urls":{"1":"a","2":"b"}},{"id":10,"name":"One","urls":{"1":"a"}},{"id":11,"name":"fx","modifier":true}]},"4":{"emoticons":[{"id":12,"name":"NotMine"}]}}})", s);
	CHECK(s["Z"]->big == "https://cdn.frankerfacez.com/emote/9/2" && s["One"]->big == "https://cdn.frankerfacez.com/emote/10/1" && !s.count("fx") && !s.count("NotMine"));
	parseFfz(R"({"room":{"set":7},"sets":{"7":{"emoticons":[{"id":13,"name":"Room"}]}}})", s);
	CHECK(s.count("Room"));
	const size_t n = s.size();
	for (auto parse : {parse7tv, parseBttv, parseFfz}) for (const char* b : {"", "[]", "{}", "null", "<html>", "[1,\"x\"]", "{\"emotes\":5,\"sets\":[1]}"}) parse(b, s);
	CHECK(s.size() == n);

	auto part = [](const char* t, const char* e = "") { ChatPart p; p.text = t; p.emote = e; return p; };
	auto split = [&](std::vector<ChatPart> p) { findEmotes(p, s); std::string o; for (auto& x : p) o += (x.more ? "<" : x.emote.empty() ? "[" : "{") + x.text + (x.more ? ">" : x.emote.empty() ? "]" : "}"); return o; };
	CHECK(split({part("hi Clap you")}) == "[hi ]<Clap>[ you]");
	CHECK(split({part("Clap")}) == "<Clap>" && split({part("Clap Snow")}) == "<Clap>[ ]<Snow>" && split({part("  Clap  ")}) == "[  ]<Clap>[  ]");
	CHECK(split({part("clap Clap, xClap Clapx")}) == "[clap Clap, xClap Clapx]");
	CHECK(split({part("a "), part("Clap", "25"), part(" Z")}) == "[a ]{Clap}[ ]<Z>");	// (Twitch's own stays Twitch's)
	CHECK(split({part("")}).size() <= 2 && split({}).empty());
	std::vector<ChatPart> twice = {part("x Clap")};
	findEmotes(twice, s); findEmotes(twice, s);
	CHECK(twice.size() == 2 && twice[1].more);
}

int main()
{
	const char* assets = getenv("TWINANA_ASSETS");
	Keyboard::wordsIn(std::string(assets ? assets : "assets") + "/pinyin");
	json(); buffering(); korean(); keyboard(); fingers(); news(); helix(); flows(); sounds(); emotes();
	char dir[] = "/tmp/twinana-unit-XXXXXX";
	if (mkdtemp(dir)) { texts(dir); bottomLight(dir); brightness(dir); updates(dir); menuMemory(dir); turned(); remembered(dir); }
	else CHECK(!"a folder for the test");
	 hls(); chat(); twitch(); store();
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
