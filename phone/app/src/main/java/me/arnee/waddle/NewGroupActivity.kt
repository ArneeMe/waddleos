package me.arnee.waddle

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.widget.Button
import android.widget.CheckBox
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import me.arnee.design.WaddleTokens
import me.arnee.design.WaddleUi
import org.json.JSONArray

/** Ny gruppe: who is in it (you always are) and a name; then its chat. */
class NewGroupActivity : Activity() {
    private val main = Handler(Looper.getMainLooper())
    private val chosen = mutableSetOf<Int>()
    private lateinit var make: Button
    private lateinit var name: EditText

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val page = Ui.column(this, WaddleTokens.SPACE_3)
        page.addView(Ui.header(this, "Ny gruppe") { finish() })
        page.addView(Ui.text(this, "Hvem skal være med? Du er alltid med.", muted = true))
        val list = WaddleUi.box(this)
        name = Ui.field(this, "Navn (valgfritt)")
        page.addView(ScrollView(this).apply { addView(list) }, LinearLayout.LayoutParams(-1, 0, 1f))
        make = Ui.button(this, "Lag gruppen") { make() }
        page.addView(name)
        page.addView(make, LinearLayout.LayoutParams(-1, -2))
        Ui.page(this, page)
        update()
        Mesh.run {
            val members = JSONArray(Mesh.members())
            main.post {
                for (i in 0 until members.length()) {
                    val m = members.getJSONObject(i)
                    val n = m.getInt("number")
                    if (i > 0) list.addView(Ui.line(this))
                    list.addView(CheckBox(this).apply {
                        text = m.getString("name")
                        textSize = WaddleTokens.TEXT_BASE
                        typeface = WaddleUi.font(this@NewGroupActivity)
                        setTextColor(WaddleUi.palette(this@NewGroupActivity).text)
                        buttonTintList = android.content.res.ColorStateList.valueOf(WaddleUi.palette(this@NewGroupActivity).accent)
                        val pad = Ui.dp(this@NewGroupActivity, WaddleTokens.SPACE_3)
                        setPadding(Ui.dp(this@NewGroupActivity, WaddleTokens.SPACE_2), pad, 0, pad)
                        setOnCheckedChangeListener { _, on ->
                            if (on) chosen.add(n) else chosen.remove(n)
                            update()
                        }
                    })
                }
            }
        }
    }

    private fun update() {
        make.isEnabled = chosen.isNotEmpty()
        make.text = if (chosen.isEmpty()) "Velg hvem som skal være med" else "Lag gruppen (${chosen.size} + deg)"
    }

    private fun make() {
        var bits = 0L
        for (n in chosen) bits = bits or (1L shl (n - 1))
        val title = name.text.toString().trim()
        Mesh.run {
            val conv = Mesh.createGroup(bits, title)
            if (conv >= 0) Server.sync()  // the invitations go out through the Pi
            main.post {
                if (conv < 0) {
                    make.text = "Kunne ikke lage gruppen (16 er maks)"
                } else {
                    startActivity(Intent(this, ChatActivity::class.java).putExtra("conv", conv))
                    finish()
                }
            }
        }
    }
}
