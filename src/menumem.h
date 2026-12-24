#pragma once
#include <string>
#include <vector>

namespace app
{
	// BananaOS's home menu stays in memory while an app runs, and with it what it has already freed but not handed back.
	// bin/menutrim (src/menutrim.c, from Peel 3DS) has it do that, once, in some milliseconds. As in Peel only where it has
	// been tried: the RG DS Plus with BananaOS 0.7.0, 0.8.0 or 0.8.1.
	// root: "" but in the tests
	bool menuMemoryKnown(const std::string& root = "");
	std::vector<int> menuPids(const std::string& root = "");
	long residentKb(int pid, const std::string& root = "");	// -1: no such program
	void freeMenuMemory(const std::string& helper);	// blocks until it's done or has given up (5 s): for a worker thread
}
