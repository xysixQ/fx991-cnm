package com.casioemu.emu

import android.app.Activity
import android.app.Dialog
import android.content.res.Configuration
import android.os.Bundle
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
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

    private val prefs by lazy { getSharedPreferences("casioemu", MODE_PRIVATE) }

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
        emuView.setLcdBackground(prefs.getBoolean("lcd_bg", true))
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

    private fun applyModel() {
        val model = currentModelName()
        when {
            model != currentModel -> {
                currentModel = model
                emuView.attach(File(filesDir, "models/$model").absolutePath)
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
