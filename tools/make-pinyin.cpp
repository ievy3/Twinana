// Makes assets/pinyin/zh-cn.txt and zh-hant.txt, the Chinese keyboard's words, from what ICU knows: its word list (cjdict,
// with how often each is used) and its readings. Run once in Ubuntu 24.04 (libicu-dev), only to change the lists:
//   g++ -std=c++17 -O2 tools/make-pinyin.cpp -licui18n -licuuc -o /tmp/make-pinyin && /tmp/make-pinyin assets/pinyin
// A line is what's typed and what it can stand for, the most used first; "zh*" is a syllable not finished yet.
#include <unicode/translit.h>
#include <unicode/ucharstrie.h>
#include <unicode/ucnv.h>
#include <unicode/udata.h>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using icu::UnicodeString;

static std::unique_ptr<icu::Transliterator> make(const char* id)
{
	UErrorCode e = U_ZERO_ERROR;
	std::unique_ptr<icu::Transliterator> t(icu::Transliterator::createInstance(id, UTRANS_FORWARD, e));
	if (U_FAILURE(e)) { std::cerr << id << ": " << u_errorName(e) << "\n"; exit(1); }
	return t;
}
static UnicodeString by(icu::Transliterator& t, UnicodeString s) { t.transliterate(s); return s; }
static std::string utf8(const UnicodeString& s) { std::string o; s.toUTF8String(o); return o; }

// is every character in an old national set? Those hold the characters in everyday use, simplified or traditional
struct Set
{
	UConverter* c;
	explicit Set(const char* name) { UErrorCode e = U_ZERO_ERROR; c = ucnv_open(name, &e); ucnv_setFromUCallBack(c, UCNV_FROM_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &e); if (U_FAILURE(e)) { std::cerr << name << "\n"; exit(1); } }
	// 0: no; 1: the first level, the common ones; 2: the second
	int level(UChar32 ch, unsigned split) const
	{
		UErrorCode e = U_ZERO_ERROR;
		char b[8];
		UnicodeString s(ch);
		int n = ucnv_fromUChars(c, b, sizeof b, s.getBuffer(), s.length(), &e);
		if (U_FAILURE(e) || n != 2) return 0;
		return ((unsigned char)b[0] << 8 | (unsigned char)b[1]) < split ? 1 : 2;
	}
};

// where ICU's reading isn't the everyday one
static const struct { const char *chars, *reading; } RIGHT[] = {{"地", "di"}, {"似", "si"}, {"佛", "fo"}, {"妳", "ni"}, {"乾", "gan"}, {"茄", "qie"}, {"拓", "tuo"}, {"咳", "ke"}, {"琢", "zhuo"}, {"薄", "bo"}, {"剥剝", "bo"}, {"嗯", "en"}, {"泊", "bo"}};
// the second reading of characters that have two in daily use (ICU gives one)
static const struct { const char *chars, *reading; } ALSO[] = {{"长長", "zhang"}, {"长長", "chang"}, {"行", "hang"}, {"行", "xing"}, {"都", "du"}, {"都", "dou"}, {"了", "liao"}, {"了", "le"}, {"得", "dei"}, {"得", "de"},
	{"地", "di"}, {"地", "de"}, {"重", "chong"}, {"重", "zhong"}, {"还還", "huan"}, {"还還", "hai"}, {"乐樂", "yue"}, {"乐樂", "le"}, {"觉覺", "jiao"}, {"觉覺", "jue"}, {"会會", "kuai"}, {"会會", "hui"}, {"没沒", "mei"},
	{"着著", "zhao"}, {"着著", "zhe"}, {"著", "zhu"}, {"调調", "tiao"}, {"调調", "diao"}, {"弹彈", "dan"}, {"弹彈", "tan"}, {"便", "pian"}, {"差", "chai"}, {"传傳", "zhuan"}, {"降", "xiang"}, {"角", "jue"}, {"校", "jiao"},
	{"假", "jia"}, {"数數", "shu"}, {"什", "shen"}, {"省", "xing"}, {"血", "xie"}, {"叶葉", "ye"}, {"曾", "zeng"}, {"曾", "ceng"}, {"朝", "zhao"}, {"朝", "chao"}, {"参參", "shen"}, {"参參", "can"}, {"藏", "zang"}, {"藏", "cang"},
	{"大", "dai"}, {"划劃", "hua"}, {"壳殼", "qiao"}, {"露", "lou"}, {"呢", "ni"}, {"泡", "pao"}, {"仔", "zai"}, {"仔", "zi"}, {"贾賈", "jia"}, {"率", "shuai"}, {"率", "lv"}, {"谁誰", "shui"}, {"谁誰", "shei"}, {"嗯", "en"},
	{"哦", "o"}, {"喔", "o"}, {"诶欸", "ei"}, {"吗嗎", "ma"}, {"么麼", "me"}, {"和", "he"}, {"系係", "xi"}, {"绿綠", "lv"}, {"吧", "ba"}, {"啊", "a"}, {"佛", "fu"}, {"乾", "qian"}, {"薄", "bao"}, {"剥剝", "bao"}, {"匙", "chi"}, {"泊", "po"}, {"似", "shi"}, {"强強", "jiang"}, {"哪", "nei"}, {"那", "nei"}, {"落", "la"}, {"给給", "ji"}, {"模", "mu"}};
// and those that are read either way inside words: such a word is there under each of its readings, unless WORDS knows it
static const char* const EITHER = "长長行都重还還乐樂觉覺调調弹彈传傳降便差校角朝藏参參率着了";
// which reading it is, in words that have these in them (simplified; the traditional ones are looked up as that)
static const struct { const char *chars, *reading; } WORDS[] = {
	{"音乐", "yin yue"}, {"乐队", "yue dui"}, {"乐器", "yue qi"}, {"乐团", "yue tuan"}, {"乐曲", "yue qu"}, {"乐章", "yue zhang"}, {"声乐", "sheng yue"}, {"配乐", "pei yue"}, {"奏乐", "zou yue"}, {"乐坛", "yue tan"}, {"乐谱", "yue pu"},
	{"快乐", "kuai le"}, {"乐观", "le guan"}, {"娱乐", "yu le"}, {"欢乐", "huan le"}, {"乐园", "le yuan"}, {"乐趣", "le qu"}, {"可乐", "ke le"}, {"俱乐部", "ju le bu"}, {"乐意", "le yi"}, {"玩乐", "wan le"}, {"享乐", "xiang le"}, {"乐于", "le yu"}, {"乐天", "le tian"},
	{"银行", "yin hang"}, {"行业", "hang ye"}, {"行情", "hang qing"}, {"行列", "hang lie"}, {"外行", "wai hang"}, {"内行", "nei hang"}, {"排行", "pai hang"}, {"行长", "hang zhang"}, {"央行", "yang hang"}, {"行动", "xing dong"}, {"行为", "xing wei"}, {"旅行", "lv xing"},
	{"进行", "jin xing"}, {"执行", "zhi xing"}, {"流行", "liu xing"}, {"自行", "zi xing"}, {"飞行", "fei xing"}, {"行政", "xing zheng"}, {"举行", "ju xing"}, {"实行", "shi xing"}, {"不行", "bu xing"}, {"还行", "hai xing"}, {"可行", "ke xing"}, {"行李", "xing li"}, {"行程", "xing cheng"},
	{"步行", "bu xing"}, {"发行", "fa xing"}, {"运行", "yun xing"}, {"行星", "xing xing"}, {"平行", "ping xing"}, {"履行", "lv xing"}, {"行人", "xing ren"}, {"行驶", "xing shi"}, {"行使", "xing shi"}, {"通行", "tong xing"}, {"盛行", "sheng xing"}, {"行走", "xing zou"},
	{"觉得", "jue de"}, {"感觉", "gan jue"}, {"自觉", "zi jue"}, {"觉悟", "jue wu"}, {"视觉", "shi jue"}, {"听觉", "ting jue"}, {"发觉", "fa jue"}, {"错觉", "cuo jue"}, {"直觉", "zhi jue"}, {"睡觉", "shui jiao"}, {"午觉", "wu jiao"}, {"知觉", "zhi jue"}, {"不觉", "bu jue"},
	{"重新", "chong xin"}, {"重复", "chong fu"}, {"重庆", "chong qing"}, {"重逢", "chong feng"}, {"重播", "chong bo"}, {"重建", "chong jian"}, {"重启", "chong qi"}, {"重来", "chong lai"}, {"重生", "chong sheng"}, {"重叠", "chong die"}, {"重返", "chong fan"}, {"重申", "chong shen"}, {"双重", "shuang chong"},
	{"重要", "zhong yao"}, {"重点", "zhong dian"}, {"严重", "yan zhong"}, {"重大", "zhong da"}, {"体重", "ti zhong"}, {"重量", "zhong liang"}, {"尊重", "zun zhong"}, {"重视", "zhong shi"}, {"重力", "zhong li"}, {"沉重", "chen zhong"}, {"注重", "zhu zhong"}, {"着重", "zhuo zhong"}, {"慎重", "shen zhong"},
	{"首都", "shou du"}, {"成都", "cheng du"}, {"都市", "du shi"}, {"京都", "jing du"}, {"古都", "gu du"}, {"大都会", "da du hui"}, {"了解", "liao jie"}, {"了不起", "liao bu qi"}, {"不了", "bu liao"}, {"为了", "wei le"}, {"除了", "chu le"}, {"算了", "suan le"}, {"好了", "hao le"}, {"明了", "ming liao"},
	{"便宜", "pian yi"}, {"方便", "fang bian"}, {"随便", "sui bian"}, {"便利", "bian li"}, {"顺便", "shun bian"}, {"以便", "yi bian"}, {"便是", "bian shi"}, {"即便", "ji bian"}, {"便当", "bian dang"}, {"大便", "da bian"}, {"小便", "xiao bian"}, {"会计", "kuai ji"}, {"倔强", "jue jiang"}, {"大夫", "dai fu"},
	{"空调", "kong tiao"}, {"调整", "tiao zheng"}, {"调查", "diao cha"}, {"调节", "tiao jie"}, {"协调", "xie tiao"}, {"强调", "qiang diao"}, {"语调", "yu diao"}, {"声调", "sheng diao"}, {"调动", "diao dong"}, {"调皮", "tiao pi"}, {"低调", "di diao"}, {"高调", "gao diao"}, {"单调", "dan diao"},
	{"调戏", "tiao xi"}, {"色调", "se diao"}, {"曲调", "qu diao"}, {"音调", "yin diao"}, {"格调", "ge diao"}, {"调味", "tiao wei"}, {"调料", "tiao liao"}, {"调解", "tiao jie"}, {"调度", "diao du"}, {"调侃", "tiao kan"}, {"厦门", "xia men"}, {"大厦", "da sha"},
	{"长大", "zhang da"}, {"成长", "cheng zhang"}, {"生长", "sheng zhang"}, {"增长", "zeng zhang"}, {"校长", "xiao zhang"}, {"队长", "dui zhang"}, {"班长", "ban zhang"}, {"市长", "shi zhang"}, {"部长", "bu zhang"}, {"家长", "jia zhang"}, {"局长", "ju zhang"}, {"会长", "hui zhang"}, {"院长", "yuan zhang"},
	{"船长", "chuan zhang"}, {"董事长", "dong shi zhang"}, {"长辈", "zhang bei"}, {"长官", "zhang guan"}, {"长相", "zhang xiang"}, {"组长", "zu zhang"}, {"省长", "sheng zhang"}, {"店长", "dian zhang"}, {"团长", "tuan zhang"}, {"长江", "chang jiang"}, {"长城", "chang cheng"}, {"长期", "chang qi"}, {"长度", "chang du"},
	{"特长", "te chang"}, {"长安", "chang an"}, {"长沙", "chang sha"}, {"长春", "chang chun"}, {"长久", "chang jiu"}, {"长远", "chang yuan"}, {"漫长", "man chang"}, {"延长", "yan chang"}, {"擅长", "shan chang"}, {"长短", "chang duan"}, {"长发", "chang fa"},
	{"还是", "hai shi"}, {"还有", "hai you"}, {"还要", "hai yao"}, {"还没", "hai mei"}, {"还在", "hai zai"}, {"还会", "hai hui"}, {"还能", "hai neng"}, {"还好", "hai hao"}, {"还可", "hai ke"}, {"归还", "gui huan"}, {"偿还", "chang huan"}, {"还原", "huan yuan"}, {"还款", "huan kuan"}, {"交还", "jiao huan"},
	{"弹幕", "dan mu"}, {"子弹", "zi dan"}, {"炸弹", "zha dan"}, {"导弹", "dao dan"}, {"弹琴", "tan qin"}, {"弹性", "tan xing"}, {"反弹", "fan tan"}, {"弹簧", "tan huang"}, {"弹药", "dan yao"}, {"核弹", "he dan"}, {"传说", "chuan shuo"}, {"传统", "chuan tong"}, {"宣传", "xuan chuan"}, {"传播", "chuan bo"},
	{"传奇", "chuan qi"}, {"传媒", "chuan mei"}, {"传染", "chuan ran"}, {"传递", "chuan di"}, {"遗传", "yi chuan"}, {"流传", "liu chuan"}, {"自传", "zi zhuan"}, {"传记", "zhuan ji"}, {"投降", "tou xiang"}, {"下降", "xia jiang"}, {"降低", "jiang di"}, {"降落", "jiang luo"}, {"降临", "jiang lin"}, {"降价", "jiang jia"},
	{"角色", "jue se"}, {"主角", "zhu jue"}, {"配角", "pei jue"}, {"角逐", "jue zhu"}, {"角度", "jiao du"}, {"角落", "jiao luo"}, {"死角", "si jiao"}, {"三角", "san jiao"}, {"学校", "xue xiao"}, {"校园", "xiao yuan"}, {"高校", "gao xiao"}, {"校对", "jiao dui"}, {"校正", "jiao zheng"}, {"母校", "mu xiao"},
	{"效率", "xiao lv"}, {"概率", "gai lv"}, {"频率", "pin lv"}, {"比率", "bi lv"}, {"税率", "shui lv"}, {"汇率", "hui lv"}, {"利率", "li lv"}, {"几率", "ji lv"}, {"机率", "ji lv"}, {"胜率", "sheng lv"}, {"率领", "shuai ling"}, {"率先", "shuai xian"}, {"草率", "cao shuai"}, {"坦率", "tan shuai"}, {"直率", "zhi shuai"},
	{"参加", "can jia"}, {"参考", "can kao"}, {"参观", "can guan"}, {"参与", "can yu"}, {"参数", "can shu"}, {"参赛", "can sai"}, {"人参", "ren shen"}, {"海参", "hai shen"}, {"西藏", "xi zang"}, {"宝藏", "bao zang"}, {"收藏", "shou cang"}, {"隐藏", "yin cang"}, {"朝鲜", "chao xian"}, {"王朝", "wang chao"}, {"朝代", "chao dai"},
	{"出差", "chu chai"}, {"差不多", "cha bu duo"}, {"差别", "cha bie"}, {"差距", "cha ju"}, {"误差", "wu cha"}, {"差点", "cha dian"}, {"差异", "cha yi"}, {"着急", "zhao ji"}, {"睡着", "shui zhao"}, {"着火", "zhao huo"}, {"着凉", "zhao liang"}, {"着迷", "zhao mi"}, {"看着", "kan zhe"}, {"接着", "jie zhe"},
	{"跟着", "gen zhe"}, {"随着", "sui zhe"}, {"穿着", "chuan zhuo"}, {"着装", "zhuo zhuang"}, {"执着", "zhi zhuo"}, {"沉着", "chen zhuo"}, {"着手", "zhuo shou"}, {"着陆", "zhuo lu"}, {"着想", "zhuo xiang"}, {"没收", "mo shou"}, {"沉没", "chen mo"}, {"淹没", "yan mo"}, {"埋没", "mai mo"}, {"没有", "mei you"},
	{"模样", "mu yang"}, {"供给", "gong ji"}, {"给予", "ji yu"}, {"奇数", "ji shu"}, {"恐吓", "kong he"}, {"游说", "you shui"}, {"牛仔", "niu zai"}, {"仔细", "zi xi"}, {"仿佛", "fang fu"}, {"剥削", "bo xue"}, {"似的", "shi de"}, {"似乎", "si hu"}, {"秘鲁", "bi lu"}, {"包扎", "bao za"}, {"亲家", "qing jia"},
	{"薄荷", "bo he"}, {"钥匙", "yao shi"}, {"湖泊", "hu po"}, {"呼吁", "hu yu"}, {"畜牧", "xu mu"}, {"雪茄", "xue jia"}, {"慢慢地", "man man de"}, {"复辟", "fu bi"}, {"乾隆", "qian long"}, {"乾坤", "qian kun"}, {"什么", "shen me"}, {"为什么", "wei shen me"}, {"那么", "na me"}, {"怎么", "zen me"}, {"要么", "yao me"}, {"头发", "tou fa"}, {"地方", "di fang"}, {"地球", "di qiu"}, {"得到", "de dao"}, {"目的", "mu di"}, {"的确", "di que"}, {"血液", "xue ye"}};

// characters in everyday use, the most used first: before what the word list's own counting says
static const char* const COMMON = "的一是不了在有我他这中大来上个国到说们为子和你地出道也时年得就那要下以生会自着去之过家学对可里后小么心多天而能好都然没日于起还发成事只作当想看文无开手十用主行方又如前所本见经头面公同三已老从动两长"
	"知民样现分将外但身些与高意进把法此实回二理美点月明其种声全工己话儿者向情部正名定女问力机给等几很业最间新什打便位因重被走电四第门相次东政海口使教西再平真听世气信北少关并内加化由却代军产入先山五太水万市眼体别处总才场师"
	"书比住员九笑性通目华报立马命张活难神数件安表原车白应路期叫死常提感金何更反合放做系计或司利受光王果亲界及今京务制解各任至清物台象记边共风战干接它许八特觉望直服毛林题建南度统色字请交爱让认算论百吃义科怎元社术结六功指思非"
	"流每青管夫连远资队跟带花快条院变联言权往展该领传近留红治决周保达办运武半候七必城父强步完革深区即求品士转量空甚众技轻程告江语英基派满式李息写呢识极令黄德收脸钱党倒未持取设始版双历越史商千片容研像找友孩站广改议形委早房音"
	"火际则首单据导影失拿网香似斯专石若兵弟谁校读志飞观争究包组造落视济喜离虽坏啊吗吧哈嗯哦啦呀她您哪嘛玩赢输";
// and words of a chat, which a list made from the web's pages hasn't or has far down
static const char* const CHAT[] = {"主播", "直播", "开播", "開播", "下播", "弹幕", "彈幕", "关注", "關注", "订阅", "訂閱", "实况", "實況", "游戏", "遊戲", "队友", "隊友", "上分", "你好", "大家好", "谢谢", "謝謝", "加油", "厉害", "厲害",
	"哈哈", "哈哈哈", "晚安", "早安", "再见", "再見", "表情", "频道", "頻道", "观众", "觀眾", "喜欢", "喜歡", "为什么", "為什麼", "什么", "什麼", "怎么", "怎麼", "可以", "没有", "沒有", "我们", "我們", "你们", "你們", "他们", "他們", "台灣", "台湾", "好玩", "好看", "好听", "好聽"};

int main(int argc, char** argv)
{
	if (argc < 2) return 1;
	UErrorCode e = U_ZERO_ERROR;
	UDataMemory* m = udata_open(U_ICUDATA_NAME "-brkitr", "dict", "cjdict", &e);
	if (U_FAILURE(e)) { std::cerr << "cjdict: " << u_errorName(e) << "\n"; return 1; }
	const int32_t* ix = (const int32_t*)udata_getMemory(m);	// (icu's dictionarydata.h: where the trie is, and its kind)
	std::map<UnicodeString, int> all;
	icu::UCharsTrie::Iterator it((const char16_t*)((const char*)ix + ix[0]), 0, e);
	while (it.next(e)) all[it.getString()] = it.getValue();
	std::cerr << all.size() << " words, kind " << ix[6] << "\n";

	auto read = make("Han-Latin; NFD"), simple = make("Traditional-Simplified"), full = make("Simplified-Traditional");
	auto han = [](UChar32 c) { return c >= 0x4E00 && c <= 0x9FFF; };
	auto letters = [&](const UnicodeString& s) {	// "" when a part of it has no reading
		std::string o;
		UnicodeString p = by(*read, s);
		for (int i = 0; i < p.length(); i++)
		{
			const char16_t c = p[i];
			if (c >= 'a' && c <= 'z') o += (char)c;
			else if (c == 0x308) o.back() = 'v';	// ü
			else if (c != ' ' && (c < 0x300 || c > 0x36F)) return std::string();
		}
		return o;
	};
	std::map<char16_t, std::string> right, asked;
	for (auto& r : RIGHT)
	{
		const UnicodeString c = UnicodeString::fromUTF8(r.chars);
		for (int i = 0; i < c.length(); i++) right[c[i]] = r.reading;
	}
	auto reading = [&](char16_t c) -> const std::string& {
		auto it = asked.find(c);
		if (it == asked.end()) it = asked.emplace(c, right.count(c) ? right[c] : letters(UnicodeString(c))).first;
		return it->second;
	};
	const Set gb("GB2312"), big("Big5");
	std::map<UnicodeString, int> rank;
	for (auto& c : CHAT) { UnicodeString w = UnicodeString::fromUTF8(c); rank[w] = 0; all.emplace(w, 0); }
	const UnicodeString common = UnicodeString::fromUTF8(COMMON), commonFull = by(*full, common);
	for (int i = 0; i < common.length(); i++)
		for (auto* s : {&common, &commonFull}) rank.emplace(UnicodeString((*s)[i]), i);
	const UnicodeString either = UnicodeString::fromUTF8(EITHER);
	auto vowel = [](const std::string& r) { return r.find_first_of("aeiouv") != std::string::npos; };	// (some have a reading like "m" only)
	std::vector<std::pair<UnicodeString, std::string>> known;
	for (auto& k : WORDS) known.push_back({UnicodeString::fromUTF8(k.chars), k.reading});
	if (argc > 2)	// only how these characters are read
	{
		const UnicodeString these = UnicodeString::fromUTF8(argv[2]);
		for (int i = 0; i < these.length(); i++) std::cout << utf8(UnicodeString(these[i])) << reading(these[i]) << " ";
		std::cout << "\n";
		return 0;
	}
	for (const bool trad : {false, true})
	{
		std::map<UnicodeString, int> words;
		for (auto& [w, cost] : all)
		{
			const int n = w.countChar32();
			if (n > 4) continue;
			bool ok = true;
			for (int i = 0; i < w.length() && ok; i = w.moveIndex32(i, 1))
				ok = han(w.char32At(i)) && (trad ? big.level(w.char32At(i), 0xC940) : gb.level(w.char32At(i), 0xD8A0));
			if (!ok) continue;
			UnicodeString s = w;
			if (!trad && by(*simple, w) != w) continue;
			if (trad)
			{
				// (a simplified spelling that Big5 can write too, as 以后: its traditional one is in the list)
				UnicodeString f = by(*full, w), taiwan = f;
				taiwan.findAndReplace(UnicodeString(u"臺"), UnicodeString(u"台"));
				if (f != w && taiwan != w && all.count(f)) continue;
			}
			auto known = rank.find(w);
			words[s] = known != rank.end() ? known->second : cost + 2000;
		}
		// every character of the set is there by itself
		int worst = 0;
		for (auto& [w, cost] : words) worst = std::max(worst, cost);
		std::map<UnicodeString, std::set<std::string>> more;
		for (auto& a : ALSO)
		{
			UnicodeString c = UnicodeString::fromUTF8(a.chars);
			for (int i = 0; i < c.length(); i++) more[UnicodeString(c[i])].insert(a.reading);
		}
		for (UChar32 c = 0x4E00; c <= 0x9FFF; c++)
			if (int l = trad ? big.level(c, 0xC940) : gb.level(c, 0xD8A0)) words.emplace(UnicodeString(c), worst + l);
		struct Word { int cost; std::string text; bool operator<(const Word& o) const { return cost != o.cost ? cost < o.cost : text < o.text; } };
		std::map<std::string, std::set<Word>> lines;
		std::vector<Word> longer;
		std::set<std::string> syllables;
		for (auto& [w, cost] : words)
		{
			const std::string t = utf8(w);
			if (w.countChar32() > 1) { longer.push_back({cost, t}); continue; }
			if (const std::string& p = reading(w[0]); vowel(p)) { lines[p].insert({cost, t}); syllables.insert(p); }
			for (auto& r : more[w]) { lines[r].insert({cost, t}); syllables.insert(r); }
		}
		std::sort(longer.begin(), longer.end());
		if (longer.size() > 30000) longer.resize(30000);
		for (auto& l : longer)
		{
			// a word's readings: what WORDS says about a part of it, else each character's
			const UnicodeString w = UnicodeString::fromUTF8(l.text), s = by(*simple, w);
			std::vector<std::set<std::string>> each(w.length());	// (all of them are in the first plane)
			for (auto& k : known)
			{
				const int at = s.length() == w.length() ? s.indexOf(k.first) : -1;
				if (at < 0) continue;
				size_t from = 0;
				for (int i = at; i < at + k.first.length(); i++, from = k.second.find(' ', from) + 1)
					if (each[i].empty()) each[i].insert(k.second.substr(from, k.second.find(' ', from) - from));
			}
			std::vector<std::string> ways = {""};
			for (int i = 0; i < w.length(); i++)
			{
				if (each[i].empty())
				{
					if (vowel(reading(w[i]))) each[i].insert(reading(w[i]));
					if (either.indexOf(w[i]) >= 0) for (auto& r : more[UnicodeString(w[i])]) each[i].insert(r);
				}
				std::vector<std::string> next;
				for (auto& a : ways) for (auto& b : each[i]) next.push_back(a + b);
				ways = next;
			}
			for (auto& r : ways) lines[r].insert(l);
		}
		// a syllable not finished: the most used characters it can become
		std::map<std::string, std::set<Word>> begun;
		for (auto& s : syllables)
			for (size_t n = 1; n < s.size(); n++)
				if (!syllables.count(s.substr(0, n)))
					for (auto& w : lines[s])
						if (w.text.size() == 3) begun[s.substr(0, n) + "*"].insert(w);
		size_t bytes = 0;
		for (auto& [k, v] : begun) lines[k] = v;
		std::ofstream out(std::string(argv[1]) + (trad ? "/zh-hant.txt" : "/zh-cn.txt"), std::ios::binary);
		for (auto& [k, v] : lines)
		{
			std::string l = k;
			int n = 0;
			std::set<std::string> had;
			for (auto& w : v)
				if (had.insert(w.text).second && n++ < (k.back() == '*' ? 27 : 200)) l += " " + w.text;
			out << l << "\n";
			bytes += l.size() + 1;
		}
		std::cerr << (trad ? "zh-hant " : "zh-cn ") << words.size() << " words, " << lines.size() << " lines, " << syllables.size() << " syllables, " << bytes << " bytes\n";
	}
}
