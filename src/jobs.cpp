#include "jobs.h"
#include <thread>

namespace app
{
	static std::atomic<int> alive{0};
	int Jobs::running() { return alive.load(); }

	void Jobs::start(Uint32 event, int workers)
	{
		s = std::make_shared<Shared>();
		s->event = event;
		for (int i = 0; i < workers; i++)
		{
			alive++;
			std::thread([p = s] {
				{
					Http http(&p->quit);
					for (;;)
					{
						Job j;
						{
							std::unique_lock<std::mutex> g(p->m);
							p->cv.wait(g, [&] { return p->quit || !p->queue.empty(); });
							if (p->quit) break;
							j = std::move(p->queue.front());
							p->queue.pop_front();
						}
						Done* d = new Done(j(http));
						SDL_Event e = {};
						e.type = p->event;
						e.user.data1 = d;
						if (p->quit || SDL_PushEvent(&e) <= 0) delete d;
					}
				}
				alive--;
			}).detach();
		}
	}

	void Jobs::run(Job j)
	{
		std::lock_guard<std::mutex> g(s->m);
		s->queue.push_back(std::move(j));
		s->cv.notify_one();
	}

	void Jobs::stop()
	{
		if (!s) return;
		std::lock_guard<std::mutex> g(s->m);
		s->quit = true;
		s->cv.notify_all();
	}
}
