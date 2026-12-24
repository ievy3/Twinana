#include "player.h"
#include "buffering.h"
#include "applog.h"
#include "http.h"
#include "twitch.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <thread>
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

namespace app
{
	namespace
	{
		constexpr int RATE = MenuSound::RATE, CHANNELS = 2, DEVICE_SAMPLES = 1024;
		constexpr int64_t SECOND = 1000000;	// every time below is in microseconds
		constexpr size_t MAX_SEGMENTS = 5;	// downloaded and waiting: about ten seconds
		std::atomic<int> alive{0};

		int64_t ticks()
		{
			return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	}

	int Player::running() { return alive.load(); }

	struct Player::Session
	{
		std::string login, quality;
		int cap = 480;
		std::atomic<bool> quit{false};

		// what the UI reads
		mutable std::mutex m;
		std::condition_variable cv;	// anything below changed
		PlayState state = PlayState::Loading;
		std::string error;
		std::vector<Variant> variants;
		int current = -1;

		// download -> decode
		struct Piece { std::string data; bool fresh = false, ad = false; };	// fresh: timestamps start again here
		std::deque<Piece> pieces;
		size_t offset = 0;	// how much of the first piece was read
		bool noMore = false;
		std::atomic<bool> adNow{false};

		// decode -> screen
		std::deque<AVFrame*> frames;	// ->pts in microseconds on the session's own line of time
		int shown = 0, dropped = 0, dry = 0;	// pictures; and how often the sound ran out
		std::atomic<bool> late{false};

		// decode -> speakers, and the clock
		std::vector<int16_t> ring = std::vector<int16_t>((size_t)RATE * 6 * CHANNELS);
		size_t head = 0, held = 0;	// in stereo samples
		int64_t ringEnd = 0;	// the time of the sample after the last one held
		bool flowing = false, hasAudio = true, drained = false;
		int64_t clockAt = 0, clockTicks = 0;

		~Session() { for (auto f : frames) av_frame_free(&f); }

		// (all with m held)
		int64_t clock() const
		{
			if (!flowing) return clockAt;
			int64_t since = ticks() - clockTicks;
			// between two calls of the device the clock goes on by itself, but not past a device that stopped asking
			return clockAt + (hasAudio ? std::min<int64_t>(since, SECOND / 10) : since);
		}
		int64_t heldTime() const { return (int64_t)held * SECOND / RATE; }

		void fail(const std::string& why, PlayState st = PlayState::Error)
		{
			std::lock_guard<std::mutex> g(m);
			error = why;
			state = st;
			noMore = true;
			cv.notify_all();
			logf("player: %s: %s", login.c_str(), why.c_str());
		}

		void nap(int ms)
		{
			std::unique_lock<std::mutex> g(m);
			cv.wait_for(g, std::chrono::milliseconds(ms), [this] { return quit.load(); });
		}

		// ---- downloading ---------------------------------------------------------------------------------------------

		bool tune(Http& http, std::string& url)
		{
			Twitch tw(http);
			std::string why;
			auto v = tw.variants(login, why);
			if (quit) return false;
			if (v.empty()) { std::lock_guard<std::mutex> g(m); error = why; return false; }
			int pick = chooseVariant(v, quality, cap);
			std::lock_guard<std::mutex> g(m);
			variants = v;
			current = pick;
			url = v[pick].url;
			logf("player: %s: %s (%dx%d %.0f fps, %d kbit/s) of %zu", login.c_str(), v[pick].name.c_str(), v[pick].width, v[pick].height,
				v[pick].fps, v[pick].bandwidth / 1000, v.size());
			return true;
		}

		void download()
		{
			Http http(&quit);
			std::string url;
			if (!tune(http, url))
			{
				if (!quit) fail(error, error == "offline" ? PlayState::Ended : PlayState::Error);
				return;
			}
			long long next = -1;
			bool gap = true;	// the first piece starts the line of time
			int bad = 0;
			std::string map;
			while (!quit)
			{
				HttpResult r = http.get(url, 4u << 20);
				Playlist p = r.ok() ? parseMedia(r.body) : Playlist{};
				if (quit) return;
				if (!p.valid)
				{
					// The address dies when the stream ends, and also just by age: asked for again, which tells which
					logf("player: playlist: %ld %s", r.status, r.error.c_str());
					if (++bad > 5) { fail(r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error); return; }
					nap(bad * 700);
					if (r.status >= 400 && !tune(http, url))
					{
						if (quit) return;
						if (error == "offline") break;
					}
					else if (r.status >= 400) { next = -1; gap = true; }
					continue;
				}
				bad = 0;
				if (next < 0 && !p.segments.empty()) next = p.segments[p.segments.size() > 3 ? p.segments.size() - 3 : 0].seq;
				bool any = false;
				for (auto& s : p.segments)
				{
					if (s.seq < next) continue;
					if (s.seq > next) { logf("player: %lld segment(s) missed", s.seq - next); gap = true; }
					{
						std::unique_lock<std::mutex> g(m);
						cv.wait(g, [this] { return quit || pieces.size() < MAX_SEGMENTS; });
					}
					if (quit) return;
					HttpResult d = http.get(s.url);
					if (!d.ok() && !quit) d = http.get(s.url);
					if (quit) return;
					next = s.seq + 1;
					any = true;
					if (!d.ok()) { logf("player: segment: %ld %s", d.status, d.error.c_str()); gap = true; continue; }
					Piece piece;
					piece.fresh = gap || s.discontinuity || s.map != map;
					piece.ad = s.ad;
					if (!s.map.empty() && piece.fresh)
					{
						HttpResult h = http.get(s.map, 4u << 20);
						if (!h.ok()) { gap = true; continue; }
						piece.data = h.body;
					}
					map = s.map;
					piece.data += d.body;
					gap = false;
					std::lock_guard<std::mutex> g(m);
					pieces.push_back(std::move(piece));
					cv.notify_all();
				}
				if (p.ended) break;
				// a new segment comes every couple of seconds: look again a little sooner than that
				nap(any ? (int)(std::min(p.target, 2.0) * 500) : 500);
			}
			std::lock_guard<std::mutex> g(m);
			noMore = true;
			cv.notify_all();
		}

		// ---- decoding ------------------------------------------------------------------------------------------------

		// FFmpeg reads the pieces as one endless file; it ends where the timestamps start again
		bool groupStarted = false;
		static int readPieces(void* self, uint8_t* buf, int size)
		{
			Session& s = *(Session*)self;
			std::unique_lock<std::mutex> g(s.m);
			for (;;)
			{
				if (s.quit) return AVERROR_EXIT;
				if (!s.pieces.empty())
				{
					Piece& p = s.pieces.front();
					if (s.offset == 0 && p.fresh && s.groupStarted) return AVERROR_EOF;
					if (s.offset < p.data.size())
					{
						s.groupStarted = true;
						s.adNow = p.ad;
						int n = (int)std::min<size_t>(size, p.data.size() - s.offset);
						memcpy(buf, p.data.data() + s.offset, n);
						s.offset += n;
						return n;
					}
					s.pieces.pop_front();
					s.offset = 0;
					s.cv.notify_all();
					continue;
				}
				if (s.noMore) return AVERROR_EOF;
				s.cv.wait(g);
			}
		}
		static int interrupted(void* self) { return ((Session*)self)->quit ? 1 : 0; }

		static AVCodecContext* openDecoder(AVStream* st)
		{
			const AVCodec* c = avcodec_find_decoder(st->codecpar->codec_id);
			if (!c) return nullptr;
			AVCodecContext* x = avcodec_alloc_context3(c);
			avcodec_parameters_to_context(x, st->codecpar);
			x->pkt_timebase = st->time_base;
			if (c->type == AVMEDIA_TYPE_VIDEO)
			{
				// everything cheap on four Cortex-A55s: a thread a core, the fast paths, and no loop filter on pictures
				// that no other one is built from (a flaw there lasts one picture)
				x->thread_count = std::clamp((int)std::thread::hardware_concurrency(), 1, 4);
				x->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
				x->flags2 |= AV_CODEC_FLAG2_FAST;
				x->skip_loop_filter = AVDISCARD_NONREF;
			}
			if (avcodec_open2(x, c, nullptr) < 0) avcodec_free_context(&x);
			return x;
		}

		int64_t lineEnd = AV_NOPTS_VALUE;	// where the next group is joined on

		void pushSound(const uint8_t* data, int samples, int64_t pts)
		{
			std::unique_lock<std::mutex> g(m);
			const int16_t* in = (const int16_t*)data;
			const size_t cap = ring.size() / CHANNELS;
			auto put = [&](const int16_t* from, size_t n) {
				for (size_t i = 0; i < n; i++)
				{
					size_t at = (head + held) % cap;
					ring[at * 2] = from ? from[i * 2] : 0;
					ring[at * 2 + 1] = from ? from[i * 2 + 1] : 0;
					held++;
				}
				ringEnd += (int64_t)n * SECOND / RATE;
			};
			if (held == 0) ringEnd = pts;
			// a hole in the sound is filled with silence and an overlap cut, or picture and sound would drift apart
			int64_t off = pts - ringEnd;
			if (off > SECOND / 20 && off < 2 * SECOND)
			{
				size_t n = std::min<size_t>(off * RATE / SECOND, cap - held);
				put(nullptr, n);
			}
			else if (off < -SECOND / 20 && off > -2 * SECOND)
			{
				int cut = (int)std::min<int64_t>(samples, -off * RATE / SECOND);
				in += cut * CHANNELS;
				samples -= cut;
			}
			else ringEnd = pts;
			while (samples > 0 && !quit)
			{
				size_t room = cap - held;
				if (room == 0) { cv.wait_for(g, std::chrono::milliseconds(50)); continue; }
				size_t n = std::min<size_t>(room, samples);
				put(in, n);
				in += n * CHANNELS;
				samples -= (int)n;
			}
			startIfReady();
		}

		void startIfReady()	// (m held)
		{
			if (flowing) return;
			bool ready = hasAudio ? heldTime() >= PREBUFFER || (drained && held) : frames.size() >= 12 || (drained && !frames.empty());
			if (!ready) return;
			clockAt = hasAudio ? ringEnd - heldTime() : frames.front()->pts;
			clockTicks = ticks();
			flowing = true;
			state = PlayState::Playing;
		}

		void pushPicture(AVFrame* f, int64_t pts)
		{
			f->pts = pts;
			std::unique_lock<std::mutex> g(m);
			Room room;
			auto past = [&] { return flowing && frames.size() > 1 && frames[1]->pts <= clock(); };
			while (!quit && (room = roomForPicture(frames.size(), flowing, hasAudio, heldTime(), past())) != Room::Take)
			{
				if (room == Room::Wait) { cv.wait_for(g, std::chrono::milliseconds(20)); continue; }
				av_frame_free(&frames.front());
				frames.pop_front();
				dropped++;
			}
			if (quit) { g.unlock(); av_frame_free(&f); return; }
			frames.push_back(f);
			startIfReady();
		}

		// one run of pieces whose timestamps belong together. False: the session is over
		bool group()
		{
			{
				std::unique_lock<std::mutex> g(m);
				cv.wait(g, [this] { return quit || noMore || !pieces.empty(); });
				if (quit || pieces.empty()) return false;
				groupStarted = false;
			}
			bool mp4;
			{
				std::lock_guard<std::mutex> g(m);
				auto& d = pieces.front().data;
				mp4 = d.size() > 8 && (!memcmp(d.data() + 4, "ftyp", 4) || !memcmp(d.data() + 4, "styp", 4));
			}
			const int size = 32 * 1024;
			AVIOContext* io = avio_alloc_context((uint8_t*)av_malloc(size), size, 0, this, readPieces, nullptr, nullptr);
			io->seekable = 0;
			AVFormatContext* fc = avformat_alloc_context();
			fc->pb = io;
			fc->interrupt_callback = {interrupted, this};
			fc->probesize = 1 << 20;
			fc->max_analyze_duration = SECOND;
			fc->fps_probe_size = 2;
			AVCodecContext *vc = nullptr, *ac = nullptr;
			SwrContext* swr = nullptr;
			AVPacket* pkt = av_packet_alloc();
			AVFrame* f = av_frame_alloc();
			int vi = -1, ai = -1;
			int64_t shift = AV_NOPTS_VALUE;
			bool ok = avformat_open_input(&fc, nullptr, av_find_input_format(mp4 ? "mp4" : "mpegts"), nullptr) >= 0;	// (frees fc if not)
			if (ok && avformat_find_stream_info(fc, nullptr) >= 0)
			{
				vi = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
				ai = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
				if (vi >= 0) vc = openDecoder(fc->streams[vi]);
				if (ai >= 0) ac = openDecoder(fc->streams[ai]);
				std::lock_guard<std::mutex> g(m);
				hasAudio = ac != nullptr;
			}
			if (vc || ac) logf("player: group: video %s %dx%d, sound %s", vc ? vc->codec->name : "-", vc ? vc->width : 0, vc ? vc->height : 0, ac ? ac->codec->name : "-");

			auto micro = [](int64_t t, AVRational tb) { return av_rescale_q(t, tb, AVRational{1, (int)SECOND}); };
			auto pictures = [&] {
				while (!quit && avcodec_receive_frame(vc, f) >= 0)
				{
					int64_t t = f->best_effort_timestamp;
					bool good = t != AV_NOPTS_VALUE && (f->format == AV_PIX_FMT_YUV420P || f->format == AV_PIX_FMT_YUVJ420P);
					if (!good) { av_frame_unref(f); continue; }
					int64_t pts = micro(t, fc->streams[vi]->time_base) + shift;
					AVFrame* keep = av_frame_alloc();
					av_frame_move_ref(keep, f);
					lineEnd = std::max(lineEnd, pts + SECOND / 60);
					pushPicture(keep, pts);
				}
			};
			std::vector<uint8_t> pcm;
			auto sound = [&] {
				while (!quit && avcodec_receive_frame(ac, f) >= 0)
				{
					if (!swr)
					{
						AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
						swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_S16, RATE, &f->ch_layout, (AVSampleFormat)f->format, f->sample_rate, 0, nullptr);
						if (!swr || swr_init(swr) < 0) { swr_free(&swr); av_frame_unref(f); return; }
					}
					int max = swr_get_out_samples(swr, f->nb_samples);
					pcm.resize((size_t)std::max(max, 0) * 2 * CHANNELS);
					uint8_t* out = pcm.data();
					int n = swr_convert(swr, &out, max, (const uint8_t**)f->extended_data, f->nb_samples);
					if (n > 0 && f->best_effort_timestamp != AV_NOPTS_VALUE)
					{
						int64_t pts = micro(f->best_effort_timestamp, fc->streams[ai]->time_base) + shift;
						lineEnd = std::max(lineEnd, pts + (int64_t)n * SECOND / RATE);
						pushSound(pcm.data(), n, pts);
					}
					av_frame_unref(f);
				}
			};

			while ((vc || ac) && !quit && av_read_frame(fc, pkt) >= 0)
			{
				bool video = pkt->stream_index == vi && vc, audio = pkt->stream_index == ai && ac;
				int64_t t = pkt->dts != AV_NOPTS_VALUE ? pkt->dts : pkt->pts;
				if ((video || audio) && t != AV_NOPTS_VALUE)
				{
					int64_t at = micro(t, fc->streams[pkt->stream_index]->time_base);
					if (shift == AV_NOPTS_VALUE) shift = (lineEnd == AV_NOPTS_VALUE ? 0 : lineEnd) - at;
					if (video)
					{
						int64_t behind;
						{
							std::lock_guard<std::mutex> g(m);
							behind = flowing ? clock() - (at + shift) : 0;
						}
						// Decoding fell behind the sound: leave out the pictures nothing depends on, then all up to the
						// next whole one, till it caught up
						AVDiscard skip = vc->skip_frame;
						if (behind > SECOND) skip = AVDISCARD_NONKEY;
						else if (behind > SECOND * 15 / 100 && skip == AVDISCARD_DEFAULT) skip = AVDISCARD_NONREF;
						else if (behind < SECOND / 20 && (skip != AVDISCARD_NONKEY || (pkt->flags & AV_PKT_FLAG_KEY))) skip = AVDISCARD_DEFAULT;
						if (skip != vc->skip_frame) logf("player: %.2f s behind: skip level %d", behind / 1e6, (int)skip);
						vc->skip_frame = skip;
						late = skip != AVDISCARD_DEFAULT;
						if (avcodec_send_packet(vc, pkt) >= 0) pictures();
					}
					else if (avcodec_send_packet(ac, pkt) >= 0) sound();
				}
				av_packet_unref(pkt);
			}
			if (vc && !quit && shift != AV_NOPTS_VALUE) { avcodec_send_packet(vc, nullptr); pictures(); }
			if (ac && !quit && shift != AV_NOPTS_VALUE) { avcodec_send_packet(ac, nullptr); sound(); }

			const bool nothing = !vc && !ac;
			avcodec_free_context(&vc);
			avcodec_free_context(&ac);
			swr_free(&swr);
			av_frame_free(&f);
			av_packet_free(&pkt);
			if (ok) avformat_close_input(&fc);
			av_freep(&io->buffer);
			avio_context_free(&io);
			if (nothing && !quit)
			{
				// nothing FFmpeg could open in these pieces: past them, or this would try the same bytes forever
				logf("player: a group that can't be read, skipped");
				std::unique_lock<std::mutex> g(m);
				while (!pieces.empty() && (!pieces.front().fresh || offset > 0 || !groupStarted))
				{
					pieces.pop_front();
					offset = 0;
					groupStarted = true;
				}
				cv.notify_all();
			}
			return !quit;
		}

		void decode()
		{
			while (group()) {}
			if (quit) return;
			std::unique_lock<std::mutex> g(m);
			drained = true;
			startIfReady();
			// what's decoded is still to be seen and heard
			while (!quit && (held > 0 || !frames.empty())) cv.wait_for(g, std::chrono::milliseconds(100));
			if (state != PlayState::Error && state != PlayState::Ended) state = PlayState::Ended;
			flowing = false;
		}
	};

	std::shared_ptr<Player::Session> Player::now() const
	{
		std::lock_guard<std::mutex> g(lock);
		return s;
	}

	void Player::onAudio(void* self, Uint8* out, int bytes)
	{
		memset(out, 0, bytes);
		const size_t want = bytes / (2 * CHANNELS);
		((Player*)self)->stream((int16_t*)out, want);
		((Player*)self)->menu.mix((int16_t*)out, want);
	}

	void Player::stream(int16_t* o, size_t want)
	{
		auto s = now();
		if (!s) return;
		std::lock_guard<std::mutex> g(s->m);
		if (!s->flowing || !s->hasAudio) return;
		const size_t cap = s->ring.size() / CHANNELS;
		size_t n = std::min(want, s->held);
		for (size_t i = 0; i < n; i++)
		{
			size_t at = (s->head + i) % cap;
			o[i * 2] = s->ring[at * 2];
			o[i * 2 + 1] = s->ring[at * 2 + 1];
		}
		// what's heard now is what was handed over one buffer ago
		s->clockAt = s->ringEnd - s->heldTime() - (int64_t)DEVICE_SAMPLES * SECOND / RATE;
		s->clockTicks = ticks();
		s->head = (s->head + n) % cap;
		s->held -= n;
		if (n < want && !s->drained)
		{
			// ran dry: silence, and the picture held, till there's enough again
			s->flowing = false;
			if (s->state == PlayState::Playing) s->state = PlayState::Buffering;
			s->dry++;
			logf("player: buffering");
		}
		s->cv.notify_all();
	}

	void Player::openAudio()
	{
		if (device) return;
		triedAt = SDL_GetTicks();
		SDL_AudioSpec want = {}, got = {};
		want.freq = RATE;
		want.format = AUDIO_S16SYS;
		want.channels = CHANNELS;
		want.samples = DEVICE_SAMPLES;
		want.callback = onAudio;
		want.userdata = this;
		if (!SDL_WasInit(SDL_INIT_AUDIO)) SDL_InitSubSystem(SDL_INIT_AUDIO);
		device = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
		if (!device) { logf("audio: %s", SDL_GetError()); return; }
		logf("audio: %s, %d Hz, %d samples", SDL_GetCurrentAudioDriver(), got.freq, got.samples);
		// left open (silent) between channels, and from the start with the menu's sounds on: each start of a stream starts
		// the RG DS Plus's amplifiers again, and a start can leave a speaker mute
		SDL_PauseAudioDevice(device, 0);
	}

	// (nothing is kept for later: clicks that found no device would all be heard at once with the first stream)
	void Player::click(MenuSound::Kind k, int volume)
	{
		if (volume <= 0) return;
		if (!device && SDL_GetTicks() - triedAt > 5000) openAudio();
		if (device) menu.play(k, volume);
	}

	void Player::play(const std::string& login, const std::string& quality, int cap)
	{
		stop();
		openAudio();
		auto n = std::make_shared<Session>();
		n->login = login;
		n->quality = quality;
		n->cap = cap;
		{
			std::lock_guard<std::mutex> g(lock);
			s = n;
		}
		alive += 2;
		std::thread([n] { n->download(); alive--; }).detach();
		std::thread([n] { n->decode(); alive--; }).detach();
	}

	void Player::stop()
	{
		std::shared_ptr<Session> old;
		{
			std::lock_guard<std::mutex> g(lock);
			old.swap(s);
		}
		if (!old) return;
		std::lock_guard<std::mutex> g(old->m);
		if (old->shown) logf("player: %s: %d pictures shown, %d left out, stopped to buffer %d times", old->login.c_str(), old->shown, old->dropped, old->dry);
		old->quit = true;
		old->cv.notify_all();
	}

	Player::~Player()
	{
		stop();
		if (device) SDL_CloseAudioDevice(device);
		av_frame_free(&shown);
	}

	PlayState Player::state() const { auto p = now(); if (!p) return PlayState::Idle; std::lock_guard<std::mutex> g(p->m); return p->state; }
	std::string Player::error() const { auto p = now(); if (!p) return ""; std::lock_guard<std::mutex> g(p->m); return p->error; }
	bool Player::ad() const { auto p = now(); return p && p->adNow; }
	std::vector<Variant> Player::variants() const { auto p = now(); if (!p) return {}; std::lock_guard<std::mutex> g(p->m); return p->variants; }
	int Player::current() const { auto p = now(); if (!p) return -1; std::lock_guard<std::mutex> g(p->m); return p->current; }

	const AVFrame* Player::frame()
	{
		auto p = now();
		if (!p) return nullptr;
		std::unique_lock<std::mutex> g(p->m);
		AVFrame* due = nullptr;
		if (p->flowing)
		{
			int64_t c = p->clock() + SECOND / 120;	// (half a refresh early rather than half late)
			while (!p->frames.empty() && p->frames.front()->pts <= c)
			{
				if (due) { p->dropped++; av_frame_free(&due); }
				due = p->frames.front();
				p->frames.pop_front();
			}
		}
		else if (!p->shown && !p->frames.empty())
		{
			// the first picture at once, while the sound is still being gathered
			due = av_frame_clone(p->frames.front());
		}
		if (!due) return nullptr;
		p->shown++;
		if (p->frames.size() < 24) p->cv.notify_all();
		g.unlock();
		av_frame_free(&shown);
		shown = due;
		return shown;
	}

	int Player::msToNext() const
	{
		auto p = now();
		if (!p) return 1000;
		std::lock_guard<std::mutex> g(p->m);
		if (p->state == PlayState::Error || p->state == PlayState::Ended) return 1000;
		if (!p->flowing || p->frames.empty()) return p->current >= 0 && !p->variants.empty() && p->variants[p->current].audioOnly() ? 250 : 15;
		return (int)std::clamp<int64_t>((p->frames.front()->pts - p->clock()) / 1000, 1, 100);
	}

	Player::Stats Player::stats() const
	{
		Stats o;
		auto p = now();
		if (!p) return o;
		std::lock_guard<std::mutex> g(p->m);
		o.shown = p->shown;
		o.dropped = p->dropped;
		o.late = p->late;
		o.bufferSeconds = p->heldTime() / 1e6 + p->pieces.size() * 2.0;
		return o;
	}
}
