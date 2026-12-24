#include "touch.h"
#include <algorithm>
#include <cerrno>
#include <poll.h>
#include <unistd.h>
#ifdef __linux__
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#endif

namespace app
{
#ifdef __linux__
	static bool testBit(const unsigned long* bits, int n)
	{
		return (bits[n / (8 * sizeof(long))] >> (n % (8 * sizeof(long)))) & 1;
	}

	bool BottomTouch::start(const std::string& fragment, std::function<void(Pointer)> cb)
	{
		onPointer = std::move(cb);
		DIR* d = opendir("/dev/input");
		if (!d) return false;
		while (dirent* e = readdir(d))
		{
			if (strncmp(e->d_name, "event", 5)) continue;
			// the device's real place in sysfs is what tells the two panels' touchscreens apart (not the name, not the
			// event number, which can change from boot to boot)
			char link[512], real[PATH_MAX];
			snprintf(link, sizeof link, "/sys/class/input/%s/device", e->d_name);
			if (!realpath(link, real) || !strstr(real, fragment.c_str())) continue;
			std::string path = std::string("/dev/input/") + e->d_name;
			int f = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
			if (f < 0) continue;
			// a touchscreen reports absolute X/Y, multitouch or not; anything else at that path is skipped
			unsigned long abs[ABS_MAX / (8 * sizeof(long)) + 1] = {};
			ioctl(f, EVIOCGBIT(EV_ABS, sizeof abs), abs);
			bool mt = testBit(abs, ABS_MT_POSITION_X) && testBit(abs, ABS_MT_POSITION_Y);
			if (!mt && !(testBit(abs, ABS_X) && testBit(abs, ABS_Y)))
			{
				close(f);
				continue;
			}
			// (zero-initialised: an ioctl that fails leaves them as they were, and garbage here only shows on Linux)
			input_absinfo ax = {}, ay = {};
			ioctl(f, EVIOCGABS(mt ? ABS_MT_POSITION_X : ABS_X), &ax);
			ioctl(f, EVIOCGABS(mt ? ABS_MT_POSITION_Y : ABS_Y), &ay);
			minX = ax.minimum; maxX = ax.maximum; minY = ay.minimum; maxY = ay.maximum;
			fingers.slots = mt && testBit(abs, ABS_MT_SLOT);
			fd = f;
			break;
		}
		closedir(d);
		if (fd < 0 || pipe(stopPipe) < 0) return false;
		thread = std::thread([this] { run(); });
		return true;
	}

	void Fingers::event(int type, int code, int value, const Out& out)
	{
		Finger& f = finger[slot];
		auto put = [&](bool down) { f.landed |= down; f.down = down; };
		if (type == EV_ABS && code == ABS_MT_SLOT && slots) slot = std::clamp(value, 0, MOST - 1);
		else if (type == EV_ABS && (code == ABS_MT_POSITION_X || (code == ABS_X && !slots))) { f.x = value; f.moved = true; }
		else if (type == EV_ABS && (code == ABS_MT_POSITION_Y || (code == ABS_Y && !slots))) { f.y = value; f.moved = true; }
		else if (type == EV_ABS && code == ABS_MT_TRACKING_ID && (slots || (value >= 0) != f.down)) put(value >= 0);	// (without slots it comes with every report)
		else if (type == EV_KEY && code == BTN_TOUCH && !slots && (value != 0) != f.down) put(value != 0);
		else if (type == EV_SYN && code == SYN_REPORT)
		{
			// a report is complete only here: X and Y of the same moment
			auto lift = [&] { out(Pointer::Up, finger[followed].x, finger[followed].y); followed = -1; };
			if (followed >= 0 && !finger[followed].down) lift();
			for (int i = 0; i < MOST; i++)
			{
				if (!finger[i].landed) continue;
				if (followed >= 0) lift();
				followed = i;
				out(Pointer::Down, finger[i].x, finger[i].y);
				if (!finger[i].down) lift();
			}
			if (followed >= 0 && finger[followed].moved && !finger[followed].landed) out(Pointer::Move, finger[followed].x, finger[followed].y);
			for (auto& each : finger) each.landed = each.moved = false;
		}
	}

	void BottomTouch::run()
	{
		const Fingers::Out out = [this](Pointer::Kind kind, int x, int y) {
			onPointer({kind, maxX > minX ? (x - minX) / (float)(maxX - minX) : 0, maxY > minY ? (y - minY) / (float)(maxY - minY) : 0});
		};
		for (;;)
		{
			// the pipe wakes the poll for stop(): a thread blocked in read() could not be joined
			pollfd fds[2] = {{stopPipe[0], POLLIN, 0}, {fd, POLLIN, 0}};
			if (poll(fds, 2, -1) < 0)
			{
				if (errno == EINTR) continue;	// SIGCONT after a sleep lands here
				return;
			}
			if (fds[0].revents) return;
			input_event ev[64];
			ssize_t r;
			while ((r = read(fd, ev, sizeof ev)) > 0)
				for (size_t i = 0; i < r / sizeof *ev; i++) fingers.event(ev[i].type, ev[i].code, ev[i].value, out);
			if (r < 0 && errno != EAGAIN) return;	// the device went away
		}
	}

	void BottomTouch::stop()
	{
		if (!thread.joinable()) return;
		char c = 'q';
		if (write(stopPipe[1], &c, 1) < 0) {}
		thread.join();
		close(stopPipe[0]);
		close(stopPipe[1]);
		close(fd);
		fd = -1;
	}
#else
	// a computer: no evdev; the caller falls back to SDL's mouse on the bottom window
	bool BottomTouch::start(const std::string&, std::function<void(Pointer)>)
	{
		fd = stopPipe[0] = stopPipe[1] = -1;	// (the fields only Linux reads, touched so -Wextra stays quiet)
		minX = maxX = minY = maxY = 0;
		return false;
	}
	void Fingers::event(int, int, int, const Out&) {}
	void BottomTouch::run() {}
	void BottomTouch::stop() {}
#endif
}
