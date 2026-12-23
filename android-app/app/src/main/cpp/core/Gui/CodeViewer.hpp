#pragma once
#include <cstddef>

namespace casioemu
{
	const int DEBUG_BREAKPOINT = 1;
	const int DEBUG_STEP = 2;
	const int DEBUG_RET_TRACE = 4;

	class CodeViewer
	{
	public:
		inline static CodeViewer *instance = nullptr;
		int debug_flags = 0;
		bool TryTrigBP(size_t csr, size_t pc, bool is_ret = false) { (void)csr; (void)pc; (void)is_ret; return false; }
	};
}
