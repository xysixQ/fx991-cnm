package com.casioemu.emu

import android.app.Activity
import android.app.Dialog
import android.content.res.Configuration
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.TextView
import android.widget.Toast
import com.google.android.material.button.MaterialButton
import com.google.android.material.materialswitch.MaterialSwitch
import java.io.File

class MainActivity : Activity() {

    private lateinit var emuView: EmulatorView
    private var currentModel: String? = null
    private val handler = Handler(Looper.getMainLooper())

    private val prefs by lazy { getSharedPreferences("casioemu", MODE_PRIVATE) }
    private var dumpCounter = 1

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (isTablet()) {
            requestedOrientation = android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
        } else {
            requestedOrientation = android.content.pm.ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
        }
        copyModelsFromAssets()
        prefs.edit().remove("temp_model").apply()

        setContentView(R.layout.activity_main)
        emuView = findViewById(R.id.emuView)
        findViewById<ImageButton>(R.id.btnSettings).setOnClickListener { showSettings() }
        val btnReset = findViewById<ImageButton>(R.id.btnReset)
        btnReset.visibility = if (prefs.getBoolean("debug_btn", false)) View.VISIBLE else View.GONE
        var longPressTriggered = false
        val longPressRunnable = Runnable {
            longPressTriggered = true
            android.app.AlertDialog.Builder(this)
                .setTitle("复位中断")
                .setMessage("模拟手动按键序列进入复位中断状态？\n(Home → OK → Shift → Up → OK → Up → OK → OK+Reset)")
                .setPositiveButton("确定") { _, _ ->
                    handler.postDelayed({ emuView.injectKey(0x17, true) }, 0)
                    handler.postDelayed({ emuView.injectKey(0x17, false) }, 60)
                    handler.postDelayed({ emuView.injectKey(0x60, true) }, 100)
                    handler.postDelayed({ emuView.injectKey(0x60, false) }, 160)
                    handler.postDelayed({ emuView.injectKey(0x06, true) }, 200)
                    handler.postDelayed({ emuView.injectKey(0x06, false) }, 260)
                    handler.postDelayed({ emuView.injectKey(0x37, true) }, 300)
                    handler.postDelayed({ emuView.injectKey(0x37, false) }, 360)
                    handler.postDelayed({ emuView.injectKey(0x60, true) }, 400)
                    handler.postDelayed({ emuView.injectKey(0x60, false) }, 460)
                    handler.postDelayed({ emuView.injectKey(0x37, true) }, 500)
                    handler.postDelayed({ emuView.injectKey(0x37, false) }, 560)
                    handler.postDelayed({ emuView.injectKey(0x60, true) }, 600)
                    handler.postDelayed({ emuView.injectKey(0x60, false) }, 660)
                    handler.postDelayed({ emuView.injectKey(0x60, true) }, 700)
                    handler.postDelayed({ emuView.requestReset() }, 740)
                    handler.postDelayed({ emuView.injectKey(0x60, false) }, 800)
                    Toast.makeText(this, "已模拟手动按键进入复位中断", Toast.LENGTH_SHORT).show()
                }
                .setNegativeButton("取消", null)
                .show()
        }
        btnReset.setOnTouchListener { _, event ->
            when (event.action) {
                android.view.MotionEvent.ACTION_DOWN -> {
                    longPressTriggered = false
                    handler.postDelayed(longPressRunnable, 400L)
                }
                android.view.MotionEvent.ACTION_UP, android.view.MotionEvent.ACTION_CANCEL -> {
                    handler.removeCallbacks(longPressRunnable)
                }
            }
            false
        }
        btnReset.setOnClickListener {
            if (longPressTriggered) {
                longPressTriggered = false
                return@setOnClickListener
            }
            val exeCode = 0x60
            val resetDelayMs = 50L
            emuView.injectKey(exeCode, true)
            Toast.makeText(this, "已尝试进入复位中断（Reset+Power On）", Toast.LENGTH_SHORT).show()
            handler.postDelayed({ emuView.requestReset() }, resetDelayMs)
        }
        val btnAn = findViewById<FrameLayout>(R.id.btnAn)
        btnAn.visibility = if (prefs.getBoolean("debug_btn", false)) View.VISIBLE else View.GONE
        btnAn.setOnClickListener { startAnInject() }
        emuView.setLcdBackground(prefs.getBoolean("lcd_bg", true))
    }

    private fun startAnInject() {
        val model = currentModelName()
        Toast.makeText(this, "开始内存注入刷an (机型: $model)...", Toast.LENGTH_SHORT).show()
        if (model == "fx991cnx") {
            handler.postDelayed({
                emuView.writeInput(0xd180, byteArrayOf(
                    0xFD.toByte(), 0x20, 0x00, 0x00, 0x00, 0x18
                ), false)
            }, 300)
            handler.postDelayed({ emuView.injectKey(0x26, true) }, 500)
            handler.postDelayed({ emuView.injectKey(0x26, false) }, 600)
            handler.postDelayed({
                Toast.makeText(this, "内存注入完成", Toast.LENGTH_SHORT).show()
            }, 800)
        } else {
            handler.postDelayed({ emuView.injectKey(0x17, true) }, 0)
            handler.postDelayed({ emuView.injectKey(0x17, false) }, 120)
            handler.postDelayed({ emuView.injectKey(0x17, true) }, 300)
            handler.postDelayed({ emuView.injectKey(0x17, false) }, 420)
            handler.postDelayed({ emuView.injectKey(0x36, true) }, 600)
            handler.postDelayed({ emuView.injectKey(0x36, false) }, 720)
            handler.postDelayed({
                emuView.writeInput(0x924C, byteArrayOf(0xC8.toByte(), 0x1D, 0x1A, 0x19, 0x1B, 0x1A), false)
            }, 1500)
            handler.postDelayed({
                emuView.writeInput(0x9268, byteArrayOf(0xC8.toByte(), 0xFD.toByte(), 0x20, 0x18, 0x1B, 0x1E), true)
            }, 1500)
            handler.postDelayed({ emuView.injectKey(0x60, false) }, 1600)
            handler.postDelayed({ emuView.injectKey(0x60, true) }, 1900)
            handler.postDelayed({ emuView.injectKey(0x60, false) }, 1970)
            handler.postDelayed({ emuView.injectKey(0x32, true) }, 2050)
            handler.postDelayed({ emuView.injectKey(0x32, false) }, 2130)
            handler.postDelayed({ emuView.injectKey(0x46, true) }, 2210)
            handler.postDelayed({ emuView.injectKey(0x46, false) }, 2290)
            handler.postDelayed({ emuView.injectKey(0x46, true) }, 2370)
            handler.postDelayed({ emuView.injectKey(0x46, false) }, 2450)
            handler.postDelayed({ emuView.injectKey(0x32, true) }, 2530)
            handler.postDelayed({ emuView.injectKey(0x32, false) }, 2610)
            handler.postDelayed({ emuView.injectKey(0x26, true) }, 2690)
            handler.postDelayed({ emuView.injectKey(0x26, false) }, 2770)
            handler.postDelayed({
                Toast.makeText(this, "内存注入完成", Toast.LENGTH_SHORT).show()
            }, 2850)
        }
    }

    private fun currentModelName(): String =
        prefs.getString("temp_model", null)
            ?: prefs.getString("model", "fx991cnx") ?: "fx991cnx"

    private fun showSettings() {
        val dialog = Dialog(this)
        dialog.setContentView(R.layout.dialog_settings)
        dialog.window?.setBackgroundDrawableResource(android.R.color.transparent)

        val rowModel = dialog.findViewById<LinearLayout>(R.id.rowModel)!!
        val rowModelIcon = rowModel.findViewById<ImageView>(R.id.rowIcon)
        val rowModelTitle = rowModel.findViewById<TextView>(R.id.rowTitle)
        val rowModelSub = rowModel.findViewById<TextView>(R.id.rowSubtitle)
        val rowModelSwitch = rowModel.findViewById<MaterialSwitch>(R.id.rowSwitch)
        rowModelIcon.setImageResource(R.drawable.ic_calculator)
        rowModelTitle.text = "计算器型号"
        rowModelSub.text = "当前：${currentModelName()}"
        rowModelSwitch.visibility = View.GONE
        rowModel.setOnClickListener {
            dialog.dismiss()
            showModelPicker()
        }

        val rowLcdBg = dialog.findViewById<LinearLayout>(R.id.rowLcdBg)!!
        val rowLcdBgIcon = rowLcdBg.findViewById<ImageView>(R.id.rowIcon)
        val rowLcdBgTitle = rowLcdBg.findViewById<TextView>(R.id.rowTitle)
        val rowLcdBgSub = rowLcdBg.findViewById<TextView>(R.id.rowSubtitle)
        val rowLcdBgSwitch = rowLcdBg.findViewById<MaterialSwitch>(R.id.rowSwitch)
        rowLcdBgIcon.setImageResource(R.drawable.ic_lcd_bg)
        rowLcdBgTitle.text = "LCD 玻璃底色"
        rowLcdBgSub.text = "开启透出玻璃浅色底，关闭为纯色底"
        rowLcdBgSwitch.isChecked = prefs.getBoolean("lcd_bg", true)
        rowLcdBgSwitch.setOnCheckedChangeListener { _, checked ->
            prefs.edit().putBoolean("lcd_bg", checked).apply()
            emuView.setLcdBackground(checked)
        }

        val rowDebug = dialog.findViewById<LinearLayout>(R.id.rowDebug)!!
        val rowDebugIcon = rowDebug.findViewById<ImageView>(R.id.rowIcon)
        val rowDebugTitle = rowDebug.findViewById<TextView>(R.id.rowTitle)
        val rowDebugSub = rowDebug.findViewById<TextView>(R.id.rowSubtitle)
        val rowDebugSwitch = rowDebug.findViewById<MaterialSwitch>(R.id.rowSwitch)
        rowDebugIcon.setImageResource(R.drawable.ic_code)
        rowDebugTitle.text = "调试按钮"
        rowDebugSub.text = "首页显示「复位中断」和「一键刷 an」两个调试按钮"
        rowDebugSwitch.isChecked = prefs.getBoolean("debug_btn", false)
        rowDebugSwitch.setOnCheckedChangeListener { _, checked ->
            prefs.edit().putBoolean("debug_btn", checked).apply()
            val vis = if (checked) View.VISIBLE else View.GONE
            findViewById<ImageButton>(R.id.btnReset).visibility = vis
            findViewById<FrameLayout>(R.id.btnAn).visibility = vis
        }

        val rowDump = dialog.findViewById<LinearLayout>(R.id.rowDump)!!
        val rowDumpIcon = rowDump.findViewById<ImageView>(R.id.rowIcon)
        val rowDumpTitle = rowDump.findViewById<TextView>(R.id.rowTitle)
        val rowDumpSub = rowDump.findViewById<TextView>(R.id.rowSubtitle)
        val rowDumpSwitch = rowDump.findViewById<MaterialSwitch>(R.id.rowSwitch)
        rowDumpIcon.setImageResource(R.drawable.ic_code)
        rowDumpTitle.text = "Dump RAM"
        rowDumpSub.text = "第1次=空输入基线, 手动刷an成功后点第2次"
        rowDumpSwitch.visibility = View.GONE
        rowDump.setOnClickListener {
            val id = dumpCounter
            val model = currentModelName()
            val start = if (model == "fx991cnx") 0xd100 else 0x9200
            val len = if (model == "fx991cnx") 0x300 else 0x100
            val end = start + len
            rowDumpTitle.text = "Dump RAM (0x${"%04X".format(start)}~0x${"%04X".format(end)})"
            emuView.dumpRAM(start, len, id)
            Toast.makeText(this, "已 dump #$id ($model) 到文件", Toast.LENGTH_SHORT).show()
            dumpCounter = id + 1
        }

        dialog.show()
        val lp = dialog.window?.attributes
        lp?.width = (resources.displayMetrics.widthPixels * 0.9).toInt()
        dialog.window?.attributes = lp
    }

    private fun showModelPicker() {
        val dialog = Dialog(this)
        dialog.setContentView(R.layout.dialog_model_picker)
        dialog.window?.setBackgroundDrawableResource(android.R.color.transparent)

        val listView = dialog.findViewById<ListView>(R.id.modelList)!!
        val models = assets.list("models") ?: arrayOf()
        val adapter = ModelAdapter(dialog, models.toList())
        listView.adapter = adapter

        dialog.show()
        val lp = dialog.window?.attributes
        lp?.width = (resources.displayMetrics.widthPixels * 0.9).toInt()
        dialog.window?.attributes = lp
    }

    private inner class ModelAdapter(
        private val dialog: Dialog,
        private val items: List<String>
    ) : android.widget.ArrayAdapter<String>(this@MainActivity, R.layout.list_item_model, items) {

        override fun getView(position: Int, convertView: View?, parent: ViewGroup): View {
            val view = convertView
                ?: LayoutInflater.from(context).inflate(R.layout.list_item_model, parent, false)

            val nameView = view.findViewById<TextView>(R.id.modelName)
            val btn = view.findViewById<MaterialButton>(R.id.btnSetDefault)

            val model = items[position]
            val defaultModel = prefs.getString("model", "fx991cnx")
            val selected = if (model == currentModelName()) "  ✓" else ""
            nameView.text = "$model$selected"

            if (model == defaultModel) {
                btn.text = "已设置为默认"
                btn.isEnabled = false
            } else {
                btn.text = "设为默认"
                btn.isEnabled = true
            }

            btn.setOnClickListener {
                prefs.edit().putString("model", model).apply()
                Toast.makeText(this@MainActivity, "已设为默认：$model", Toast.LENGTH_SHORT).show()
                notifyDataSetChanged()
            }

            view.setOnClickListener {
                prefs.edit().putString("temp_model", model).apply()
                dialog.dismiss()
                applyModel()
            }

            return view
        }
    }

    private var modelRetryCount = 0

    private fun applyModel() {
        val model = currentModelName()
        when {
            model != currentModel -> {
                emuView.attach(File(filesDir, "models/$model").absolutePath)
                if (emuView.isAttached()) {
                    currentModel = model
                    modelRetryCount = 0
                } else if (modelRetryCount < 3) {
                    modelRetryCount++
                    handler.postDelayed({ applyModel() }, 300)
                } else {
                    Toast.makeText(this, "机型加载失败: $model", Toast.LENGTH_SHORT).show()
                    modelRetryCount = 0
                }
            }
            !emuView.isAttached() -> {
                emuView.attach(File(filesDir, "models/$model").absolutePath)
            }
            else -> emuView.resume()
        }
    }

    override fun onResume() {
        super.onResume()
        applyModel()
    }

    override fun onPause() {
        super.onPause()
        emuView.pause()
    }

    private fun isTablet(): Boolean {
        val size = (resources.configuration.screenLayout and Configuration.SCREENLAYOUT_SIZE_MASK)
        return size >= Configuration.SCREENLAYOUT_SIZE_LARGE
    }

    private fun copyModelsFromAssets() {
        val modelsDir = File(filesDir, "models")
        val marker = File(modelsDir, ".copied")
        val stamp = packageManager.getPackageInfo(packageName, 0).lastUpdateTime.toString()
        if (marker.exists() && marker.readText() == stamp) return

        modelsDir.mkdirs()
        val names = assets.list("models") ?: return
        for (model in names) {
            val modelDir = File(modelsDir, model)
            modelDir.mkdirs()
            val files = assets.list("models/$model") ?: continue
            for (name in files) {
                val out = File(modelDir, name)
                assets.open("models/$model/$name").use { input ->
                    out.outputStream().use { output -> input.copyTo(output) }
                }
            }
        }
        marker.writeText(stamp)
    }
}
