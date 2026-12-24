package io.github.saschb2b.beyond;

import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.DisplayCutout;
import android.view.WindowInsets;
import org.libsdl.app.SDLActivity;

/** The only activity of the app: SDL's, with what the program asks the phone for. Everything that is public here is called from C++. */
public final class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[]{"SDL2", "main"}; }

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

    /** Begins to load an address, from this byte on. */
    public Download load(String address, long from) { return new Download(address, from); }

    @Override protected void onPause() {
        pulse(0);
        super.onPause();
    }

    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) android.os.Process.killProcess(android.os.Process.myPid()); // the next start begins with a fresh program
    }
}
