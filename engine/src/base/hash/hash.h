#include <pch.h>

namespace engine
{
	typedef uint64_t UID;
	UID xxh3(const uint8_t* data, size_t len);
	UID genUID();
	UID mergeXXH3(const std::vector<UID>& crc);
}