package com.casioemu.emu

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.RectF
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.VibrationEffect
import android.os.Vibrator
import android.util.AttributeSet
import android.util.SparseArray
import android.view.Choreographer
import android.view.MotionEvent
import android.view.View
import kotlin.math.min

class EmulatorView(context: Context, attrs: AttributeSet?) : View(context, attrs) {

    private val vibrator = context.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator

    private var handle = 0L
    private var lcdBg = true
    private var bitmap: Bitmap? = null
    private var lcdBitmap: Bitmap? = null
    private var lcdRect: IntArray? = null
    private var scaleX = 1f
    private var scaleY = 1f
    private var offsetX = 0f
    private var offsetY = 0f
    private var lastFrameNs = 0L
    private val matrix = Matrix()
    private val lcdMatrix = Matrix()
    private val activePointers = SparseArray<IntArray>()

    private val frameCallback = Choreographer.FrameCallback { doFrame() }

    private val repeatHandler = Handler(Looper.getMainLooper())
    private var releaseRunnable: Runnable? = null
    private var pressRunnable: Runnable? = null
    private val REPEAT_START_MS = 600L
    private val REPEAT_INTERVAL_MS = 120L
    private val RELEASE_DELAY_MS = 40L

    fun isAttached(): Boolean = handle != 0L

    fun setLcdBackground(transparent: Boolean) {
        lcdBg = transparent
        if (handle != 0L) EmuNative.setLcdBackground(handle, transparent)
    }

    fun requestReset() {
        if (handle != 0L) EmuNative.requestReset(handle)
    }

    fun injectKey(code: Int, pressed: Boolean) {
        if (handle != 0L) EmuNative.injectKey(handle, code, pressed)
    }

    fun corruptRAMAndReset() {
        if (handle != 0L) EmuNative.corruptRAMAndReset(handle)
    }

    fun dumpRAM(startMmu: Int, length: Int, dumpId: Int) {
        if (handle != 0L) EmuNative.dumpRAM(handle, startMmu, length, dumpId)
    }

    fun writeInput(startMmu: Int, bytes: ByteArray, pressOk: Boolean) {
        if (handle != 0L) EmuNative.writeInput(handle, startMmu, bytes, pressOk)
    }

    fun attach(modelPath: String) {
        release()
        handle = EmuNative.create(modelPath)
        if (handle == 0L) return
        EmuNative.setLcdBackground(handle, lcdBg)
        lcdBitmap = null
        lcdRect = null
        val size = EmuNative.getSize(handle)
        bitmap = Bitmap.createBitmap(size[0], size[1], Bitmap.Config.ARGB_8888)
        val lcdSize = EmuNative.getLcdSize(handle)
        if (lcdSize != null && lcdSize[0] > 0 && lcdSize[1] > 0) {
            lcdBitmap = Bitmap.createBitmap(lcdSize[0], lcdSize[1], Bitmap.Config.ARGB_8888)
            lcdRect = EmuNative.getLcdRect(handle)
        }
        requestLayout()
        lastFrameNs = System.nanoTime()
        Choreographer.getInstance().postFrameCallback(frameCallback)
    }

    private fun doFrame() {
        Choreographer.getInstance().postFrameCallback(frameCallback)
        if (handle == 0L) return
        val bmp = bitmap ?: return
        val now = System.nanoTime()
        val elapsed = min(((now - lastFrameNs) / 1_000_000L).toInt(), 250)
        lastFrameNs = now
        EmuNative.step(handle, elapsed)
        EmuNative.render(handle, bmp)
        lcdBitmap?.let { EmuNative.renderLcd(handle, it) }
        invalidate()
    }

    override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
        super.onLayout(changed, left, top, right, bottom)
        val bmp = bitmap ?: return
        val vw = (right - left).toFloat()
        val vh = (bottom - top).toFloat()
        scaleX = vw / bmp.width
        scaleY = vh / bmp.height
        val s = minOf(scaleX, scaleY)
        scaleX = s
        scaleY = s
        offsetX = (vw - bmp.width * s) / 2f
        offsetY = (vh - bmp.height * s) / 2f
        matrix.reset()
        matrix.postScale(s, s)
        matrix.postTranslate(offsetX, offsetY)
    }

    override fun onDraw(canvas: Canvas) {
        val bmp = bitmap ?: return
        canvas.drawBitmap(bmp, matrix, null)
        val lcd = lcdBitmap ?: return
        val rect = lcdRect ?: return
        val sx = offsetX + rect[0] * scaleX
        val sy = offsetY + rect[1] * scaleY
        val sw = rect[2] * scaleX
        val sh = rect[3] * scaleY
        val src = RectF(0f, 0f, lcd.width.toFloat(), lcd.height.toFloat())
        val dst = RectF(sx, sy, sx + sw, sy + sh)
        lcdMatrix.setRectToRect(src, dst, Matrix.ScaleToFit.FILL)
        canvas.drawBitmap(lcd, lcdMatrix, null)
    }

    private fun toEmuCoords(x: Float, y: Float): IntArray {
        val ex = ((x - offsetX) / scaleX).toInt()
        val ey = ((y - offsetY) / scaleY).toInt()
        return intArrayOf(ex, ey)
    }

    private fun vibrate() {
        val v = vibrator ?: return
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            v.vibrate(VibrationEffect.createOneShot(40, 255))
        } else {
            @Suppress("DEPRECATION")
            v.vibrate(40)
        }
    }

    private fun updateActivePointer(event: MotionEvent, index: Int) {
        val pid = event.getPointerId(index)
        val (ex, ey) = toEmuCoords(event.getX(index), event.getY(index))
        activePointers.put(pid, intArrayOf(ex, ey))
    }

    private fun pushActivePointers(): Boolean {
        if (handle == 0L) return false
        if (activePointers.size() == 0) {
            EmuNative.touchRelease(handle)
            return false
        }
        val n = activePointers.size()
        val coords = IntArray(n * 2)
        for (i in 0 until n) {
            val p = activePointers.valueAt(i)
            coords[i * 2] = p[0]
            coords[i * 2 + 1] = p[1]
        }
        return EmuNative.touchUpdate(handle, coords, n) != 0
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (handle == 0L) return false
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                activePointers.clear()
                for (i in 0 until event.pointerCount)
                    updateActivePointer(event, i)
                val hit = pushActivePointers()
                scheduleRepeat()
                if (hit) vibrate()
            }
            MotionEvent.ACTION_POINTER_DOWN -> {
                cancelRepeat()
                for (i in 0 until event.pointerCount)
                    updateActivePointer(event, i)
                val hit = pushActivePointers()
                if (hit) vibrate()
            }
            MotionEvent.ACTION_MOVE -> {
                cancelRepeat()
                for (i in 0 until event.pointerCount)
                    updateActivePointer(event, i)
                reconcileActivePointers(event)
                pushActivePointers()
                scheduleRepeat()
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_CANCEL -> {
                cancelRepeat()
                val pid = event.getPointerId(event.actionIndex)
                activePointers.remove(pid)
                reconcileActivePointers(event)
                pushActivePointers()
            }
        }
        return true
    }

    private fun scheduleRepeat() {
        cancelRepeat()
        if (activePointers.size() != 1 || handle == 0L) return

        val release = Runnable {
            if (activePointers.size() == 1 && handle != 0L) {
                EmuNative.touchRelease(handle)
                pressRunnable?.let { repeatHandler.postDelayed(it, RELEASE_DELAY_MS) }
            }
        }
        val press = Runnable {
            if (activePointers.size() == 1 && handle != 0L) {
                pushActivePointers()
                releaseRunnable?.let { repeatHandler.postDelayed(it, REPEAT_INTERVAL_MS) }
            }
        }
        releaseRunnable = release
        pressRunnable = press
        repeatHandler.postDelayed(release, REPEAT_START_MS)
    }

    private fun cancelRepeat() {
        releaseRunnable?.let { repeatHandler.removeCallbacks(it) }
        pressRunnable?.let { repeatHandler.removeCallbacks(it) }
        releaseRunnable = null
        pressRunnable = null
    }

    private fun reconcileActivePointers(event: MotionEvent) {
        val present = HashSet<Int>()
        for (i in 0 until event.pointerCount) present.add(event.getPointerId(i))
        val toRemove = ArrayList<Int>()
        for (i in 0 until activePointers.size()) {
            val k = activePointers.keyAt(i)
            if (!present.contains(k)) toRemove.add(k)
        }
        toRemove.forEach { activePointers.remove(it) }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        if (!hasFocus && activePointers.size() > 0) {
            cancelRepeat()
            activePointers.clear()
            pushActivePointers()
        }
    }

    fun pause() {
        cancelRepeat()
        Choreographer.getInstance().removeFrameCallback(frameCallback)
    }

    fun resume() {
        if (handle == 0L) return
        lastFrameNs = System.nanoTime()
        Choreographer.getInstance().postFrameCallback(frameCallback)
    }

    fun release() {
        Choreographer.getInstance().removeFrameCallback(frameCallback)
        cancelRepeat()
        if (handle != 0L) {
            EmuNative.destroy(handle)
            handle = 0L
        }
    }
}
