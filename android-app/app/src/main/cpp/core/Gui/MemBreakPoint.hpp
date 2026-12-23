#pragma once
#include <cstddef>

namespace casioemu
{
	class MemBreakPoint
	{
	public:
		inline static MemBreakPoint *instance = nullptr;
		void TryTrigBp(size_t offset, bool is_write) { (void)offset; (void)is_write; }
	};
}
