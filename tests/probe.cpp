// The real thing without a screen: the busiest live channel (or the one named) tuned in for some seconds, and what came
// out. Needs the network: probe [login|-] [quality] [seconds]
#include "applog.h"
#include "chat.h"
#include "http.h"
#include "player.h"
#include "twitch.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C"
{
#include <libavutil/frame.h>
}
using namespace app;
int main(int argc, char** argv)
{
	SDL_Init(SDL_INIT_AUDIO);
	httpInit();
	std::string login = argc > 1 && strcmp(argv[1], "-") ? argv[1] : "", quality = argc > 2 ? argv[2] : "auto";
	int seconds = argc > 3 ? atoi(argv[3]) : 12;
	if (login.empty())
	{
		Http http;
		Twitch t(http);
		auto top = t.top("");
		auto cat = t.categories();
		auto ko = t.top("KO");
		logf("top %zu (%s), categories %zu (%s), Korean %zu (%s)", top.items.size(), top.error.c_str(), cat.items.size(), cat.error.c_str(), ko.items.size(), ko.error.c_str());
		if (top.items.empty()) return 1;
		auto in = t.inCategory(cat.items.empty() ? "Just Chatting" : cat.items[0].name, "");
		logf("in %s: %zu", cat.items.empty() ? "?" : cat.items[0].name.c_str(), in.items.size());
		login = top.items[0].login;
	}
	Player p;
	Chat c;
	c.start(login, [] {});
	p.play(login, quality, 480);
	Uint32 t0 = SDL_GetTicks(), first = 0, playing = 0;
	int pictures = 0, messages = 0;
	int64_t last = 0, worst = 0;
	while (SDL_GetTicks() - t0 < seconds * 1000u)
	{
		if (const AVFrame* f = p.frame())
		{
			if (!first) first = SDL_GetTicks() - t0;
			if (pictures && f->pts > last) worst = std::max<int64_t>(worst, f->pts - last);
			last = f->pts;
			pictures++;
		}
		if (!playing && p.state() == PlayState::Playing) playing = SDL_GetTicks() - t0;
		messages += (int)c.take().size();
		SDL_Delay(p.msToNext());
	}
	auto s = p.stats();
	double run = playing ? (seconds * 1000 - playing) / 1000.0 : 0;
	logf("state %d %s; first picture %u ms, playing %u ms; %d pictures = %.1f a second; dropped %d; longest step %.0f ms; %.1f s ahead; %d messages",
		(int)p.state(), p.error().c_str(), first, playing, pictures, run > 0 ? pictures / run : 0, s.dropped, worst / 1000.0, s.bufferSeconds, messages);
	p.stop();
	c.stop();
	Uint32 e = SDL_GetTicks();
	while ((Player::running() || Chat::running()) && SDL_GetTicks() - e < 4000) SDL_Delay(10);
	logf("threads ended after %u ms (%d left)", SDL_GetTicks() - e, Player::running() + Chat::running());
	bool good = pictures > 0 && playing && !Player::running();
	_Exit(good ? 0 : 1);
}
