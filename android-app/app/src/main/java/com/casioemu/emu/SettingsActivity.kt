package com.casioemu.emu

import android.app.ListActivity
import android.content.Context
import android.os.Bundle
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.ListView
import android.widget.TextView
import android.widget.Toast

class SettingsActivity : ListActivity() {

    private lateinit var models: Array<String>
    private lateinit var adapter: ModelAdapter
    private var tempModel: String? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_settings)

        val toolbar = findViewById<com.google.android.material.appbar.MaterialToolbar>(R.id.toolbar)
        toolbar.setNavigationOnClickListener { finish() }

        val prefs = getSharedPreferences("casioemu", MODE_PRIVATE)
        models = assets.list("models") ?: arrayOf()
        tempModel = prefs.getString("temp_model", null)
            ?: prefs.getString("model", "fx991cnx")

        adapter = ModelAdapter(this, models.toList())
        listAdapter = adapter

        listView.setBackgroundColor(0xFFFFFFFF.toInt())
    }

    private fun onItemClicked(model: String) {
        getSharedPreferences("casioemu", MODE_PRIVATE)
            .edit()
            .putString("temp_model", model)
            .apply()
        finish()
    }

    private fun setDefault(model: String) {
        getSharedPreferences("casioemu", MODE_PRIVATE)
            .edit()
            .putString("model", model)
            .apply()
        adapter.refresh()
        Toast.makeText(this, "已设为默认：$model", Toast.LENGTH_SHORT).show()
    }

    private inner class ModelAdapter(context: Context, private val items: List<String>) :
        ArrayAdapter<String>(context, R.layout.list_item_model, items) {

        fun refresh() {
            notifyDataSetChanged()
        }

        override fun getView(position: Int, convertView: View?, parent: ViewGroup): View {
            val view = convertView ?: LayoutInflater.from(context)
                .inflate(R.layout.list_item_model, parent, false)

            val nameView = view.findViewById<TextView>(R.id.modelName)
            val btn = view.findViewById<com.google.android.material.button.MaterialButton>(R.id.btnSetDefault)

            val model = items[position]
            val current = getSharedPreferences("casioemu", MODE_PRIVATE)
                .getString("model", "fx991cnx")
            val selected = if (model == tempModel) "  ✓" else ""
            nameView.text = "$model$selected"

            if (model == current) {
                btn.text = "已设置为默认"
                btn.isEnabled = false
            } else {
                btn.text = "设为默认"
                btn.isEnabled = true
            }

            btn.setOnClickListener {
                setDefault(model)
            }

            view.setOnClickListener {
                onItemClicked(model)
            }

            return view
        }
    }
}
