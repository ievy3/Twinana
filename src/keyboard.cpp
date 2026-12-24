#include "keyboard.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace app
{
	namespace
	{
		const std::u32string CHO = U"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ", JUNG = U"ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ",
			JONG = U"ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";
		// two letters that make one: vowels first, then finals
		struct Pair { char32_t a, b, both; };
		const Pair PAIRS[] = {{U'ㅗ', U'ㅏ', U'ㅘ'}, {U'ㅗ', U'ㅐ', U'ㅙ'}, {U'ㅗ', U'ㅣ', U'ㅚ'}, {U'ㅜ', U'ㅓ', U'ㅝ'}, {U'ㅜ', U'ㅔ', U'ㅞ'}, {U'ㅜ', U'ㅣ', U'ㅟ'},
			{U'ㅡ', U'ㅣ', U'ㅢ'}, {U'ㄱ', U'ㅅ', U'ㄳ'}, {U'ㄴ', U'ㅈ', U'ㄵ'}, {U'ㄴ', U'ㅎ', U'ㄶ'}, {U'ㄹ', U'ㄱ', U'ㄺ'}, {U'ㄹ', U'ㅁ', U'ㄻ'},
			{U'ㄹ', U'ㅂ', U'ㄼ'}, {U'ㄹ', U'ㅅ', U'ㄽ'}, {U'ㄹ', U'ㅌ', U'ㄾ'}, {U'ㄹ', U'ㅍ', U'ㄿ'}, {U'ㄹ', U'ㅎ', U'ㅀ'}, {U'ㅂ', U'ㅅ', U'ㅄ'}};
		char32_t join(char32_t a, char32_t b)
		{
			for (auto& p : PAIRS)
				if (p.a == a && p.b == b) return p.both;
			return 0;
		}
		const Pair* split(char32_t both)
		{
			for (auto& p : PAIRS)
				if (p.both == both) return &p;
			return nullptr;
		}
		int at(const std::u32string& in, char32_t c) { size_t i = in.find(c); return i == std::u32string::npos ? -1 : (int)i; }

		// ---- the languages' keys ----

		// keys that change the letter before them instead of typing one
		constexpr char32_t KANA = 0xE000, TONE = 0xE001;	// (the five tones: TONE..TONE + 4)

		struct Language
		{
			const char *code, *name;
			std::u32string rows[4], upper[4];	// no upper rows: no shift key
			char32_t comma = U',', stop = U'.';
			bool sticks = false;	// shift stays on till it's pressed again
			bool spelled = false;	// its letters make words (pinyin.h)
		};
		const std::u32string DIGITS = U"1234567890";
		const Language LANGUAGES[] = {
			{"en", "English", {DIGITS, U"qwertyuiop", U"asdfghjkl_", U"zxcvbnm'"}, {DIGITS, U"QWERTYUIOP", U"ASDFGHJKL-", U"ZXCVBNM\""}},
			{"ko", "한국어", {DIGITS, U"ㅂㅈㄷㄱㅅㅛㅕㅑㅐㅔ", U"ㅁㄴㅇㄹㅎㅗㅓㅏㅣ?", U"ㅋㅌㅊㅍㅠㅜㅡ"}, {DIGITS, U"ㅃㅉㄸㄲㅆㅛㅕㅑㅒㅖ", U"ㅁㄴㅇㄹㅎㅗㅓㅏㅣ!", U"ㅋㅌㅊㅍㅠㅜㅡ"}},
			{"ja", "日本語", {U"あいうえおかきくけこさしすせそ", U"たちつてとなにぬねのはひふへほ", U"まみむめもらりるれろやゆよわん", U"をー〜\uE000！？w"},
				{U"アイウエオカキクケコサシスセソ", U"タチツテトナニヌネノハヒフヘホ", U"マミムメモラリルレロヤユヨワン", U"ヲー・\uE000「」w"}, U'、', U'。', true},
			{"es", "Español", {U"áéíóúü¿¡", U"qwertyuiop", U"asdfghjklñ", U"zxcvbnm'"}, {U"ÁÉÍÓÚÜ¿¡", U"QWERTYUIOP", U"ASDFGHJKLÑ", U"ZXCVBNM\""}},
			{"pt", "Português", {U"áâãàéêíóôõú", U"qwertyuiop", U"asdfghjklç", U"zxcvbnm'"}, {U"ÁÂÃÀÉÊÍÓÔÕÚ", U"QWERTYUIOP", U"ASDFGHJKLÇ", U"ZXCVBNM\""}},
			{"fr", "Français", {U"éèêëàâùûüîïôœæÿ", U"azertyuiop", U"qsdfghjklm", U"wxcvbnç'"}, {U"ÉÈÊËÀÂÙÛÜÎÏÔŒÆŸ", U"AZERTYUIOP", U"QSDFGHJKLM", U"WXCVBNÇ\""}},
			{"de", "Deutsch", {DIGITS, U"qwertzuiopü", U"asdfghjklöä", U"yxcvbnmß'"}, {DIGITS, U"QWERTZUIOPÜ", U"ASDFGHJKLÖÄ", U"YXCVBNMß\""}},
			{"fi", "Suomi", {DIGITS, U"qwertyuiopå", U"asdfghjklöä", U"zxcvbnm-'"}, {DIGITS, U"QWERTYUIOPÅ", U"ASDFGHJKLÖÄ", U"ZXCVBNM_\""}},
			{"it", "Italiano", {U"àèéìòù", U"qwertyuiop", U"asdfghjkl_", U"zxcvbnm'"}, {U"ÀÈÉÌÒÙ", U"QWERTYUIOP", U"ASDFGHJKL-", U"ZXCVBNM\""}},
			{"pl", "Polski", {U"ąćęłńóśźż", U"qwertyuiop", U"asdfghjkl_", U"zxcvbnm'"}, {U"ĄĆĘŁŃÓŚŹŻ", U"QWERTYUIOP", U"ASDFGHJKL-", U"ZXCVBNM\""}},
			{"tr", "Türkçe", {DIGITS + U"âîû", U"qwertyuıopğü", U"asdfghjklşi", U"zxcvbnmöç'"}, {DIGITS + U"ÂÎÛ", U"QWERTYUIOPĞÜ", U"ASDFGHJKLŞİ", U"ZXCVBNMÖÇ\""}},
			{"ru", "Русский", {DIGITS, U"йцукенгшщзхъ", U"фывапролджэ", U"ячсмитьбюё"}, {DIGITS, U"ЙЦУКЕНГШЩЗХЪ", U"ФЫВАПРОЛДЖЭ", U"ЯЧСМИТЬБЮЁ"}},
			{"uk", "Українська", {DIGITS, U"йцукенгшщзхї", U"фівапролджє", U"ячсмитьбюґ'"}, {DIGITS, U"ЙЦУКЕНГШЩЗХЇ", U"ФІВАПРОЛДЖЄ", U"ЯЧСМИТЬБЮҐ\""}},
			{"th", "ไทย", {U"ๅ/-ภถุึคตจขช", U"ๆไำพะัีรนยบล", U"ฟหกดเ้่าสวง", U"ผปแอิืทมใฝ"}, {U"+๑๒๓๔ู฿๕๖๗๘๙", U"๐\"ฎฑธํ๊ณฯญฐ,", U"ฤฆฏโฌ็๋ษศซ!", U"()ฉฮฺ์?ฒฬฦ"}},
			{"ar", "العربية", {DIGITS, U"ضصثقفغعهخحجد", U"شسيبلاأإآتنمكط", U"ئءؤرىةوزظذ؟"}, {}, U'،'},
			{"vi", "Tiếng Việt", {U"ăâđêôơư\uE001\uE002\uE003\uE004\uE005", U"qwertyuiop", U"asdfghjkl_", U"zxcvbnm'"},
				{U"ĂÂĐÊÔƠƯ\uE001\uE002\uE003\uE004\uE005", U"QWERTYUIOP", U"ASDFGHJKL-", U"ZXCVBNM\""}},
			{"zh-cn", "简体中文", {DIGITS, U"qwertyuiop", U"asdfghjkl", U"zxcvbnm！？"}, {}, U'，', U'。', false, true},
			{"zh-hant", "繁體中文", {DIGITS, U"qwertyuiop", U"asdfghjkl", U"zxcvbnm！？"}, {}, U'，', U'。', false, true},
		};
		constexpr int COUNT = sizeof LANGUAGES / sizeof *LANGUAGES, PICKER = 4;	// PICKER: columns of the page to pick from
		static_assert((COUNT + PICKER - 1) / PICKER == Keyboard::ROWS, "every row of the picker needs a language");
		const std::u32string SIGNS[] = {DIGITS, U"!?@#$%&*()", U"-+=/\\:;'\"~", U"<>[]{}^_|€"};

		int languageAt(const std::string& code)
		{
			for (int i = 0; i < COUNT; i++)
				if (code == LANGUAGES[i].code) return i;
			return -1;
		}
		// a language's word list, read when it's first typed in
		const Pinyin& listOf(const std::string& dir, const std::string& code)
		{
			static std::map<std::string, Pinyin> lists;
			auto it = lists.find(code);
			if (it == lists.end()) { it = lists.emplace(code, Pinyin()).first; it->second.load(dir + "/" + code + ".txt"); }
			return it->second;
		}
		// Thai vowels and tones that stand above or below a consonant: shown on a ring, not on nothing
		bool hangs(char32_t c) { return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E3A) || (c >= 0x0E47 && c <= 0x0E4E); }

		std::string utf8(char32_t c)
		{
			std::string o;
			if (c < 0x80) o += (char)c;
			else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
			else { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
			return o;
		}
		void dropLast(std::string& s)
		{
			while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();
			if (!s.empty()) s.pop_back();
		}
		// the last character of a text; 0: none
		char32_t lastOf(const std::string& s)
		{
			size_t i = s.size();
			while (i > 0 && (s[i - 1] & 0xC0) == 0x80) i--;
			if (i-- == 0) return 0;
			const unsigned char c = s[i];
			char32_t v = c < 0x80 ? c : c < 0xE0 ? c & 31 : c < 0xF0 ? c & 15 : c & 7;
			while (++i < s.size()) v = v << 6 | (s[i] & 63);
			return v;
		}
	}

	char32_t nextKana(char32_t c)
	{
		static const std::u32string TURNS[] = {U"あぁ", U"いぃ", U"うぅゔ", U"えぇ", U"おぉ", U"かがゕ", U"きぎ", U"くぐ", U"けげゖ", U"こご", U"さざ", U"しじ",
			U"すず", U"せぜ", U"そぞ", U"ただ", U"ちぢ", U"つっづ", U"てで", U"とど", U"はばぱ", U"ひびぴ", U"ふぶぷ", U"へべぺ", U"ほぼぽ", U"やゃ", U"ゆゅ", U"よょ", U"わゎ"};
		const char32_t up = c >= 0x30A1 && c <= 0x30F6 ? 0x60 : 0;	// (katakana: the same order, 0x60 further on)
		for (auto& t : TURNS)
			if (size_t i = t.find(c - up); i != std::u32string::npos) return t[(i + 1) % t.size()] + up;
		return c;
	}

	namespace
	{
		const std::u32string PLAIN = U"aăâeêioôơuưyAĂÂEÊIOÔƠUƯY", TONES[] = {U"áắấéếíóốớúứýÁẮẤÉẾÍÓỐỚÚỨÝ", U"àằầèềìòồờùừỳÀẰẦÈỀÌÒỒỜÙỪỲ",
			U"ảẳẩẻểỉỏổởủửỷẢẲẨẺỂỈỎỔỞỦỬỶ", U"ãẵẫẽễĩõỗỡũữỹÃẴẪẼỄĨÕỖỠŨỮỸ", U"ạặậẹệịọộợụựỵẠẶẬẸỆỊỌỘỢỤỰỴ"};
		// a vowel without its tone, and which one it had, -1: none; 0 for what isn't a vowel
		char32_t bare(char32_t v, int& had)
		{
			had = -1;
			if (at(PLAIN, v) >= 0) return v;
			for (int t = 0; t < 5; t++)
				if (int i = at(TONES[t], v); i >= 0) { had = t; return PLAIN[i]; }
			return 0;
		}
	}

	char32_t withTone(char32_t v, int tone)
	{
		int had;
		const char32_t plain = bare(v, had);
		return !plain || tone < 0 || tone > 4 ? v : had == tone ? plain : TONES[tone][at(PLAIN, plain)];
	}

	void addTone(std::string& text, int tone)
	{
		std::string end;	// the consonants it ends in, and before them the vowels
		std::u32string v;
		int had;
		while (end.size() < 2 && !text.empty() && std::string("cghmnptCGHMNPT").find(text.back()) != std::string::npos) { end.insert(0, 1, text.back()); text.pop_back(); }
		while (v.size() < 3 && bare(lastOf(text), had)) { v.insert(0, 1, lastOf(text)); dropLast(text); }
		const char32_t before = lastOf(text) | 32, first = v.empty() ? 0 : bare(v[0], had) | 32;
		// (the u of "qu" and the i of "gi" belong to the consonant)
		const size_t from = v.size() > 1 && ((before == 'q' && first == 'u') || (before == 'g' && first == 'i'));
		// the one that has a tone already; or the last with a mark of its own; or the last before consonants, the middle one
		// of three, the first of two
		int on = -1;
		for (size_t i = 0; i < v.size(); i++)
			if (bare(v[i], had) && had >= 0) on = (int)i;
		for (size_t i = v.size(); on < 0 && i-- > from;)
			if (v[i] > 0xFF || std::u32string(U"âêôÂÊÔ").find(v[i]) != std::u32string::npos) on = (int)i;
		if (on < 0) on = !end.empty() ? (int)v.size() - 1 : (int)(from + (v.size() - from == 3));
		for (size_t i = 0; i < v.size(); i++) text += utf8((int)i == on ? withTone(v[i], tone) : v[i]);
		text += end;
	}

	size_t countChars(const std::string& s) { return std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xC0) != 0x80; }); }

	std::string Hangul::making() const
	{
		if (cho && jung) return utf8(0xAC00 + (at(CHO, cho) * 21 + at(JUNG, jung)) * 28 + (jong ? at(JONG, jong) + 1 : 0));
		return cho ? utf8(cho) : jung ? utf8(jung) : "";
	}
	void Hangul::finish() { done += making(); cho = jung = jong = 0; }

	void Hangul::letter(char32_t c)
	{
		if (at(JUNG, c) >= 0)
		{
			if (jong)
			{
				// the final (or the second half of one) starts the next syllable instead: 한 + ㅏ -> 하나
				const Pair* p = split(jong);
				char32_t next = p ? p->b : jong;
				jong = p ? p->a : 0;
				finish();
				cho = next;
				jung = c;
			}
			else if (jung)
			{
				if (char32_t v = join(jung, c)) jung = v;
				else { finish(); jung = c; }
			}
			else jung = c;
			return;
		}
		if (cho && jung)
		{
			if (!jong && at(JONG, c) >= 0) { jong = c; return; }
			if (char32_t f = jong ? join(jong, c) : 0) { jong = f; return; }
		}
		finish();
		if (at(CHO, c) >= 0) cho = c;
		else done += utf8(c);
	}

	void Hangul::erase()
	{
		if (jong) { const Pair* p = split(jong); jong = p ? p->a : 0; }
		else if (jung) { const Pair* p = split(jung); jung = p ? p->a : 0; }
		else if (cho) cho = 0;
		else dropLast(done);
	}

	std::string Keyboard::words;
	void Keyboard::settle() { if (spelling()) h.plain(spell); spell.clear(); found.clear(); from = 0; }
	void Keyboard::clear() { h.clear(); spell.clear(); look(); }
	void Keyboard::erase()
	{
		if (spell.empty()) { h.erase(); return; }
		const Key was = layout[chosen];
		spell.pop_back();
		look();
		stay(was);
	}
	void Keyboard::look()
	{
		from = 0;
		found = spelling() ? listOf(words, LANGUAGES[lang].code).look(spell) : std::vector<Pinyin::Word>();
		build();
	}
	void Keyboard::take(int word)
	{
		if (word < 0 || word >= (int)found.size()) { settle(); build(); return; }
		const Pinyin::Word w = found[word];
		if (countChars(h.text() + w.text) <= most) h.plain(w.text);
		spell.erase(0, w.letters);
		look();
	}
	void Keyboard::toggleShift()
	{
		if (choosing || symbols) return;
		if (spelling()) { const Key was = layout[chosen]; take(0); stay(was); return; }
		shift = !shift;
		build();
	}

	std::vector<std::string> Keyboard::languages()
	{
		std::vector<std::string> all;
		for (auto& l : LANGUAGES) all.push_back(l.code);
		return all;
	}
	std::string Keyboard::language() const { return LANGUAGES[lang].code; }
	std::string Keyboard::second() const { return other < 0 ? "" : LANGUAGES[other].code; }

	void Keyboard::use(const std::string& language, const std::string& second)
	{
		const int l = std::max(0, languageAt(language)), o = l ? l : languageAt(second) > 0 ? languageAt(second) : -1;
		if (l == lang && o == other) return;
		h.finish();
		settle();
		lang = l;
		other = o;
		shift = symbols = choosing = false;
		build();
	}

	void Keyboard::pick(int l)
	{
		h.finish();
		settle();
		lang = l;
		if (l) other = l;
		shift = symbols = choosing = false;
		build();
		chosen = 0;
	}

	void Keyboard::build()
	{
		layout.clear();
		if (choosing)
		{
			for (int i = 0; i < COUNT; i++)
				layout.push_back({Pick, LANGUAGES[i].name, LANGUAGES[i].code, i % PICKER * 10.f / PICKER, 10.f / PICKER, i / PICKER});
			return;
		}
		const Language& l = LANGUAGES[lang];
		const bool hasUpper = !symbols && !l.upper[1].empty();
		const std::u32string* rows = symbols ? SIGNS : shift && hasUpper ? l.upper : l.rows;
		// a row's keys share its width evenly: twelve of them are narrower than ten
		auto row = [&](const std::u32string& s, int r, float x, float width) {
			const float w = width / s.size();
			for (char32_t c : s)
			{
				static const char* const TONES[] = {"◌́", "◌̀", "◌̉", "◌̃", "◌̣"};
				if (c == KANA) layout.push_back({Mark, "゛゜小", utf8(c), x, w, r});
				else if (c >= TONE && c < TONE + 5) layout.push_back({Mark, TONES[c - TONE], utf8(c), x, w, r});
				else layout.push_back({Letter, (hangs(c) ? "◌" : "") + utf8(c), utf8(c), x, w, r});
				x += w;
			}
		};
		if (spelling() && !symbols)
		{
			constexpr size_t SHOWN = 9;
			for (size_t i = from; i < std::min(found.size(), from + SHOWN); i++) layout.push_back({Word, found[i].text, std::to_string(i), (float)(i - from), 1, 0});
			if (found.empty()) layout.push_back({Word, spell, "-1", 0, 2, 0});	// (no such word: the letters)
			if (found.size() > SHOWN) layout.push_back({More, "▶", "", 9, 1, 0});
		}
		else row(rows[0], 0, 0, 10);
		for (int r = 1; r < 3; r++) row(rows[r], r, 0, 10);
		if (hasUpper) layout.push_back({Shift, !l.sticks ? "Shift" : shift ? "かな" : "カナ", "", 0, 1, 3});
		row(rows[3] + (symbols ? U'.' : l.stop), 3, hasUpper ? 1 : 0, hasUpper ? 8 : 9);
		layout.push_back({Delete, "del", "", 9, 1, 3});
		if (other >= 0) layout.push_back({Toggle, LANGUAGES[lang ? 0 : other].name, "", 0, 1.5f, 4});
		layout.push_back({Languages, other >= 0 ? "🌐" : "🌐 Language", "", other >= 0 ? 1.5f : 0, other >= 0 ? 1 : 2.5f, 4});
		layout.push_back({Symbols, symbols ? "ABC" : "?123", "", 2.5f, 1.2f, 4});
		const std::string comma = utf8(symbols ? U',' : l.comma);
		layout.push_back({Letter, comma, comma, 3.7f, .8f, 4});
		layout.push_back({Space, "space", " ", 4.5f, 3.2f, 4});
		layout.push_back({Go, "", "", 7.7f, 2.3f, 4});
		chosen = std::clamp(chosen, 0, (int)layout.size() - 1);
	}

	void Keyboard::move(int dx, int dy)
	{
		const Key k = layout[chosen];
		const int row = ((k.row + dy) % ROWS + ROWS) % ROWS;
		const float middle = k.x + k.w / 2;
		int first = -1, last = -1, best = -1;
		for (int i = 0; i < (int)layout.size(); i++)
		{
			if (layout[i].row != row) continue;
			if (first < 0) first = i;
			last = i;
			auto far = [&](int n) { return std::fabs(layout[n].x + layout[n].w / 2 - middle); };
			if (best < 0 || far(i) < far(best)) best = i;
		}
		if (dx) chosen = chosen + dx < first ? last : chosen + dx > last ? first : chosen + dx;
		else chosen = best;
	}

	void Keyboard::nextScript()
	{
		if (choosing) { closePicker(); return; }
		const Key was = layout[chosen];
		if (symbols) { symbols = false; build(); stay(was); return; }
		if (other < 0) { choosing = true; build(); chosen = lang; return; }
		pick(lang ? 0 : other);
		stay(was);
	}

	// (the pages' rows have different numbers of keys: the same place in the list is another key)
	void Keyboard::stay(const Key& was)
	{
		float least = 1e9f;
		for (int i = 0; i < (int)layout.size(); i++)
		{
			const Key& k = layout[i];
			if (k.kind == was.kind && k.kind != Letter && k.kind != Mark && k.kind != Word) { chosen = i; return; }
			const float far = std::abs(k.row - was.row) * 100 + std::fabs(k.x + k.w / 2 - was.x - was.w / 2);
			if (far < least) { least = far; chosen = i; }
		}
	}

	bool Keyboard::go()
	{
		if (choosing) { closePicker(); return false; }
		h.finish();
		if (spelling())
		{
			const Key was = layout[chosen];
			settle();
			build();
			stay(was);
		}
		return true;
	}

	void Keyboard::insert(const std::string& s)
	{
		const Key was = layout[chosen];
		settle();
		h.plain(s);
		build();
		stay(was);
	}

	int Keyboard::find(const Key& k) const
	{
		const bool letter = k.kind == Letter || k.kind == Mark || k.kind == Pick || k.kind == Word;
		for (int i = 0; i < (int)layout.size(); i++)
			if (layout[i].kind == k.kind && (!letter || (layout[i].out == k.out && (k.kind != Word || layout[i].label == k.label)))) return i;
		return -1;
	}

	bool Keyboard::press(int i)
	{
		if (i < 0 || i >= (int)layout.size()) return false;
		const Key k = layout[i];
		chosen = i;
		switch (k.kind)
		{
		case Go: return go();
		case Delete: erase(); return false;
		case Word: take(atoi(k.out.c_str())); stay(k); return false;
		case More: from = from + 9 < found.size() ? from + 9 : 0; build(); chosen = 0; return false;
		case Shift: toggleShift(); return false;
		case Toggle: symbols = false; nextScript(); return false;
		case Languages: settle(); choosing = true; build(); chosen = lang; return false;
		case Pick: pick(i); return false;
		case Symbols:
			settle();
			symbols = !symbols;
			if (!LANGUAGES[lang].sticks) shift = false;
			build();
			stay(k);
			return false;
		case Mark:
		{
			h.finish();
			const char32_t m = lastOf(k.out), c = lastOf(h.done);
			if (m != KANA) addTone(h.done, (int)(m - TONE));
			else if (c && nextKana(c) != c) { dropLast(h.done); h.done += utf8(nextKana(c)); }
			return false;
		}
		default: break;
		}
		const char32_t c = lastOf(k.out);
		if (LANGUAGES[lang].spelled && !symbols)
		{
			if (c >= 'a' && c <= 'z')
			{
				if (countChars(text()) < most) spell += (char)c;
				look();
				stay(k);
				return false;
			}
			// a space takes the first word; a sign takes the first ones for all that's typed, and follows them
			if (spelling())
			{
				take(0);
				while (k.kind != Space && spelling()) take(0);
				stay(k);
				if (k.kind == Space) return false;
			}
		}
		if (countChars(h.text()) >= most) return false;
		if (c >= 0x3131 && c <= 0x3163) h.letter(c);
		else h.plain(k.out);
		if (shift && k.kind == Letter && !LANGUAGES[lang].sticks && !(c >= '0' && c <= '9')) { shift = false; build(); }
		return false;
	}
}
