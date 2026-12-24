#include "sound.h"
#include <algorithm>
#include <cmath>

namespace app
{
	// one note: in within a millisecond and a half, then dying away, down to nothing at its end
	static void note(std::vector<float>& w, float ms, float hertz, float peak)
	{
		constexpr float TURN = 6.2831853f, RATE = MenuSound::RATE;
		const size_t n = (size_t)(ms * RATE / 1000);
		for (size_t i = 0; i < n; i++)
		{
			const float t = i / RATE, left = (n - i) / (float)n;
			const float loud = std::min(1.f, t / .0015f) * std::exp(-3.f * i / n) * std::min(1.f, left * 5);
			w.push_back(peak * loud * (std::sin(TURN * hertz * t) + .22f * std::sin(2 * TURN * hertz * t)));
		}
	}

	const std::vector<float>& MenuSound::wave(Kind k)
	{
		static const std::vector<std::vector<float>> all = [] {
			std::vector<std::vector<float>> a(KINDS);
			note(a[Move], 28, 1320, .22f);
			note(a[Choose], 45, 880, .30f);
			note(a[Choose], 85, 1320, .34f);
			note(a[Back], 45, 880, .30f);
			note(a[Back], 85, 587, .36f);
			return a;
		}();
		return all[k];
	}

	void MenuSound::play(Kind k, int volume)
	{
		if (volume <= 0) return;
		const auto& w = wave(k);
		std::lock_guard<std::mutex> g(m);
		voices[next] = {&w, 0, std::min(volume, 100) / (float)USUAL};
		next = (next + 1) % 4;
	}

	void MenuSound::mix(int16_t* out, size_t n)
	{
		std::lock_guard<std::mutex> g(m);
		for (auto& v : voices)
		{
			if (!v.wave) continue;
			const size_t end = std::min(n, v.wave->size() - v.at);
			for (size_t i = 0; i < end; i++)
			{
				const int s = (int)std::lround((*v.wave)[v.at + i] * v.gain * 32767);
				for (int c = 0; c < 2; c++) out[i * 2 + c] = (int16_t)std::clamp(out[i * 2 + c] + s, -32768, 32767);
			}
			v.at += end;
			if (v.at == v.wave->size()) v.wave = nullptr;
		}
	}
}
