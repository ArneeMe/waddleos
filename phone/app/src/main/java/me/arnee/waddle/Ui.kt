package me.arnee.waddle

import android.app.Activity
import android.content.Context
import android.graphics.Rect
import android.graphics.drawable.BitmapDrawable
import android.os.Build
import android.text.InputType
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.EditText
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import me.arnee.design.WaddleTokens
import me.arnee.design.WaddleUi

/** Screens built in code with the Waddle design (me.arnee.design, synced from the design repo). */
object Ui {
    fun dp(context: Context, value: Int): Int = WaddleUi.dp(context, value)

    fun text(context: Context, value: String, size: Float = WaddleTokens.TEXT_BASE, bold: Boolean = false, muted: Boolean = false): TextView =
        WaddleUi.text(context, value, size, bold, muted)

    fun column(context: Context, spacing: Int = 0) = WaddleUi.column(context, spacing)

    fun row(context: Context, spacing: Int = WaddleTokens.SPACE_2) = WaddleUi.row(context, spacing)

    fun button(context: Context, label: String, filled: Boolean = true, onClick: () -> Unit) =
        WaddleUi.button(context, label, primary = filled) { onClick() }

    fun field(context: Context, hint: String) = EditText(context).apply {
        val p = WaddleUi.palette(context)
        val pad = dp(context, WaddleTokens.SPACE_3)
        this.hint = hint
        textSize = WaddleTokens.TEXT_BASE
        typeface = WaddleUi.font(context)
        setTextColor(p.text)
        setHintTextColor(p.muted)
        minHeight = dp(context, WaddleTokens.SPACE_12)
        setPadding(pad, pad, pad, pad)
        background = WaddleUi.outline(context, p.surface, p.border)
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
    }

    fun line(context: Context) = WaddleUi.divider(context)

    private fun penguin(context: Context): ImageView {
        val image = context.resources.getDrawable(R.drawable.pingvin, context.theme) as BitmapDrawable
        image.setFilterBitmap(false)
        val scale = maxOf(1, dp(context, WaddleTokens.SPACE_12) / image.bitmap.width)
        val side = image.bitmap.width * scale
        return ImageView(context).apply {
            setImageDrawable(image)
            scaleType = ImageView.ScaleType.FIT_XY
            layoutParams = LinearLayout.LayoutParams(side, side)
        }
    }

    /** The title row: the penguin on the first screen, a back arrow on the others. */
    fun header(context: Context, title: String, back: (() -> Unit)? = null): LinearLayout {
        val bar = row(context, WaddleTokens.SPACE_3)
        if (back == null) {
            bar.addView(penguin(context))
        } else {
            val side = dp(context, WaddleTokens.SPACE_12)
            val pad = dp(context, WaddleTokens.SPACE_3)
            bar.addView(WaddleUi.icon(context, "arrow-left").apply {
                layoutParams = LinearLayout.LayoutParams(side, side)
                setPadding(pad, pad, pad, pad)
                contentDescription = "Tilbake"
                isClickable = true
                setOnClickListener { back() }
            })
        }
        bar.addView(text(context, title, if (back == null) WaddleTokens.TEXT_XL else WaddleTokens.TEXT_LG, bold = true).apply { maxLines = 1 },
            LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        return bar
    }

    /**
     * Shows [root] edge to edge: padding for the status bar, the navigation bar and the
     * keyboard, so nothing hides behind them (Android 15 no longer resizes the window).
     * A [ScrollView] scrolls the focused field into view when the keyboard opens.
     */
    fun page(activity: Activity, root: View) {
        val p = WaddleUi.palette(activity)
        val pad = dp(activity, WaddleTokens.SPACE_4)
        root.setBackgroundColor(p.bg)
        root.setPadding(pad, pad, pad, pad)
        var keyboard = false
        root.setOnApplyWindowInsetsListener { view, insets ->
            if (Build.VERSION.SDK_INT >= 30) {
                val bars = insets.getInsets(WindowInsets.Type.systemBars())
                val ime = insets.getInsets(WindowInsets.Type.ime())
                view.setPadding(pad + bars.left, pad + bars.top, pad + bars.right, pad + maxOf(bars.bottom, ime.bottom))
                val open = ime.bottom > 0
                if (open && !keyboard) view.post { showFocus(view, pad) }
                keyboard = open
            } else {
                @Suppress("DEPRECATION")
                view.setPadding(pad + insets.systemWindowInsetLeft, pad + insets.systemWindowInsetTop, pad + insets.systemWindowInsetRight, pad + insets.systemWindowInsetBottom)
            }
            insets
        }
        activity.setContentView(root)
        activity.window.decorView.setBackgroundColor(p.bg)
        if (Build.VERSION.SDK_INT >= 30) {
            val light = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            activity.window.insetsController?.setSystemBarsAppearance(if (WaddleUi.isDark(activity)) 0 else light, light)
        }
        root.requestApplyInsets()
    }

    private fun showFocus(view: View, pad: Int) {
        val scroll = view as? ScrollView ?: return
        val focus = scroll.findFocus() ?: return
        val r = Rect(0, 0, focus.width, focus.height)
        scroll.offsetDescendantRectToMyCoords(focus, r)
        val bottom = scroll.scrollY + scroll.height - scroll.paddingBottom
        if (r.bottom > bottom) scroll.scrollBy(0, r.bottom - bottom + pad)
    }

    /** "14:32", "i går 20:15" or "27. okt", as on the T5. */
    fun time(unix: Long): String {
        if (unix <= 0) return ""
        val then = Date(unix * 1000)
        val day = SimpleDateFormat("yyyyMMdd", Locale.ROOT)
        val now = Date()
        val clock = SimpleDateFormat("HH:mm", Locale.ROOT).format(then)
        return when {
            day.format(then) == day.format(now) -> clock
            day.format(then) == day.format(Date(now.time - 86_400_000)) -> "i går $clock"
            else -> SimpleDateFormat("d. MMM", Locale("nb")).format(then)
        }
    }
}
