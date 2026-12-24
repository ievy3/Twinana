#include "images.h"
#include "http.h"
#include <cstring>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 4096
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "../third_party/stb_image.h"
#pragma GCC diagnostic pop

namespace app
{
	static std::atomic<int> alive{0};
	int ImageLoader::running() { return alive.load(); }

	SDL_Surface* decodeImage(const std::string& data)
	{
		int w = 0, h = 0, n = 0;
		unsigned char* px = stbi_load_from_memory((const unsigned char*)data.data(), (int)data.size(), &w, &h, &n, 4);
		if (!px) return nullptr;
		SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
		if (s)
			for (int y = 0; y < h; y++) memcpy((char*)s->pixels + (size_t)y * s->pitch, px + (size_t)y * w * 4, (size_t)w * 4);
		stbi_image_free(px);
		return s;
	}

	void ImageLoader::start(Uint32 event)
	{
		s = std::make_shared<Shared>();
		s->event = event;
		for (int i = 0; i < 3; i++)
		{
			alive++;
			std::thread([p = s] {
				{
					Http http(&p->quit);
					for (;;)
					{
						std::pair<int, std::string> job;
						{
							std::unique_lock<std::mutex> g(p->m);
							p->cv.wait(g, [&] { return p->quit || !p->queue.empty(); });
							if (p->quit) break;
							job = p->queue.back();
							p->queue.pop_back();
						}
						HttpResult r = http.get(job.second, 4u << 20);
						if (p->quit) break;
						auto* out = new ImageResult;
						out->panel = job.first;
						out->url = job.second;
						if (r.ok()) out->picture = decodeImage(r.body);
						{
							std::lock_guard<std::mutex> g(p->m);
							p->asked.erase(job);
						}
						SDL_Event e = {};
						e.type = p->event;
						e.user.data1 = out;
						if (SDL_PushEvent(&e) <= 0) delete out;
					}
				}
				alive--;
			}).detach();
		}
	}

	void ImageLoader::request(int panel, const std::string& url)
	{
		std::lock_guard<std::mutex> g(s->m);
		if (!s->asked.insert({panel, url}).second) return;
		s->queue.push_back({panel, url});
		if (s->queue.size() > 80)
		{
			s->asked.erase(s->queue.front());
			s->queue.pop_front();
		}
		s->cv.notify_one();
	}

	void ImageLoader::stop()
	{
		if (!s) return;
		std::lock_guard<std::mutex> g(s->m);
		s->quit = true;
		s->cv.notify_all();
	}
}
