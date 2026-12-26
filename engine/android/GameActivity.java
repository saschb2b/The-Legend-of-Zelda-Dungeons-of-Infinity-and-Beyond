package io.github.saschb2b.beyond;

import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.DisplayCutout;
import android.view.WindowInsets;
import java.util.Collections;
import org.libsdl.app.SDLActivity;

/** The only activity of the app: SDL's, with what the program asks the phone for. Everything that is public here is called from C++. */
public final class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[]{"SDL2", "main"}; }

    /** What the program is started with: the words of <meta-data android:name="arguments" android:value="…"/> in the manifest's application. */
    @Override protected String[] getArguments() {
        String words = null;
        try {
            Bundle data = getPackageManager().getApplicationInfo(getPackageName(), PackageManager.GET_META_DATA).metaData;
            if (data != null) words = data.getString("arguments");
        } catch (PackageManager.NameNotFoundException impossible) { } // it is this app
        return words == null || words.trim().isEmpty() ? new String[0] : words.trim().split("\\s+");
    }

    /**
     * The picture goes along with the hand, also if the player has locked the rotation. Otherwise a phone that is held across would keep the
     * small picture of an upright one. SDL calls this whenever it opens a window, and would ask for FULL_USER, for which the lock counts.
     */
    @Override public void setOrientationBis(int width, int height, boolean resizable, String hint) {
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR);
    }

    /**
     * A thumb that comes down at an edge and slides inwards is a gesture of the system: its bars come over the game, and the next one means "back". While
     * they are away, a game may keep the edges for itself. A swipe from the lower edge still belongs to the system.
     */
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (Build.VERSION.SDK_INT < 29 || mLayout == null) return;
        mLayout.addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) ->
            view.setSystemGestureExclusionRects(Collections.singletonList(new Rect(0, 0, right - left, bottom - top))));
    }

    /** How many pixels of each edge a notch or round corners cover: left, top, right, bottom. */
    public int[] safeInsets() {
        if (Build.VERSION.SDK_INT >= 28) {
            WindowInsets insets = getWindow().getDecorView().getRootWindowInsets();
            DisplayCutout cutout = insets == null ? null : insets.getDisplayCutout();
            if (cutout != null) return new int[]{cutout.getSafeInsetLeft(), cutout.getSafeInsetTop(),
                cutout.getSafeInsetRight(), cutout.getSafeInsetBottom()};
        }
        return new int[4];
    }

    /** Shakes the phone once, the longer the stronger, from 0 to 1. 0 ends it. */
    public void pulse(double strength) {
        Vibrator motor = (Vibrator) getSystemService(VIBRATOR_SERVICE);
        if (motor == null || !motor.hasVibrator()) return;
        if (strength <= 0) { motor.cancel(); return; }
        long duration = 20 + Math.round(110 * strength);
        if (Build.VERSION.SDK_INT >= 26) {
            int amplitude = Math.max(1, Math.min(255, (int) Math.round(255 * strength)));
            motor.vibrate(VibrationEffect.createOneShot(duration, amplitude));
        } else motor.vibrate(duration);
    }

    /** Begins to load an address, from this byte on. Without `checked` the server need not prove who it is. `sent` is null, or it is what goes
     *  there: JSON, who sends it, and one more line for the request or "". */
    public Download load(String address, long from, boolean checked, String[] sent) { return new Download(address, from, checked, sent); }

    @Override protected void onPause() {
        pulse(0);
        super.onPause();
    }

    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) android.os.Process.killProcess(android.os.Process.myPid()); // the next start begins with a fresh program
    }
}
