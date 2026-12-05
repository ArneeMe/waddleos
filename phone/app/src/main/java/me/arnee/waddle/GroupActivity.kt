package me.arnee.waddle

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.widget.ScrollView
import android.widget.LinearLayout
import me.arnee.design.WaddleTokens
import me.arnee.design.WaddleUi
import org.json.JSONObject

/** A group: who is in it, and "Forlat gruppe" (asks once more). */
class GroupActivity : Activity() {
    private val main = Handler(Looper.getMainLooper())
    private var conv = 0
    private var armed = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        conv = intent.getIntExtra("conv", 0)
        Mesh.run {
            val title = Mesh.title(conv)
            val group = JSONObject(Mesh.group(conv).let { if (it == "null") "{}" else it })
            main.post { show(title, group) }
        }
    }

    private fun show(title: String, group: JSONObject) {
        val page = Ui.column(this, WaddleTokens.SPACE_4)
        page.addView(Ui.header(this, title) { finish() })
        page.addView(Ui.text(this, "Medlemmer", WaddleTokens.TEXT_SM, bold = true, muted = true))
        val names = group.optJSONArray("members")
        page.addView(WaddleUi.box(this).apply {
            for (i in 0 until (names?.length() ?: 0)) {
                if (i > 0) addView(Ui.line(this@GroupActivity))
                addView(WaddleUi.listRow(this@GroupActivity, names!!.getString(i), null, "user"))
            }
        })
        if (group.optBoolean("left")) {
            page.addView(Ui.text(this, "Du har forlatt gruppen. Meldingene fra før kan du fortsatt lese.", muted = true))
        } else {
            val leave = Ui.button(this, "Forlat gruppe", filled = false) {}
            leave.setOnClickListener {
                if (!armed) {
                    armed = true
                    leave.text = "Sikker? Trykk igjen"
                } else {
                    Mesh.run {
                        Mesh.leaveGroup(conv)
                        Server.sync()
                        main.post { finish() }
                    }
                }
            }
            page.addView(leave, LinearLayout.LayoutParams(-1, -2))
            page.addView(Ui.text(this, "Den som går ut, kan lese det som ble skrevet før, men ikke det som kommer etterpå.", WaddleTokens.TEXT_SM, muted = true))
        }
        Ui.page(this, ScrollView(this).apply { addView(page) })
    }
}
