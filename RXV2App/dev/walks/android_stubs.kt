// The little of Android that the cut-out routines and SessionCache.kt touch (android_test.sh; each package in a file of its own: the script splits at the package lines)
package android.content
class Context(val filesDir: java.io.File) { fun getSharedPreferences(a: String, b: Int): Any? = null }
package android.util
object Base64 { const val NO_WRAP = 2; const val DEFAULT = 0; fun encodeToString(b: ByteArray, f: Int): String = java.util.Base64.getEncoder().encodeToString(b); fun decode(s: String, f: Int): ByteArray = java.util.Base64.getMimeDecoder().decode(s) }
package android.text.format
object DateFormat { fun format(p: String, t: Long): CharSequence = java.text.SimpleDateFormat(p).format(java.util.Date(t)) }
package android.view
object WindowManager { object LayoutParams { const val FLAG_KEEP_SCREEN_ON = 128 } }
open class View { companion object { const val GONE = 8 }; var visibility = 0; fun setPadding(a: Int, b: Int, c: Int, d: Int) {} }
package android.widget
class TextView(c: Any) : android.view.View() { var textSize = 0f; var text: CharSequence = ""; set(v) { field = v; com.messiter.rxv2.Shown.text = v.toString() } }
class ProgressBar(c: Any, a: Any?, s: Int) : android.view.View() { var max = 0; var progress = 0 }
class LinearLayout(c: Any) : android.view.View() { companion object { const val VERTICAL = 1 }; var orientation = 0; fun addView(v: android.view.View) {} }
package android
object R { object attr { const val progressBarStyleHorizontal = 0 } }
package android.app
class AlertDialog { fun show() {}; fun dismiss() { com.messiter.rxv2.Shown.gone = true }
    class Builder(c: Any) { fun setView(v: android.view.View) = this; fun setCancelable(b: Boolean) = this; fun create() = AlertDialog() } }
