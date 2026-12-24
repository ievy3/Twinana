#include "gfx.h"
#include "logo_shapes.h"
#include <algorithm>
#include <cmath>

namespace app
{
	// The logo in the panel's own pixels, so it's as sharp on one as on the other. The same way tools/make-logo.py draws
	// it: a polygon over the other, four lines in each row, each line's cover exact at both its ends.
	static SDL_Texture* drawLogo(SDL_Renderer* ren, int n, SDL_Color play)
	{
		SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, n, n, 32, SDL_PIXELFORMAT_ARGB8888);
		if (!s) return nullptr;
		std::vector<float> colour(n * n * 4), cover(n), cuts;	// (r, g, b multiplied by the cover, 0..1)
		const int shapes = sizeof LOGO_SHAPES / sizeof *LOGO_SHAPES;
		for (int i = 0; i < shapes; i++)
		{
			const LogoShape& shape = LOGO_SHAPES[i];
			const bool last = i == shapes - 1;
			const float c[4] = {(last ? play.r : shape.r) / 255.f, (last ? play.g : shape.g) / 255.f, (last ? play.b : shape.b) / 255.f, 1};
			auto at = [&](int k) { const LogoPoint& p = LOGO_POINTS[shape.from + k % shape.count]; return SDL_FPoint{(p.x + 1000) * n / 2000.f, (p.y + 1000) * n / 2000.f}; };
			for (int row = 0; row < n; row++)
			{
				std::fill(cover.begin(), cover.end(), 0.f);
				bool any = false;
				for (int line = 0; line < 4; line++)
				{
					const float y = row + (line + .5f) / 4;
					cuts.clear();
					for (int k = 0; k < shape.count; k++)
					{
						const SDL_FPoint a = at(k), b = at(k + 1);
						if ((a.y <= y) != (b.y <= y)) cuts.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
					}
					std::sort(cuts.begin(), cuts.end());
					for (size_t k = 0; k + 1 < cuts.size(); k += 2)
					{
						const float l = std::max(0.f, cuts[k]), r = std::min((float)n, cuts[k + 1]);
						for (int x = (int)l; x < n && x < r; x++) cover[x] += std::max(0.f, std::min(r, x + 1.f) - std::max(l, (float)x)) / 4;
						any = true;
					}
				}
				if (!any) continue;
				for (int x = 0; x < n; x++)
					for (int k = 0; k < 4; k++) { float& p = colour[(row * n + x) * 4 + k]; p = c[k] * cover[x] + p * (1 - cover[x]); }
			}
		}
		for (int y = 0; y < n; y++)
		{
			auto* to = (Uint32*)((Uint8*)s->pixels + y * s->pitch);
			for (int x = 0; x < n; x++)
			{
				const float* p = &colour[(y * n + x) * 4];
				auto byte = [&](int k) { return (Uint32)std::clamp((int)std::lround(p[3] > 0 ? p[k] / p[3] * 255 : 0), 0, 255); };
				to[x] = (Uint32)std::clamp((int)std::lround(p[3] * 255), 0, 255) << 24 | byte(0) << 16 | byte(1) << 8 | byte(2);
			}
		}
		SDL_Texture* t = SDL_CreateTextureFromSurface(ren, s);
		SDL_FreeSurface(s);
		return t;
	}

	void Panel::logo(int x, int y, int size, SDL_Color play)
	{
		const int n = std::max(8, (int)std::lround(size * scale));
		const Uint32 colour = (Uint32)play.r << 16 | (Uint32)play.g << 8 | play.b;
		if (!mark || markSize != n || markPlay != colour)
		{
			if (mark) SDL_DestroyTexture(mark);
			mark = drawLogo(ren, n, play);
			markSize = n;
			markPlay = colour;
		}
		const SDL_Rect to = {(int)std::lround(x * scale), (int)std::lround(y * scale), n, n};
		if (mark) SDL_RenderCopy(ren, mark, nullptr, &to);
	}
}
