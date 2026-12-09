package com.bxiidn.narutoconnection.input

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothClass
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.content.ContextCompat
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

data class BtDevice(val address: String, val name: String, val bonded: Boolean, val isGamepadClass: Boolean)

/**
 * Bluetooth discovery for controllers. Pairing itself is done by the system dialog
 * (BluetoothDevice.createBond) — the app never handles PINs or keys.
 */
class BluetoothPairing(private val ctx: Context) {
    private val adapter: BluetoothAdapter? = ctx.getSystemService(BluetoothManager::class.java)?.adapter
    private val _found = MutableStateFlow<List<BtDevice>>(emptyList())
    val found: StateFlow<List<BtDevice>> = _found.asStateFlow()
    private val _scanning = MutableStateFlow(false)
    val scanning: StateFlow<Boolean> = _scanning.asStateFlow()
    private var registered = false

    val available: Boolean get() = adapter != null
    val enabled: Boolean get() = adapter?.isEnabled == true

    fun requiredPermissions(): Array<String> = if (Build.VERSION.SDK_INT >= 31)
        arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
    else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)

    fun hasPermissions(): Boolean = requiredPermissions().all {
        ContextCompat.checkSelfPermission(ctx, it) == PackageManager.PERMISSION_GRANTED
    }

    private val receiver = object : BroadcastReceiver() {
        @SuppressLint("MissingPermission")
        override fun onReceive(c: Context, i: Intent) {
            when (i.action) {
                BluetoothDevice.ACTION_FOUND, BluetoothDevice.ACTION_BOND_STATE_CHANGED -> {
                    val d: BluetoothDevice? = if (Build.VERSION.SDK_INT >= 33)
                        i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java)
                    else @Suppress("DEPRECATION") i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE)
                    if (d != null) upsert(d)
                }
                BluetoothAdapter.ACTION_DISCOVERY_FINISHED -> _scanning.value = false
            }
        }
    }

    @SuppressLint("MissingPermission")
    private fun upsert(d: BluetoothDevice) {
        if (!hasPermissions()) return
        val cls = d.bluetoothClass
        val gamepad = cls != null && (cls.majorDeviceClass == BluetoothClass.Device.Major.PERIPHERAL)
        val item = BtDevice(d.address, d.name ?: d.address, d.bondState == BluetoothDevice.BOND_BONDED, gamepad)
        _found.value = (_found.value.filter { it.address != d.address } + item).sortedByDescending { it.isGamepadClass }
    }

    @SuppressLint("MissingPermission")
    fun startScan(): String? {
        val a = adapter ?: return "Perangkat tidak memiliki Bluetooth."
        if (!hasPermissions()) return "Izin Bluetooth belum diberikan."
        if (!a.isEnabled) return "Bluetooth mati. Nyalakan dari pengaturan."
        if (!registered) {
            val f = IntentFilter().apply {
                addAction(BluetoothDevice.ACTION_FOUND)
                addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
                addAction(BluetoothAdapter.ACTION_DISCOVERY_FINISHED)
            }
            ContextCompat.registerReceiver(ctx, receiver, f, ContextCompat.RECEIVER_EXPORTED)
            registered = true
        }
        a.bondedDevices?.forEach { upsert(it) }
        if (a.isDiscovering) a.cancelDiscovery()
        _scanning.value = a.startDiscovery()
        return if (_scanning.value) null else "Pencarian gagal dimulai."
    }

    @SuppressLint("MissingPermission")
    fun stopScan() {
        if (hasPermissions()) adapter?.cancelDiscovery()
        _scanning.value = false
    }

    /** Opens the system pairing dialog for the device. */
    @SuppressLint("MissingPermission")
    fun pair(address: String): String? {
        val a = adapter ?: return "Bluetooth tidak tersedia."
        if (!hasPermissions()) return "Izin Bluetooth belum diberikan."
        a.cancelDiscovery()
        val d = a.getRemoteDevice(address)
        return if (d.createBond()) null else "Sistem menolak memulai pairing (mungkin sudah terpasang)."
    }

    fun release() {
        if (registered) {
            runCatching { ctx.unregisterReceiver(receiver) }
            registered = false
        }
    }
}
