#include <pch.h>
#include "hash.h"

#include <random>
#include <array>
#define XXH_INLINE_ALL
#include <xxhash.h>

namespace engine
{
    UID xxh3(const uint8_t* data, size_t len)
    {
        return XXH3_64bits(data, len);
    }

    UID genUID()
    {
        thread_local std::mt19937_64 gen = [] {
            std::random_device rd;
            std::seed_seq seq{ rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd() };
            return std::mt19937_64(seq);
            }();

        return gen();
    }

	UID mergeXXH3(const std::vector<UID>& crc)
	{
		return xxh3(reinterpret_cast<const uint8_t*>(crc.data()), crc.size() * sizeof(UID));
	}
}