// The pages behind the last two settings: what the buttons do, and the app itself (its version, a new one, the credits).
#include "app.h"
#include "applog.h"
#include "lang.h"
#include "theme.h"
#include "version.h"

namespace app
{
	void App::openSub(int page)
	{
		sub = page;
		aboutRow = 0;
		refresh();
	}

	void App::actSub(Button b)
	{
		refresh();
		if (b == Button::B || (sub == GUIDE && b == Button::A)) { openSub(0); return; }
		if (sub != ABOUT) return;
		if (b == Button::Up || b == Button::Down) aboutRow = update == Update::Off ? 0 : !aboutRow;
		else if (b == Button::A && aboutRow == 0) pressUpdate();
		else if ((b == Button::A || b == Button::Left || b == Button::Right) && aboutRow == 1) { store.set.updates = !store.set.updates; changes++; store.save(); }
	}

	// ---- a new version -------------------------------------------------------------------------------------------------

	void App::lookForUpdate(bool asked)
	{
		updateAt = 0;
		if (update != Update::Idle && update != Update::Latest && update != Update::None && update != Update::Failed) return;
		update = Update::Looking;
		jobs.run([=](Http& h) -> Jobs::Done {
			Release r;
			const std::string why = look(h, r);
			return [=] {
				const bool news = why.empty() && compareVersions(r.version, VERSION) > 0;
				logf("update: %s", !why.empty() ? why.c_str() : (r.version + (news ? " is out" : " is the latest")).c_str());
				updateError = why;
				release = news ? r : Release();
				update = news ? Update::Found : why.empty() ? Update::Latest : why == "none" ? Update::None : asked ? Update::Failed : Update::Idle;
				if (news && !asked && !watching) toast(tr("Twinana {1} is out  ·  tap to see", r.version), 7000, [this] { if (!watching) { setTab(SETTINGS); toSetting(ABOUT); openSub(ABOUT); } });
				refresh();
			};
		});
		refresh();
	}

	void App::pressUpdate()
	{
		if (update == Update::Ready) { restart = quit = true; return; }
		if (update != Update::Found && !(update == Update::Failed && !release.version.empty())) { lookForUpdate(true); return; }
		update = Update::Loading;
		*updatePercent = 0;
		aside.run([=, r = release, percent = updatePercent, to = folder](Http& h) -> Jobs::Done {
			const std::string why = fetch(h, to, r, *percent);
			return [=] {
				update = why.empty() ? Update::Ready : Update::Failed;
				updateError = why;
				if (!why.empty() && why != "space") release = Release();	// (it can have been replaced: "Try again" looks again)
				if (sub != ABOUT && !watching) toast(why.empty() ? tr("The update is ready: restart in Settings") : tr("The update couldn't be downloaded"), 5000);
				refresh();
			};
		});
		refresh();
	}

	void App::drawAbout()
	{
		auto line = [&](const std::string& s, int y, int size, SDL_Color c, bool bold = false) { bottom.label(16, y, s, size, W - 32, c, bold, 0); };
		line("Twinana", HEAD_H + 14, 30, theme.accent, true);
		line(tr("Unofficial, not made by Twitch · v{1}", VERSION), HEAD_H + 62, 15, theme.dim);
		line(tr("Made by {1}", AUTHOR), HEAD_H + 98, 17, theme.ink);
		line(std::string("github.com/") + REPOSITORY + "  ·  GPL-3.0-or-later", HEAD_H + 126, 14, theme.dim);

		if (update == Update::Off)
		{
			line(tr("New versions come from where this one was installed"), HEAD_H + 190, 16, theme.dim);	// (a build that isn't in a bundle's folder)
			return;
		}
		percentShown = *updatePercent;
		std::string value, note;
		switch (update)
		{
		case Update::Looking: value = tr("Looking") + std::string("…"); break;
		case Update::Latest: value = tr("This is the newest"); break;
		case Update::None: value = tr("Nothing released yet"); break;
		case Update::Found:
			value = tr("Download {1}", release.version) + "  ▶";
			note = tr("{1} MB. Settings and favorites stay as they are.", std::to_string((release.size + 500000) / 1000000));
			break;
		case Update::Loading: value = tr("Downloading") + std::string("  ") + std::to_string(percentShown) + "%"; break;
		case Update::Ready:
			value = tr("Restart now") + std::string("  ▶");
			note = tr("The update is ready, and is installed at the next start.");
			break;
		case Update::Failed:
			value = tr("Try again") + std::string("  ▶");
			note = updateError == "space" ? tr("There isn't enough space on the card") :
				updateError == "damaged" || updateError == "unpack" ? tr("The download was damaged. Nothing was changed.") : explain(updateError);
			break;
		default: value = tr("Look for a new version") + std::string("  ▶");
		}
		drawRow(HEAD_H + 176, aboutRow == 0, tr("Update"), value, [this](int) { aboutRow = 0; pressUpdate(); });
		drawRow(HEAD_H + 212, aboutRow == 1, tr("Look for updates at the start"), "◀  " + std::string(store.set.updates ? tr("On") : tr("Off")) + "  ▶", [this](int) {
			aboutRow = 1;
			store.set.updates = !store.set.updates;
			store.save();
		});
		if (!note.empty()) line(note, HEAD_H + 260, 15, theme.dim);
	}

	void App::drawCredits()
	{
		struct { const char *what, *licence; } const PARTS[] = {
			{"FFmpeg 7.1.1", "LGPL 2.1"},
			{"banana-os-app-dev-guide, tonywei92", "MIT"},
			{"menutrim from Peel 3DS, Noctil Patchworks", "GPL 3"},
			{"stb_image, Sean Barrett", "MIT"},
			{"QR Code generator, Project Nayuki", "MIT"},
			{"Noto Sans CJK, Thai, Arabic, Noto Color Emoji", "OFL 1.1"},
			{"DejaVu Sans", "Bitstream Vera, Arev"},
			{"ICU 74", "Unicode, BSD"}};
		top.label(20, 20, tr("Made with"), 24, W - 40, theme.accent, true);
		int y = 70;
		for (auto& p : PARTS)
		{
			const int w = top.width(p.licence, 14);
			top.label(20, y, p.what, 17, W - 60 - w, theme.ink);
			top.text(W - 20 - w, y + 2, p.licence, 14, theme.dim);
			y += 35;
		}
		top.fill(20, y + 4, W - 40, 1, theme.faint);
		top.label(20, y + 16, tr("Emotes") + std::string(": Twitch, 7TV, BetterTTV, FrankerFaceZ"), 15, W - 40, theme.dim);
		top.label(20, y + 44, tr("The licenses are in {1}", "share/twinana/licenses"), 14, W - 40, theme.dim);
	}

	// what each button does: in the lists on the top panel, while watching on the bottom one
	void App::drawGuide(Panel& p, bool watch)
	{
		struct Key { const char *key, *does; };
		static const Key LISTS[] = {{"▲▼◀▶", N_("Move")}, {"A", N_("Watch or open")}, {"B", N_("Back")}, {"X", N_("Add to the favorites, or remove")},
			{"Y", N_("The streams' language")}, {"L  R", N_("The tab before or after")}, {"Start", N_("Look again, or search")},
			{"Select", N_("Bottom screen off, any button lights it")}, {"F + Start", N_("Quit")}};
		static const Key STREAM[] = {{"A", N_("Pause, or back to the live stream")}, {"B", N_("Back to the lists")}, {"X", N_("Add to the favorites, or remove")},
			{"Y", N_("Quality and sleep timer")}, {"L  R", N_("The stream before or after")}, {"▲▼", N_("Scroll the chat")}, {"L2  R2", N_("Smaller or larger chat text")},
			{"L3", N_("Fill the screen, or the whole picture")}, {"Start", N_("Write in chat, signed in")}, {"Select", N_("Bottom screen off, any button lights it")}};
		int y = watch ? HEAD_H + 6 : 14, step = watch ? 35 : 44;
		p.label(20, y, watch ? tr("While watching") : tr("In the lists"), watch ? 18 : 22, W - 40, theme.accent, true);
		y += watch ? 34 : 46;
		const Key* const keys = watch ? STREAM : LISTS;
		const int n = watch ? sizeof STREAM / sizeof *STREAM : sizeof LISTS / sizeof *LISTS, size = watch ? 16 : 17;
		for (int i = 0; i < n; i++, y += step)
		{
			p.round(20, y, 104, step - 5, 7, theme.card);
			p.label(26, y + (step - 5 - 15 * 3 / 2) / 2, keys[i].key, 15, 92, theme.ink, true, 0);
			p.label(140, y + (step - 5 - size * 3 / 2) / 2, tr(keys[i].does), size, W - 160, theme.ink);
		}
	}
}
