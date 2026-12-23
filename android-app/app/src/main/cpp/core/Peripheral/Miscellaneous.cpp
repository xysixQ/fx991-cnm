#include "Miscellaneous.hpp"

#include "../Logger.hpp"
#include "../Emulator.hpp"
#include "../Chipset/Chipset.hpp"
#include "../Chipset/CPU.hpp"

#include <android/log.h>
#include <sstream>
#include <iomanip>

#define BATT_TAG "CasioEmu-Batt"

namespace casioemu
{
	constexpr uint16_t Miscellaneous::addr [];

	void Miscellaneous::Initialise()
	{
		region_dsr.Setup(0xF000, 1, "Miscellaneous/DSR", this, [](MMURegion *region, size_t) {
			return (uint8_t)((Miscellaneous *)region->userdata)->emulator.chipset.cpu.reg_dsr;
		}, [](MMURegion *region, size_t, uint8_t data) {
			((Miscellaneous *)region->userdata)->emulator.chipset.cpu.reg_dsr = data;
		}, emulator);

		// * TODO: figure out what these are

		int n_byte;
		switch (emulator.hardware_id)
		{
		case HW_ES_PLUS:
			n_byte = 5;
			break;
		case HW_CLASSWIZ:
			n_byte = 13;
			break;
		case HW_CLASSWIZ_II:
			n_byte = 13;
			break;
		default:
			PANIC("Unknown hardware_id\n");
		}
		for (int i = 0; i < n_byte; ++ i)
	{
		std::ostringstream stream;
		stream << "Miscellaneous/Unknown/" << std::hex << std::uppercase << addr[i] << "*1";
		region[i].Setup(addr[i], 1, stream.str(), &data[i],
			[](MMURegion *region, size_t) -> uint8_t {
				uint8_t v = *(uint8_t *)region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R %04X -> %02X", (int)region->base, v);
				return v;
			},
			[](MMURegion *region, size_t, uint8_t d) {
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W %04X <- %02X", (int)region->base, d);
				*(uint8_t *)region->userdata = d;
			}, emulator);
	}
	region_F048.Setup(0xF048, 8, "Miscellaneous/Unknown/F048*8", &data_F048,
		[](MMURegion *region, size_t offset) -> uint8_t {
			uint64_t *v = (uint64_t *)region->userdata;
			int byte = (int)(offset - region->base);
			uint8_t b = (*v >> (byte * 8)) & 0xFF;
			__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R F048.%X -> %02X", byte, b);
			return b;
		},
		[](MMURegion *region, size_t offset, uint8_t d) {
			uint64_t *v = (uint64_t *)region->userdata;
			int byte = (int)(offset - region->base);
			*v &= ~(0xFFULL << (byte * 8));
			*v |= (uint64_t)d << (byte * 8);
			__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W F048.%X <- %02X", byte, d);
		}, emulator);
	region_F220.Setup(0xF220, 4, "Miscellaneous/Unknown/F220*4", &data_F220,
		[](MMURegion *region, size_t offset) -> uint8_t {
			uint32_t *v = (uint32_t *)region->userdata;
			int byte = (int)(offset - region->base);
			uint8_t b = (*v >> (byte * 8)) & 0xFF;
			__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R F220.%X -> %02X", byte, b);
			return b;
		},
		[](MMURegion *region, size_t offset, uint8_t d) {
			uint32_t *v = (uint32_t *)region->userdata;
			int byte = (int)(offset - region->base);
			*v &= ~(0xFFu << (byte * 8));
			*v |= (uint32_t)d << (byte * 8);
			__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W F220.%X <- %02X", byte, d);
		}, emulator);
		if(emulator.hardware_id != HW_ES_PLUS) {
			region_F0D0.Setup(0xF0D0, 1, "Miscellaneous/Battery/F0D0", this, [](MMURegion *region, size_t) {
				Miscellaneous* m = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R F0D0 -> %02X", m->data_F0D0);
				return m->data_F0D0;
			}, [](MMURegion *region, size_t, uint8_t data) {
				Miscellaneous* m = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W F0D0 <- %02X", data);
				m->data_F0D0 = data;
			}, emulator);
			region_F0D2.Setup(0xF0D2, 1, "Miscellaneous/Battery/F0D2", this, [](MMURegion *region, size_t) {
				Miscellaneous* m = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R F0D2 -> %02X", m->data_F0D2);
				return m->data_F0D2;
			}, [](MMURegion *region, size_t, uint8_t data) {
				Miscellaneous* m = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W F0D2 <- %02X", data);
				m->data_F0D2 = data;
			}, emulator);
			region_F0D1.Setup(0xF0D1, 1, "Miscellaneous/Battery/F0D1", this, [](MMURegion *region, size_t offset) {
				Miscellaneous* miscellaneous = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "R F0D1 -> %02X", miscellaneous->data_F0D1);
				return miscellaneous->data_F0D1;
			}, [](MMURegion *region, size_t offset, uint8_t data) {
				Miscellaneous* miscellaneous = (Miscellaneous*) region->userdata;
				__android_log_print(ANDROID_LOG_INFO, BATT_TAG, "W F0D1 <- %02X (D0=%02X D2=%02X)", data, miscellaneous->data_F0D0, miscellaneous->data_F0D2);
				if(miscellaneous->data_F0D0 == 3 && miscellaneous->data_F0D2 == 0 && data == 5) {
					miscellaneous->data_F0D1 = 6;
					return;
				}
				miscellaneous->data_F0D1 = data;
			}, emulator);
		}
	}
	
}
