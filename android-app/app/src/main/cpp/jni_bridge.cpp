#include <jni.h>
#include <android/bitmap.h>
#include <android/log.h>

#include <cstring>
#include <stdexcept>
#include <cstdio>

#include "core/Emulator.hpp"
#include "core/Chipset/Chipset.hpp"
#include "core/Chipset/CPU.hpp"
#include "core/Chipset/MMU.hpp"
#include "core/Peripheral/Keyboard.hpp"
#include "core/Peripheral/BatteryBackedRAM.hpp"

#define LOG_TAG "CasioEmu"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using namespace casioemu;

static Emulator *get_emu(jlong handle)
{
	return reinterpret_cast<Emulator *>(handle);
}

extern "C"
{

JNIEXPORT jlong JNICALL
Java_com_casioemu_emu_EmuNative_create(JNIEnv *env, jclass, jstring model_path)
{
	const char *path = env->GetStringUTFChars(model_path, nullptr);
	Emulator *emu = nullptr;
	try
	{
		emu = new Emulator(std::string(path));
	}
	catch (const std::exception &e)
	{
		LOGE("failed to create emulator: %s\n", e.what());
	}
	env->ReleaseStringUTFChars(model_path, path);
	return reinterpret_cast<jlong>(emu);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_destroy(JNIEnv *, jclass, jlong handle)
{
	if (!handle)
		return;
	delete get_emu(handle);
}

JNIEXPORT jintArray JNICALL
Java_com_casioemu_emu_EmuNative_getSize(JNIEnv *env, jclass, jlong handle)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return nullptr;
	jintArray arr = env->NewIntArray(2);
	jint data[2] = { emu->fb_width, emu->fb_height };
	env->SetIntArrayRegion(arr, 0, 2, data);
	return arr;
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_step(JNIEnv *, jclass, jlong handle, jint elapsed_ms)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return;
	emu->Step((unsigned int)elapsed_ms);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_render(JNIEnv *env, jclass, jlong handle, jobject bitmap)
{
	Emulator *emu = get_emu(handle);
	if (!emu || !bitmap)
		return;

	AndroidBitmapInfo info;
	if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS)
		return;
	if (info.width != (uint32_t)emu->fb_width || info.height != (uint32_t)emu->fb_height)
		return;

	void *pixels = nullptr;
	if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
		return;
	const uint8_t *src = reinterpret_cast<const uint8_t *>(emu->framebuffer.data());
	uint8_t *dst = reinterpret_cast<uint8_t *>(pixels);
	uint32_t src_stride = (uint32_t)emu->fb_width * 4;
	for (uint32_t y = 0; y < (uint32_t)emu->fb_height; ++y)
		memcpy(dst + y * info.stride, src + y * src_stride, src_stride);
	AndroidBitmap_unlockPixels(env, bitmap);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_renderLcd(JNIEnv *env, jclass, jlong handle, jobject bitmap)
{
	Emulator *emu = get_emu(handle);
	if (!emu || !bitmap)
		return;
	if (emu->lcd_bitmap_w <= 0 || emu->lcd_bitmap_h <= 0)
		return;
	if (emu->lcd_bitmap.empty())
		return;

	AndroidBitmapInfo info;
	if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS)
		return;
	if (info.width != (uint32_t)emu->lcd_bitmap_w || info.height != (uint32_t)emu->lcd_bitmap_h)
		return;

	void *pixels = nullptr;
	if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
		return;
	const uint8_t *src = reinterpret_cast<const uint8_t *>(emu->lcd_bitmap.data());
	uint8_t *dst = reinterpret_cast<uint8_t *>(pixels);
	uint32_t src_stride = (uint32_t)emu->lcd_bitmap_w * 4;
	for (uint32_t y = 0; y < (uint32_t)emu->lcd_bitmap_h; ++y)
		memcpy(dst + y * info.stride, src + y * src_stride, src_stride);
	AndroidBitmap_unlockPixels(env, bitmap);
}

JNIEXPORT jintArray JNICALL
Java_com_casioemu_emu_EmuNative_getLcdSize(JNIEnv *env, jclass, jlong handle)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return nullptr;
	jintArray arr = env->NewIntArray(2);
	jint data[2] = { emu->lcd_bitmap_w, emu->lcd_bitmap_h };
	env->SetIntArrayRegion(arr, 0, 2, data);
	return arr;
}

JNIEXPORT jintArray JNICALL
Java_com_casioemu_emu_EmuNative_getLcdRect(JNIEnv *env, jclass, jlong handle)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return nullptr;
	jintArray arr = env->NewIntArray(4);
	jint data[4] = { emu->lcd_rect[0], emu->lcd_rect[1], emu->lcd_rect[2], emu->lcd_rect[3] };
	env->SetIntArrayRegion(arr, 0, 4, data);
	return arr;
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_touchPress(JNIEnv *, jclass, jlong handle, jint x, jint y)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return;
	emu->TouchPress(x, y);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_touchRelease(JNIEnv *, jclass, jlong handle)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return;
	emu->TouchRelease();
}

JNIEXPORT jint JNICALL
Java_com_casioemu_emu_EmuNative_touchUpdate(JNIEnv *env, jclass, jlong handle, jintArray coords, jint count)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return 0;
	if (coords == nullptr || count <= 0)
	{
		emu->TouchRelease();
		return 0;
	}
	jint *carr = env->GetIntArrayElements(coords, nullptr);
	bool changed = emu->TouchUpdate(reinterpret_cast<const int *>(carr), count);
	env->ReleaseIntArrayElements(coords, carr, JNI_ABORT);
	return changed ? 1 : 0;
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_setPaused(JNIEnv *, jclass, jlong handle, jboolean paused)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return;
	emu->SetPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_setLcdBackground(JNIEnv *, jclass, jlong handle, jboolean transparent)
{
    Emulator *emu = get_emu(handle);
    if (!emu)
        return;
    emu->lcd_bg_transparent = (transparent == JNI_TRUE);
    emu->CompositeFrame();
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_requestReset(JNIEnv *, jclass, jlong handle)
{
    Emulator *emu = get_emu(handle);
    if (!emu)
        return;
    uint16_t dbg_pc = emu->chipset.cpu.reg_pc.raw;
    uint16_t dbg_csr = emu->chipset.cpu.reg_csr.raw;
    __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
        "BEFORE Reset: CSR=%04X PC=%04X", dbg_csr, dbg_pc);
    emu->chipset.Reset();
    uint16_t dbg_sp = emu->chipset.mmu.ReadCode(0);
    uint16_t dbg_vec = emu->chipset.mmu.ReadCode(2);
    __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
        "AFTER Reset: SP=%04X reset_vec=%04X (INT_RESET pending)", dbg_sp, dbg_vec);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_injectKey(JNIEnv *, jclass, jlong handle, jint code, jboolean pressed)
{
    Emulator *emu = get_emu(handle);
    if (!emu)
        return;
    __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
        "injectKey: code=%02X pressed=%d", (uint8_t)code, (int)pressed);
    emu->chipset.keyboard->PressButtonByCode((uint8_t)code, pressed == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_writeInput(JNIEnv *env, jclass, jlong handle, jint start_mmu, jbyteArray bytes, jboolean pressOk)
{
    Emulator *emu = get_emu(handle);
    if (!emu) return;
    char *ram = casioemu::BatteryBackedRAM::rom_addr;
    if (!ram) {
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Inject", "rom_addr NULL");
        return;
    }
    int ram_base = (emu->hardware_id == casioemu::HW_CLASSWIZ) ? 0xD000 : 0x9000;
    int offset = start_mmu - ram_base;
    jsize len = env->GetArrayLength(bytes);
    jbyte *cbytes = env->GetByteArrayElements(bytes, nullptr);
    for (jsize i = 0; i < len && offset + i < 0x6000; i++) {
        ram[offset + i] = (char)(cbytes[i]);
    }
    if (offset + len < 0x6000) ram[offset + len] = 0;
    env->ReleaseByteArrayElements(bytes, cbytes, JNI_ABORT);
    __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Inject",
        "wrote %d bytes to 0x%04X, pressOk=%d", (int)len, (int)start_mmu, (int)pressOk);
    if (pressOk == JNI_TRUE) {
        emu->chipset.keyboard->PressButtonByCode((uint8_t)0x60, true);
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Inject", "OK key pressed (release controlled by caller)");
    }
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_corruptRAMAndReset(JNIEnv *, jclass, jlong handle)
{
    Emulator *emu = get_emu(handle);
    if (!emu)
        return;
    uint16_t dbg_pc = emu->chipset.cpu.reg_pc.raw;
    __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
        "corruptRAMAndReset: BEFORE CSR=%04X PC=%04X", emu->chipset.cpu.reg_csr.raw, dbg_pc);

    char *ram = casioemu::BatteryBackedRAM::rom_addr;
    if (ram)
    {
        size_t half = 0x3000;
        for (size_t i = 0; i < half; i++)
            ram[i] = (uint8_t)(i & 0xFF);
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
            "corruptRAMAndReset: RAM[0..0x%X] corrupted", (unsigned)half);
    }
    else
    {
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Reset",
            "corruptRAMAndReset: rom_addr is NULL, skip");
    }

    emu->chipset.Reset();
}

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_dumpRAM(JNIEnv *env, jclass, jlong handle, jint start_mmu, jint length, jint dump_id)
{
    Emulator *emu = get_emu(handle);
    if (!emu) return;
    char *ram = casioemu::BatteryBackedRAM::rom_addr;
    if (!ram) {
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Dump", "rom_addr NULL");
        return;
    }
    int ram_base = (emu->hardware_id == casioemu::HW_CLASSWIZ) ? 0xD000 : 0x9000;
    int offset = start_mmu - ram_base;
    if (offset < 0 || offset + length > 0x6000) {
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Dump", "out of range base=%04X offset=%d", ram_base, offset);
        return;
    }
    char path[256];
    snprintf(path, sizeof(path), "/data/data/com.casioemu.emu/files/dump_%d.txt", dump_id);
    FILE *fp = fopen(path, "w");
    if (!fp) fp = fopen("/sdcard/dump.txt", "w");
    for (int i = 0; i < length; i += 16) {
        char line[256];
        int pos = 0;
        pos += sprintf(line + pos, "%04X: ", start_mmu + i);
        for (int j = 0; j < 16 && i + j < length; j++) {
            pos += sprintf(line + pos, "%02X ", (uint8_t)ram[offset + i + j]);
        }
        if (fp) fprintf(fp, "%s\n", line);
        __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Dump", "%s", line);
    }
    if (fp) { fclose(fp); __android_log_print(ANDROID_LOG_INFO, "CasioEmu-Dump", "wrote %s", path); }
}

}
