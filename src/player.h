#pragma once
#include "hls.h"
#include "sound.h"
#include <SDL.h>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct AVFrame;

namespace app
{
	enum class PlayState { Idle, Loading, Buffering, Playing, Ended, Error };

	// A live channel, from Twitch's playlist to pictures and sound. Two threads a session (one downloads, one decodes),
	// SDL's audio callback plays, and the main thread asks for the picture that is due: the sound is the clock.
	//   play() and stop() return at once: the session before is told to end and lets go by itself.
	class Player
	{
	public:
		~Player();
		void play(const std::string& login, const std::string& quality, int capHeight);
		void stop();

		PlayState state() const;
		std::string error() const;	// a word for the UI: "offline", "forbidden"..., or a technical text
		bool ad() const;	// an advert is on
		std::vector<Variant> variants() const;
		int current() const;	// which of them plays, -1 not known yet
		// The picture due now if it isn't the one given last, else nullptr. Valid until the next call.
		const AVFrame* frame();
		int msToNext() const;	// when to ask again
		struct Stats { int shown = 0, dropped = 0; double bufferSeconds = 0; bool late = false; };
		Stats stats() const;
		static int running();	// threads still winding down
		void openAudio();	// (play() does it too; opened, the device stays so)
		void click(MenuSound::Kind k, int volume);	// one of the menu's own sounds

	private:
		struct Session;
		static void onAudio(void* self, Uint8* out, int bytes);
		void stream(int16_t* out, size_t want);
		std::shared_ptr<Session> now() const;
		mutable std::mutex lock;	// guards s against the audio thread
		std::shared_ptr<Session> s;
		SDL_AudioDeviceID device = 0;
		Uint32 triedAt = 0;	// to open it
		MenuSound menu;
		AVFrame* shown = nullptr;
	};
}
