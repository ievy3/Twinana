#pragma once
#include <SDL.h>

namespace app
{
	// The colours the app draws with, dark or light. What stands on a picture or on a strong colour (the stream's title
	// over the video, LIVE) is white in both, so those aren't here.
	struct Theme
	{
		bool light;
		SDL_Color bg, bar, card, focus;	// the ground, the strips at its edges, a box on it, the box that's chosen
		SDL_Color ink, dim, faint;	// text, from strong to weak
		SDL_Color accent, lilac;	// headings and values; a category's name
		SDL_Color key, forMe;	// the keyboard's main key; behind a chat message to the user
	};
	extern Theme theme;
	void setTheme(bool light);
}
