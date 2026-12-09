package com.bxiidn.narutoconnection.input

import android.content.Context
import android.hardware.input.InputManager
import android.os.Build
import android.os.CombinedVibration
import android.os.Handler
import android.os.Looper
import android.os.VibrationEffect
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import com.bxiidn.narutoconnection.controls.GameAction
import com.bxiidn.narutoconnection.core.AppLog
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import org.json.JSONObject
import java.io.File
import kotlin.math.abs
import kotlin.math.hypot

enum class InputSource { TOUCH, GAMEPAD }

data class PadInfo(
    val id: Int,
    val name: String,
    val vendorId: Int,
    val productId: Int,
    val descriptor: String,
    val external: Boolean,
    val hasVibrator: Boolean,
    val hasAnalogTriggers: Boolean,
)

/** What the game runtime would consume: pressed actions + movement vector. */
data class InputSnapshot(
    val pressed: Set<GameAction> = emptySet(),
    val moveX: Float = 0f,
    val moveY: Float = 0f,
    val source: InputSource = InputSource.TOUCH,
    val lastRaw: String = "",
)

/**
 * Merges touch overlay and gamepad input into one InputSnapshot. Gamepad buttons are remappable
 * (config/gamepad_map.json). Devices are tracked live through InputManager.InputDeviceListener,
 * so USB/Bluetooth controllers that reconnect are picked up automatically.
 */
class InputHub(private val ctx: Context, private val mapFile: File) : InputManager.InputDeviceListener {
    private val im = ctx.getSystemService(InputManager::class.java)
    private val _pads = MutableStateFlow<List<PadInfo>>(emptyList())
    val pads: StateFlow<List<PadInfo>> = _pads.asStateFlow()
    private val _state = MutableStateFlow(InputSnapshot())
    val state: StateFlow<InputSnapshot> = _state.asStateFlow()
    private val _events = MutableStateFlow<List<String>>(emptyList())
    val events: StateFlow<List<String>> = _events.asStateFlow()
    private val _axes = MutableStateFlow<Map<String, Float>>(emptyMap())
    val axes: StateFlow<Map<String, Float>> = _axes.asStateFlow()

    /** keycode -> action */
    var keyMap: MutableMap<Int, GameAction> = loadMap()
        private set
    var deadzone = 0.15f
    var captureFor: GameAction? = null
    var onCaptured: ((GameAction, Int) -> Unit)? = null

    private val touchPressed = HashSet<GameAction>()
    private val padPressed = HashSet<GameAction>()
    private var touchMove = 0f to 0f
    private var padMove = 0f to 0f

    fun start() {
        im?.registerInputDeviceListener(this, Handler(Looper.getMainLooper()))
        refresh()
    }

    fun stop() { im?.unregisterInputDeviceListener(this) }

    override fun onInputDeviceAdded(deviceId: Int) { refresh(); log("Perangkat tersambung: ${InputDevice.getDevice(deviceId)?.name}") }
    override fun onInputDeviceRemoved(deviceId: Int) { refresh(); log("Perangkat terputus (id $deviceId)") }
    override fun onInputDeviceChanged(deviceId: Int) { refresh() }

    fun refresh() {
        val list = InputDevice.getDeviceIds().toList().mapNotNull { InputDevice.getDevice(it) }.filter { d ->
            !d.isVirtual && (d.sources and InputDevice.SOURCE_GAMEPAD == InputDevice.SOURCE_GAMEPAD ||
                d.sources and InputDevice.SOURCE_JOYSTICK == InputDevice.SOURCE_JOYSTICK)
        }.map { d ->
            PadInfo(
                d.id, d.name, d.vendorId, d.productId, d.descriptor, d.isExternal, hasVibrator(d),
                d.getMotionRange(MotionEvent.AXIS_LTRIGGER) != null || d.getMotionRange(MotionEvent.AXIS_BRAKE) != null,
            )
        }
        _pads.value = list
    }

    private fun hasVibrator(d: InputDevice): Boolean = try {
        if (Build.VERSION.SDK_INT >= 31) d.vibratorManager.vibratorIds.isNotEmpty() else @Suppress("DEPRECATION") d.vibrator.hasVibrator()
    } catch (_: Throwable) { false }

    fun rumble(deviceId: Int, ms: Long = 250): Boolean {
        val d = InputDevice.getDevice(deviceId) ?: return false
        return try {
            val effect = VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE)
            if (Build.VERSION.SDK_INT >= 31) {
                if (d.vibratorManager.vibratorIds.isEmpty()) return false
                d.vibratorManager.vibrate(CombinedVibration.createParallel(effect))
            } else {
                @Suppress("DEPRECATION") val v = d.vibrator
                if (!v.hasVibrator()) return false
                v.vibrate(effect)
            }
            true
        } catch (t: Throwable) { AppLog.w("Input", "rumble failed", t); false }
    }

    // ------------------------------------------------------------------ gamepad events
    fun isPadEvent(e: KeyEvent) = (e.source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
        (e.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK || KeyEvent.isGamepadButton(e.keyCode)

    /** Returns true if consumed. */
    fun onKey(e: KeyEvent): Boolean {
        if (!isPadEvent(e)) return false
        val name = KeyEvent.keyCodeToString(e.keyCode)
        if (e.action == KeyEvent.ACTION_DOWN && e.repeatCount == 0) {
            val cap = captureFor
            if (cap != null) {
                keyMap.entries.removeAll { it.value == cap }
                keyMap[e.keyCode] = cap
                saveMap()
                captureFor = null
                onCaptured?.invoke(cap, e.keyCode)
                log("Remap: ${cap.label} → $name")
                return true
            }
        }
        val action = keyMap[e.keyCode]
        if (action != null) {
            if (e.action == KeyEvent.ACTION_DOWN) padPressed += action else if (e.action == KeyEvent.ACTION_UP) padPressed -= action
        }
        if (e.repeatCount == 0) log("${if (e.action == KeyEvent.ACTION_DOWN) "↓" else "↑"} $name${action?.let { " → ${it.label}" } ?: ""}")
        publish(InputSource.GAMEPAD, name)
        return action != null
    }

    fun onMotion(e: MotionEvent): Boolean {
        if (e.source and InputDevice.SOURCE_JOYSTICK != InputDevice.SOURCE_JOYSTICK || e.action != MotionEvent.ACTION_MOVE) return false
        fun ax(a: Int) = e.getAxisValue(a)
        val lx = ax(MotionEvent.AXIS_X); val ly = ax(MotionEvent.AXIS_Y)
        val rx = ax(MotionEvent.AXIS_Z); val ry = ax(MotionEvent.AXIS_RZ)
        val lt = maxOf(ax(MotionEvent.AXIS_LTRIGGER), ax(MotionEvent.AXIS_BRAKE))
        val rt = maxOf(ax(MotionEvent.AXIS_RTRIGGER), ax(MotionEvent.AXIS_GAS))
        val hx = ax(MotionEvent.AXIS_HAT_X); val hy = ax(MotionEvent.AXIS_HAT_Y)
        _axes.value = mapOf("LX" to lx, "LY" to ly, "RX" to rx, "RY" to ry, "LT" to lt, "RT" to rt, "HatX" to hx, "HatY" to hy)
        val mag = hypot(lx, ly)
        padMove = if (mag < deadzone) 0f to 0f else {
            val scaled = ((mag - deadzone) / (1f - deadzone)).coerceIn(0f, 1f)
            (lx / mag * scaled) to (ly / mag * scaled)
        }
        setAxisAction(GameAction.LEADER_LEFT, rx < -0.6f)
        setAxisAction(GameAction.LEADER_RIGHT, rx > 0.6f)
        // Analog triggers only drive L2/R2 actions if the user has not remapped those actions.
        keyMap.entries.firstOrNull { it.key == KeyEvent.KEYCODE_BUTTON_L2 }?.value?.let { setAxisAction(it, lt > 0.5f) }
        keyMap.entries.firstOrNull { it.key == KeyEvent.KEYCODE_BUTTON_R2 }?.value?.let { setAxisAction(it, rt > 0.5f) }
        setAxisAction(GameAction.ITEM_LEFT, hx < -0.5f); setAxisAction(GameAction.ITEM_RIGHT, hx > 0.5f)
        setAxisAction(GameAction.ITEM_UP, hy < -0.5f); setAxisAction(GameAction.ITEM_DOWN, hy > 0.5f)
        if (abs(lx) > deadzone || abs(ly) > deadzone || abs(rx) > 0.6f || lt > 0.5f || rt > 0.5f || hx != 0f || hy != 0f)
            publish(InputSource.GAMEPAD, "analog")
        else publish(_state.value.source, "analog")
        return true
    }

    private fun setAxisAction(a: GameAction, on: Boolean) { if (on) padPressed += a else padPressed -= a }

    // ------------------------------------------------------------------ touch overlay
    fun setTouch(pressed: Set<GameAction>, moveX: Float, moveY: Float) {
        touchPressed.clear(); touchPressed += pressed
        touchMove = moveX to moveY
        publish(InputSource.TOUCH, "touch")
    }

    private fun publish(src: InputSource, raw: String) {
        val mv = if (src == InputSource.GAMEPAD || touchMove == (0f to 0f)) padMove.takeIf { it != (0f to 0f) } ?: touchMove else touchMove
        _state.value = InputSnapshot(touchPressed + padPressed, mv.first, mv.second, src, raw)
    }

    private fun log(s: String) {
        _events.value = (listOf(s) + _events.value).take(40)
    }

    // ------------------------------------------------------------------ persistence
    private fun defaultMap(): MutableMap<Int, GameAction> =
        GameAction.entries.filter { it.defaultKey != KeyEvent.KEYCODE_UNKNOWN }.associateBy { it.defaultKey }.toMutableMap()

    private fun loadMap(): MutableMap<Int, GameAction> = try {
        if (!mapFile.isFile) defaultMap() else {
            val o = JSONObject(mapFile.readText()).getJSONObject("keys")
            val m = HashMap<Int, GameAction>()
            o.keys().forEach { k -> GameAction.byName(o.getString(k))?.let { m[k.toInt()] = it } }
            m
        }
    } catch (_: Throwable) { defaultMap() }

    fun saveMap() {
        val o = JSONObject()
        keyMap.forEach { (k, v) -> o.put(k.toString(), v.name) }
        mapFile.writeText(JSONObject().put("format", "nsc-gamepad-map").put("keys", o).toString(2))
    }

    fun resetMap() { keyMap = defaultMap(); saveMap() }
}
