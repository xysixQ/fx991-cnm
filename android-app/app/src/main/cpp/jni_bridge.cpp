#include <jni.h>
#include <android/bitmap.h>
#include <android/log.h>

#include <cstring>
#include <stdexcept>

#include "core/Emulator.hpp"
#include "core/Chipset/Chipset.hpp"
#include "core/Peripheral/Keyboard.hpp"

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

JNIEXPORT void JNICALL
Java_com_casioemu_emu_EmuNative_touchUpdate(JNIEnv *env, jclass, jlong handle, jintArray coords, jint count)
{
	Emulator *emu = get_emu(handle);
	if (!emu)
		return;
	if (coords == nullptr || count <= 0)
	{
		emu->TouchRelease();
		return;
	}
	jint *carr = env->GetIntArrayElements(coords, nullptr);
	emu->TouchUpdate(reinterpret_cast<const int *>(carr), count);
	env->ReleaseIntArrayElements(coords, carr, JNI_ABORT);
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

}
