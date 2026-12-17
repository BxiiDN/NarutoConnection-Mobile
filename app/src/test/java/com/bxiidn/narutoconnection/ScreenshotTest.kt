package com.bxiidn.narutoconnection

import android.graphics.BitmapFactory
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.createEmptyComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onFirst
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.test.core.app.ActivityScenario
import androidx.test.core.app.ApplicationProvider
import com.bxiidn.narutoconnection.core.NscApplication
import com.github.takahirom.roborazzi.captureRoboImage
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File

/** Opens every launcher screen at the Pad 6 size, saves a picture for review and checks the important behaviour. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w1280dp-h800dp-land-320dpi")
class ScreenshotTest {
    @get:Rule val rule = createEmptyComposeRule()
    private val app get() = ApplicationProvider.getApplicationContext<NscApplication>()

    private var last = ""
    private fun shot(name: String) { last = name; rule.onRoot().captureRoboImage("build/screenshots/$name.png") }
    /** Brightest pixel of this text in the last saved picture: catches dark text on the dark backdrop. */
    private fun assertReadable(text: String) {
        val b = rule.onAllNodesWithText(text).onFirst().fetchSemanticsNode().boundsInRoot
        val img = BitmapFactory.decodeFile("build/screenshots/$last.png")
        var best = 0
        for (y in b.top.toInt() until minOf(b.bottom.toInt(), img.height)) for (x in b.left.toInt() until minOf(b.right.toInt(), img.width))
            best = maxOf(best, (img.getPixel(x, y) shr 8) and 0xFF)
        assertTrue("'$text' is too dark to read ($best)", best > 150)
    }
    private fun go(dest: String) { rule.onNodeWithTag("nav_$dest").performClick(); rule.waitForIdle() }

    /** A scan report with the shape GameScanner writes: files fine, ARM64 module missing. */
    private fun withReport() {
        val s = app.services
        File(s.paths.reports, "scan_latest.json").writeText(javaClass.getResource("/scan_fixture.json")!!.readText())
        s.prefs.gameTreeUri = "content://com.android.externalstorage.documents/tree/primary%3ANSConnection"
        val p = s.saves.create("utama")
        File(p.dir, "save.bin").writeBytes(ByteArray(300_000) { it.toByte() })
        File(s.saves.create("cadangan PC").dir, "save.bin").writeBytes(ByteArray(120_000))
        s.saves.backup(s.saves.profiles().first { it.name == "utama" }, "manual")
    }

    @Test fun firstLaunch() {
        ActivityScenario.launch(MainActivity::class.java).use {
            rule.onNodeWithText("CHOOSE GAME FOLDER").assertIsDisplayed()
            shot("01_home_first_launch")
            go("FILES"); rule.onNodeWithText("Choose Directory").assertIsDisplayed()
        }
    }

    @Test fun allScreens() {
        withReport()
        ActivityScenario.launch(MainActivity::class.java).use {
            rule.onNodeWithText("FILES OK · GAME NOT PLAYABLE YET").assertIsDisplayed()
            shot("02_home")
            go("FILES"); rule.onNodeWithText("Files verified").assertIsDisplayed(); shot("03_game_files")
            listOf("Game Data Status", "NSUNSC.exe", "/storage/emulated/0/NSConnection").forEach(::assertReadable)
            go("GRAPHICS"); shot("04_graphics"); listOf("Graphics Settings", "A. Internal Resolution", "F. Effects").forEach(::assertReadable)
            go("CONTROLS"); shot("05_controls")
            rule.onNodeWithText("More").performClick(); rule.waitForIdle(); shot("06_controls_more")
            go("SAVES"); rule.onNodeWithText("SAVE SLOTS").assertIsDisplayed(); shot("07_saves"); listOf("Save Manager", "Slot 02 - utama").forEach(::assertReadable)
            go("SETTINGS"); rule.onNodeWithText("Select Driver").assertIsDisplayed(); shot("08_gpu_driver"); assertReadable("Select Driver")
            for (t in listOf("DRIVERS", "ENGINE", "MODS", "DIAGNOSTICS", "LAUNCHER")) {
                rule.onNodeWithTag("settings_$t").performClick(); rule.waitForIdle(); shot("09_settings_${t.lowercase()}")
                if (t == "ENGINE") assertReadable("Mode awal")
            }
        }
    }

    @Test fun graphicsAreWrittenOnlyByApply() {
        val p = app.services.prefs
        ActivityScenario.launch(MainActivity::class.java).use {
            go("GRAPHICS")
            rule.onNodeWithText("Ultra").performClick(); rule.waitForIdle()
            assertEquals("draft must not be stored", 4, p.anisotropy)
            shot("10_graphics_ultra_draft")
            rule.onNodeWithText("Apply").performClick(); rule.waitForIdle()
            assertEquals(16, p.anisotropy); assertEquals(1f, p.renderScale, 0.001f); assertEquals(0.35f, p.sharpen, 0.001f)
            rule.onNodeWithText("Reset").performClick(); rule.waitForIdle()
            assertEquals("reset is a draft too", 16, p.anisotropy)
        }
    }

    @Test fun playExplainsWhyTheGameCannotStart() {
        withReport()
        ActivityScenario.launch(MainActivity::class.java).use {
            rule.onNodeWithText("PLAY NOW").performClick(); rule.waitForIdle()
            rule.onNodeWithText("Game belum dapat dimainkan").assertIsDisplayed()
            rule.onAllNodesWithText("libnsc_game.so", substring = true).onFirst().assertExists()
        }
    }

    @Test fun deletingASaveKeepsABackup() {
        withReport()
        val sm = app.services.saves
        ActivityScenario.launch(MainActivity::class.java).use {
            go("SAVES")
            val before = sm.backups().size
            rule.onAllNodesWithText("Delete Save").onFirst().performClick(); rule.waitForIdle()
            assertNotEquals("dialog first, nothing deleted yet", emptyList<File>(), sm.profiles().first { it.name == "cadangan PC" }.files)
            rule.onNodeWithText("Hapus").performClick()
            rule.waitUntil(5000) { sm.profiles().none { it.name == "cadangan PC" } }
            assertTrue(sm.backups().size > before)
        }
    }

    @Test fun reportFixtureHasTheScannerFields() {
        val r = JSONObject(javaClass.getResource("/scan_fixture.json")!!.readText())
        for (k in listOf("cpk", "cpkValid", "pe", "exePath", "blockers", "arm64Module", "totalBytes")) assertTrue(k, r.has(k))
    }
}
