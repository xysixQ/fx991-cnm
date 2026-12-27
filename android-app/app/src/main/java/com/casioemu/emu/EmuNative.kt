package com.casioemu.emu

object EmuNative {
    init {
        System.loadLibrary("c++_shared")
        System.loadLibrary("casioemu")
    }

    external fun create(modelPath: String): Long
    external fun destroy(handle: Long)
    external fun getSize(handle: Long): IntArray
    external fun getLcdSize(handle: Long): IntArray?
    external fun getLcdRect(handle: Long): IntArray?
    external fun step(handle: Long, elapsedMs: Int)
    external fun render(handle: Long, bitmap: android.graphics.Bitmap)
    external fun renderLcd(handle: Long, bitmap: android.graphics.Bitmap)
    external fun touchPress(handle: Long, x: Int, y: Int)
    external fun touchRelease(handle: Long)
    external fun touchUpdate(handle: Long, coords: IntArray, count: Int): Int
    external fun setPaused(handle: Long, paused: Boolean)
    external fun setLcdBackground(handle: Long, transparent: Boolean)
    external fun requestReset(handle: Long)
    external fun injectKey(handle: Long, code: Int, pressed: Boolean)
    external fun corruptRAMAndReset(handle: Long)
    external fun dumpRAM(handle: Long, startMmu: Int, length: Int, dumpId: Int)
    external fun writeInput(handle: Long, startMmu: Int, bytes: ByteArray, pressOk: Boolean)
}
