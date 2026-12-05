package me.arnee.waddle

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.widget.EditText
import android.widget.ScrollView
import android.widget.LinearLayout
import android.widget.TextView
import me.arnee.design.WaddleTokens
import org.json.JSONObject
import java.net.URLEncoder

/**
 * Pairing with your T5 (protocol/PROTOCOL.md, "Devices"): the T5 on File
 * Transfer, both on the home Wi-Fi. The same six digits on both screens show
 * nothing sits between them; then the T5 hands over a sealed copy of its keys.
 */
class PairActivity : Activity() {
    private val main = Handler(Looper.getMainLooper())
    private lateinit var address: EditText
    private lateinit var status: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val page = Ui.column(this, WaddleTokens.SPACE_4)
        page.addView(Ui.header(this, "Koble til T5-en"))
        page.addView(Ui.text(this, "Mobilen blir en ekstra enhet for deg: den leser og skriver det samme som T5-en, gjennom serveren hjemme."))
        page.addView(Ui.text(this, "På T5-en: Filoverføring → Bli med i nettverk. Skriv inn adressen som står på skjermen.", muted = true))
        address = Ui.field(this, "192.168.1.23").apply {
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
        }
        page.addView(address)
        page.addView(Ui.button(this, "Koble til") { pair() }, LinearLayout.LayoutParams(-1, -2))
        status = Ui.text(this, "", muted = true)
        page.addView(status)
        Ui.page(this, ScrollView(this).apply { addView(page) })
    }

    private fun say(text: String) {
        main.post { status.text = text }
    }

    private fun pair() {
        val ip = address.text.toString().trim()
        if (ip.isEmpty()) return
        say("Kobler til …")
        Mesh.run {
            try {
                val commit = Mesh.pairBegin()
                val (code1, ident) = Server.unit(ip, "/api/mesh/identity?commit=" + URLEncoder.encode(commit, "UTF-8"))
                val unit = JSONObject(ident)
                if (code1 != 200 || !unit.has("nonce")) return@run say("T5-en svarte ikke som ventet (eldre programvare?)")
                val answer = JSONObject(Mesh.pairAnswer(unit.getString("publicKey"), unit.getString("nonce")))
                val reveal = JSONObject().put("tool", answer.getString("tool")).put("nonce", answer.getString("nonce"))
                val (code2, _) = Server.unit(ip, "/api/mesh/pair", reveal.toString())
                if (code2 != 200) return@run say("T5-en godtok ikke koblingen")
                val code = answer.getString("code")
                main.post { confirm(ip, code) }
            } catch (e: Exception) {
                say("Fant ikke T5-en på $ip (${e.javaClass.simpleName})")
            }
        }
    }

    private fun confirm(ip: String, code: String) {
        AlertDialog.Builder(this)
            .setTitle("Står det $code på T5-en?")
            .setMessage("Sjekk at sifrene på T5-skjermen er de samme.")
            .setPositiveButton("Ja") { _, _ -> takeKeys(ip) }
            .setNegativeButton("Nei") { _, _ -> say("Stoppet: sifrene var ikke like. Prøv igjen.") }
            .show()
    }

    private fun takeKeys(ip: String) {
        say("Trykk på koden på T5-skjermen for å godkjenne …")
        Mesh.run {
            try {
                val request = Mesh.pairRequest()
                var (code, body) = Server.unit(ip, "/api/mesh/phone", request)
                // 423: the T5 waits for the code to be tapped on its own screen.
                for (tries in 1..60) {
                    if (code != 423) break
                    Thread.sleep(2000)
                    val again = Server.unit(ip, "/api/mesh/phone", request)
                    code = again.first
                    body = again.second
                }
                if (code != 200) return@run say("T5-en sa: $body")
                say("Henter nøklene …")
                val error = Mesh.pairFinish(JSONObject(body).getString("box"))
                if (error.isNotEmpty()) return@run say(error)
                say("Koblet! Henter meldinger fra serveren …")
                Server.sync()
                main.post {
                    startActivity(Intent(this, MainActivity::class.java))
                    finish()
                }
            } catch (e: Exception) {
                say("Noe gikk galt (${e.javaClass.simpleName})")
            }
        }
    }
}
