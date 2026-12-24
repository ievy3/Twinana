#pragma once
#include "http.h"
#include <SDL.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>

namespace app
{
	// Work that waits on the network, off the main thread. A job runs on a worker and returns what to do with its result;
	// that part comes back as an SDL user event (data1: a Done to call and delete) and runs on the main thread, so
	// nothing on screen is ever touched from two threads.
	class Jobs
	{
	public:
		typedef std::function<void()> Done;
		typedef std::function<Done(Http&)> Job;
		void start(Uint32 event, int workers = 2);
		void run(Job j);
		void stop();
		static int running();

	private:
		struct Shared
		{
			std::mutex m;
			std::condition_variable cv;
			std::deque<Job> queue;
			std::atomic<bool> quit{false};
			Uint32 event = 0;
		};
		std::shared_ptr<Shared> s;
	};
}
