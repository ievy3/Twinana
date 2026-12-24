#pragma once
#include <algorithm>
#include <cstdint>

namespace app
{
	// Where a text that's too long for its place stands: it rests at its beginning, flows round once, rests again.
	struct Flow
	{
		static constexpr uint32_t REST = 1500, FRAME = 33;	// ms
		int off = 0;	// how far it has gone; 0: it rests
		int next = 0;	// ms till it looks different

		// ms: since it was chosen. whole: one round, the text and the gap behind it. speed: how much of that in a second
		static Flow at(uint32_t ms, int whole, float speed)
		{
			const uint32_t round = REST + (uint32_t)(std::max(1, whole) * 1000.f / speed), in = ms % round;
			if (in < REST) return {0, (int)(REST - in)};
			return {std::clamp((int)((in - REST) * speed / 1000), 1, std::max(1, whole - 1)), (int)FRAME};
		}
	};
}
