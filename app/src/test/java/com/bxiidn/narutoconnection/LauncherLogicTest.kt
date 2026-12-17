package com.bxiidn.narutoconnection

import androidx.test.core.app.ApplicationProvider
import com.bxiidn.narutoconnection.controls.ControlLayout
import com.bxiidn.narutoconnection.controls.layoutWarnings
import com.bxiidn.narutoconnection.core.GraphicsDraft
import com.bxiidn.narutoconnection.core.Prefs
import com.bxiidn.narutoconnection.ui.screens.DriverKind
import com.bxiidn.narutoconnection.ui.screens.driverKind
import com.bxiidn.narutoconnection.ui.screens.treePath
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], application = android.app.Application::class)
class LauncherLogicTest {
    private val prefs get() = Prefs(ApplicationProvider.getApplicationContext())

    @Test fun freshInstallIsBalanced() {
        assertEquals(GraphicsDraft.DEFAULT, GraphicsDraft.load(prefs))
        assertEquals("Balanced", GraphicsDraft.load(prefs).presetName)
    }

    @Test fun everyPresetSurvivesSaveAndLoad() {
        val p = prefs
        for ((name, d) in GraphicsDraft.PRESETS) {
            d.save(p)
            assertEquals(name, GraphicsDraft.load(p).presetName)
            assertEquals(name, d.copy(aspect16x10 = false).presetName)
        }
        assertEquals(GraphicsDraft.CUSTOM, GraphicsDraft.DEFAULT.copy(sharpen = 0.65f).presetName)
        assertEquals(GraphicsDraft.CUSTOM, GraphicsDraft.DEFAULT.copy(anisotropy = 1).presetName)
    }

    @Test fun internalSizeFollowsTheRenderer() {
        assertEquals(2880 to 1800, GraphicsDraft.internalSize(2880, 1800, true, 1f))
        assertEquals(2160 to 1350, GraphicsDraft.internalSize(1800, 2880, true, 0.75f))
        assertEquals(1728 to 1080, GraphicsDraft.internalSize(2400, 1080, true, 1f))
        assertEquals(2400 to 1080, GraphicsDraft.internalSize(2400, 1080, false, 1f))
    }

    @Test fun defaultTouchLayoutHasNoOverlapAndKeepsHudFree() {
        // Xiaomi Pad 6 in landscape: 2880x1800 at 360 dpi.
        assertEquals(emptyList<String>(), layoutWarnings(ControlLayout.default16x10(), 1280f, 800f))
    }

    @Test fun shippedControlProfilesStillLoad() {
        val dir = listOf(File("../profiles/controls"), File("profiles/controls")).first { it.isDirectory }
        val files = dir.listFiles { f -> f.extension == "json" }!!
        assertTrue(files.size >= 3)
        for (f in files) assertTrue(f.name, ControlLayout.fromJson(JSONObject(f.readText())).elements.isNotEmpty())
        val d = ControlLayout.default16x10()
        assertEquals(d, ControlLayout.fromJson(JSONObject(d.toJson().toString())))
    }

    @Test fun driverPackagesAreSortedIntoTheRightRow() {
        assertEquals(DriverKind.TURNIP, driverKind("Mesa", "Turnip v26.0.0 R8", "Adreno 6xx"))
        assertEquals(DriverKind.QUALCOMM, driverKind("Qualcomm", "Adreno 744", ""))
        assertEquals(DriverKind.CUSTOM, driverKind("", "Eksperimen", ""))
    }

    @Test fun treeUriBecomesAReadablePath() {
        assertEquals("/storage/emulated/0/NSConnection", treePath("content://com.android.externalstorage.documents/tree/primary%3ANSConnection"))
        assertEquals("/storage/1A2B-3C4D/Games/NSC", treePath("content://com.android.externalstorage.documents/tree/1A2B-3C4D%3AGames%2FNSC"))
    }
}
