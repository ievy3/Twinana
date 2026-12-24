#pragma once
#include <SDL.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace app
{
	// Pictures from Twitch (previews, box art, emotes), downloaded and decoded on threads of their own. Each arrives as
	// an SDL user event of the type given to start(): data1 an ImageResult to delete.
	struct ImageResult
	{
		int panel = 0;
		std::string url;
		SDL_Surface* picture = nullptr;	// nullptr: it couldn't be had
		~ImageResult() { SDL_FreeSurface(picture); }
	};
	class ImageLoader
	{
	public:
		void start(Uint32 event);
		void stop();	// tells the threads; doesn't wait for a download
		// the latest asked for comes first: after a fast scroll, what's on screen before what went past
		void request(int panel, const std::string& url);
		static int running();

	private:
		struct Shared
		{
			std::mutex m;
			std::condition_variable cv;
			std::deque<std::pair<int, std::string>> queue;
			std::set<std::pair<int, std::string>> asked;
			std::atomic<bool> quit{false};
			Uint32 event = 0;
		};
		std::shared_ptr<Shared> s;
	};
	SDL_Surface* decodeImage(const std::string& data);
}
