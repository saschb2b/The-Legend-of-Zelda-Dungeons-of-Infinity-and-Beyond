package io.github.saschb2b.beyond;

import android.app.Activity;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.view.AttachedSurfaceControl;
import android.view.Display;
import android.view.SurfaceControl;
import android.view.SurfaceView;
import android.view.WindowManager;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

/** How much brighter than white the display can be (system/hdr_phone.h). Only Android 14 and newer know that, so on others nobody may touch this class.
 *  The game wants to know it before every picture, always on its own thread. Asking the system takes too long for that, so another thread does it, four
 *  times a second and whenever the display says that it has more or less light. */
final class Light {
    private static final int ANDROID_15 = 35, ANDROID_16 = 36;
    private static final long OFTEN = 250, TOO_OLD = 3000;  // milliseconds

    private final Activity activity;
    private final ExecutorService beside = Executors.newSingleThreadExecutor();
    private final Consumer<Display> hears = display -> look();
    private Consumer<Integer> films;
    private Display heard;  // The display that says it
    private long asked = -TOO_OLD;
    private volatile boolean asks;
    private volatile float[] told;
    private volatile boolean filmed;

    Light(Activity activity) {
        this.activity = activity;
        // Android says from 15 on when somebody films the screen.
        if (Build.VERSION.SDK_INT < ANDROID_15) return;
        films = this::setFilmed;
        try {
            filmed = activity.getWindowManager().addScreenRecordingCallback(beside, films) == WindowManager.SCREEN_RECORDING_STATE_VISIBLE;
        } catch (SecurityException forbidden) {  // Without DETECT_SCREEN_RECORDING in the manifest nobody says it.
            films = null;
        }
    }

    private void setFilmed(int state) {
        filmed = state == WindowManager.SCREEN_RECORDING_STATE_VISIBLE;
        look();
    }

    /** So many times white is the brightest that the display shows at this moment, so many the most that it ever does, or 0 if it does not say, how a
     *  picture for it is best turned already (SurfaceControl.BUFFER_TRANSFORM_…), and 1 if it is seen on this display alone. null if it has no HDR, or
     *  none beside ordinary pictures. */
    float[] now() {
        long now = SystemClock.uptimeMillis();
        if (now - asked >= TOO_OLD) {
            asked = now;
            look();
        } else if (now - asked >= OFTEN && !asks) {
            asked = now;
            asks = true;
            beside.execute(() -> { look(); asks = false; });
        }
        return told;
    }

    private synchronized void look() {
        try {
            told = ask();
        } catch (RuntimeException gone) {  // The window goes while this thread asks about it. If nobody caught that here the app would end.
            told = null;
        }
    }

    private float[] ask() {
        Display display = activity.getDisplay();
        if (display == null || !display.isHdr() || !display.isHdrSdrRatioAvailable()) return null;
        if (heard == null || heard.getDisplayId() != display.getDisplayId()) {
            if (heard != null) heard.unregisterHdrSdrRatioChangedListener(hears);
            heard = display;
            heard.registerHdrSdrRatioChangedListener(beside, hears);
        }
        AttachedSurfaceControl surface = activity.getWindow().getRootSurfaceControl();
        return new float[]{display.getHdrSdrRatio(), Build.VERSION.SDK_INT >= ANDROID_16 ? display.getHighestHdrSdrRatio() : 0,
            surface == null ? 0 : surface.getBufferTransformHint(), isAlone() ? 1 : 0};
    }

    /** Whether nobody else shows what is on this display: a television at the phone, a projector, a film of the screen. Those have no light above white, and
     *  Android makes the whole picture dark there, as much as this display goes above it. */
    private boolean isAlone() {
        // The small one on the outside of a phone that folds is not among these.
        for (Display other : activity.getSystemService(DisplayManager.class).getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (other.getDisplayId() != activity.getDisplay().getDisplayId()) return false;
        }
        return !filmed;
    }

    /** The system tells nothing any more, because the activity has ended. */
    synchronized void close() {
        if (heard != null) heard.unregisterHdrSdrRatioChangedListener(hears);
        if (films != null) activity.getWindowManager().removeScreenRecordingCallback(films);
        beside.shutdown();
    }

    /** A new surface over that of the window, for pictures that the program hands over itself. null if the window has none at this moment. */
    static SurfaceControl surfaceAbove(SurfaceView window) {
        SurfaceControl below = window == null ? null : window.getSurfaceControl();
        if (below == null || !below.isValid()) return null;
        return new SurfaceControl.Builder().setName("beyond, HDR").setParent(below).setHidden(false).build();
    }

    /** What the display can do and what else decides on it, for the log. A display may have its name from the player, so that is not said. */
    String about() {
        Display display = activity.getDisplay();
        if (display == null) return "no display";
        Display.HdrCapabilities can = display.getHdrCapabilities();
        PowerManager power = (PowerManager) activity.getSystemService(Context.POWER_SERVICE);
        return (display.getDisplayId() == Display.DEFAULT_DISPLAY ? "the phone's own display" : "another display")
            + (!display.isHdr() ? " without HDR" : display.isHdrSdrRatioAvailable() ? " with HDR" : " with HDR, but not beside other apps")
            + (can == null ? "" : ", up to " + Math.round(can.getDesiredMaxLuminance()) + " candelas") + ", brightness "
            + Settings.System.getInt(activity.getContentResolver(), Settings.System.SCREEN_BRIGHTNESS, -1) + " of 255, heat "
            + (power == null ? "unknown" : power.getCurrentThermalStatus() + " of 6") + ", battery saver "
            + (power != null && power.isPowerSaveMode() ? "on" : "off") + (isAlone() ? "" : ", seen on another screen or in a film as well");
    }
}
