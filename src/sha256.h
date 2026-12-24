#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace app
{
	// A file's fingerprint, piece by piece (FIPS 180-4)
	class Sha256
	{
	public:
		void add(const void* data, size_t n);
		std::string hex();	// 64 lowercase digits; nothing can be added after it

	private:
		void block(const uint8_t* p);
		uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
		uint8_t part[64];
		uint64_t size = 0;
	};
}
