package me.arnee.waddle

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.View
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import me.arnee.design.WaddleTokens
import me.arnee.design.WaddleUi
import org.json.JSONArray
import org.json.JSONObject

/** Samtaler: "Alle", the groups and the people, newest first. Syncs with the Pi when open. */
class MainActivity : Activity() {
    private val main = Handler(Looper.getMainLooper())
    private lateinit var list: LinearLayout
    private lateinit var status: TextView
    private var name = ""

    // While the app is open, a sync every five minutes. Nothing runs when it is closed.
    private val every5Min = object : Runnable {
        override fun run() {
            sync()
            main.postDelayed(this, 5 * 60 * 1000L)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val page = Ui.column(this, WaddleTokens.SPACE_3)
        val top = Ui.header(this, "Waddle")
        val side = Ui.dp(this, WaddleTokens.SPACE_12)
        val pad = Ui.dp(this, WaddleTokens.SPACE_3)
        top.addView(WaddleUi.icon(this, "reload").apply {
            layoutParams = LinearLayout.LayoutParams(side, side)
            setPadding(pad, pad, pad, pad)
            contentDescription = "Synk"
            isClickable = true
            setOnClickListener { sync() }
        })
        page.addView(top)
        status = Ui.text(this, "", WaddleTokens.TEXT_SM, muted = true)
        page.addView(status)
        list = WaddleUi.box(this)
        page.addView(ScrollView(this).apply { addView(list) }, LinearLayout.LayoutParams(-1, 0, 1f))
        Ui.page(this, page)
    }

    override fun onResume() {
        super.onResume()
        val dir = filesDir.absolutePath
        Mesh.run {
            val state = JSONObject(Mesh.start(dir))
            main.post {
                if (!state.optBoolean("configured")) {
                    startActivity(Intent(this, PairActivity::class.java))
                    finish()
                } else {
                    name = state.optString("name")
                    refresh()
                    main.post(every5Min)
                }
            }
        }
    }

    override fun onPause() {
        super.onPause()
        main.removeCallbacks(every5Min)
    }

    private fun sync() {
        status.text = "Synker …"
        Mesh.run {
            val error = Server.sync()
            main.post {
                status.text = error ?: "$name · synket ${Ui.time(System.currentTimeMillis() / 1000)}"
                refresh()
            }
        }
    }

    private fun refresh() {
        Mesh.run {
            val conversations = JSONArray(Mesh.conversations())
            main.post { show(conversations) }
        }
    }

    private fun show(conversations: JSONArray) {
        list.removeAllViews()
        val items = (0 until conversations.length()).map { conversations.getJSONObject(it) }
        // "Alle" first, then the most recent; those with no messages by name.
        val sorted = items.filter { it.getInt("conv") == 0 } +
            items.filter { it.getInt("conv") != 0 }
                .sortedWith(compareByDescending<JSONObject> { it.optLong("time") }.thenBy { it.optString("title") })
        for (c in sorted) {
            list.addView(item(c))
            // "+ Ny gruppe" right after "Alle", as on the T5.
            if (c.getInt("conv") == 0) list.addView(newGroup())
        }
    }

    private fun newGroup(): View {
        val c = JSONObject().put("conv", -1).put("title", "+ Ny gruppe").put("last", "Skriv til noen av dere")
        return item(c)
    }

    private fun item(c: JSONObject): View {
        val p = WaddleUi.palette(this)
        val last = c.optString("last").ifEmpty { "Ingen meldinger ennå" }
        val conv = c.getInt("conv")
        val icon = when {
            conv < 0 -> "plus"
            conv == 0 || conv > 32 -> "users"
            else -> "user"
        }
        val box = WaddleUi.listRow(this, c.optString("title"), last, icon)
        ((box.getChildAt(1) as? LinearLayout)?.getChildAt(1) as? TextView)?.maxLines = 1
        val unread = c.optInt("unread")
        if (unread > 0) {
            val pad = Ui.dp(this, WaddleTokens.SPACE_2)
            box.addView(Ui.text(this, unread.toString(), WaddleTokens.TEXT_SM, bold = true).apply {
                setTextColor(p.onAccent)
                background = WaddleUi.outline(this@MainActivity, p.accent, p.accent)
                setPadding(pad, 0, pad, 0)
            })
        }
        box.setOnClickListener {
            if (conv < 0) {
                startActivity(Intent(this, NewGroupActivity::class.java))
            } else {
                startActivity(Intent(this, ChatActivity::class.java).putExtra("conv", conv))
            }
        }
        val wrap = Ui.column(this)
        if (list.childCount > 0) wrap.addView(Ui.line(this))
        wrap.addView(box)
        return wrap
    }
}
