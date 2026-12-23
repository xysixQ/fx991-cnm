#pragma once
#include "../Config.hpp"

namespace casioemu
{
	class Emulator;

	class Peripheral
	{
	protected:
		Emulator &emulator;

		bool require_frame;

	public:
		Peripheral(Emulator &emulator);
		virtual void Initialise();
		virtual void Uninitialise();
		virtual void Tick();
		virtual void TickAfterInterrupts();
		virtual void Frame();
		virtual void Reset();
		virtual bool GetRequireFrame();
		virtual ~Peripheral();
	};
}
