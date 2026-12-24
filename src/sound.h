#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace app
{
	// The menu's own sounds, made in code: a tick as the choice moves, two notes up to choose, two down to go back.
	// play() comes from the main thread, mix() from the sound device's.
	class MenuSound
	{
	public:
		enum Kind { Move, Choose, Back, KINDS };
		static constexpr int RATE = 48000;
		static constexpr int USUAL = 60;	// the volume, in percent, at which they're as loud as BananaOS's own
		void play(Kind k, int volume);	// 0..100
		void mix(int16_t* out, size_t n);	// added to n stereo samples
		static const std::vector<float>& wave(Kind k);

	private:
		struct Voice { const std::vector<float>* wave = nullptr; size_t at = 0; float gain = 0; };
		std::mutex m;
		Voice voices[4];	// (one begun before the last has died away doesn't cut it off, which would click)
		int next = 0;
	};
}
