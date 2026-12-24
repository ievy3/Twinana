#pragma once
#include <cstddef>
#include <cstdint>

namespace app
{
	constexpr int64_t PREBUFFER = 800000;	// microseconds of sound held before it starts, and after it ran dry

	// What the decoder does with one more picture. Two rules matter:
	// - While nothing plays, nothing makes room either, so waiting then would be waiting forever: the way on is always to
	//   decode further, till there's sound enough to start (enough, never a scrap: a scrap is over before a slow screen
	//   has taken one picture, and that would repeat without end).
	// - A picture whose successor is due as well will never be shown. When the screen stands still for a while (a card
	//   that's slow to write, say) such pictures must not keep the sound behind them from being decoded.
	enum class Room { Take, Wait, DropOldest };
	inline Room roomForPicture(size_t pictures, bool playing, bool hasAudio, int64_t soundHeld, bool oldestIsPast)
	{
		constexpr size_t ENOUGH = 24, MOST = 90;	// (90 of 720p are 124 MB)
		if (pictures < ENOUGH) return Room::Take;
		if (!playing) return pictures < MOST ? Room::Take : Room::DropOldest;
		if (oldestIsPast) return Room::DropOldest;
		// More than enough only while the sound is short: in the stream it can come after its pictures, and stopping for
		// them would keep it from ever arriving
		if (pictures < MOST && hasAudio && soundHeld <= 300000) return Room::Take;
		return Room::Wait;
	}
}
