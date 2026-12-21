package io.github.saschb2b.beyond;

import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.DisplayCutout;
import android.view.WindowInsets;
import org.libsdl.app.SDLActivity;
import java.io.File;

/** One game per SDL process. Use SDL's built-in controls menu and private save root. */
public final class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[]{"SDL2", "main"}; }
    @Override protected String[] getArguments() {
        return new String[]{new File(getFilesDir(), InstallerInfo.GAME).getAbsolutePath()};
    }

    // Called by gmRunner's TargetMobile.cpp.
    public boolean showMenu(String json) { return false; }
    public int[] safeInsets() {
        if (Build.VERSION.SDK_INT >= 28) {
            WindowInsets insets = getWindow().getDecorView().getRootWindowInsets();
            DisplayCutout cutout = insets == null ? null : insets.getDisplayCutout();
            if (cutout != null) return new int[]{cutout.getSafeInsetLeft(), cutout.getSafeInsetTop(),
                cutout.getSafeInsetRight(), cutout.getSafeInsetBottom()};
        }
        return new int[4];
    }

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

    @Override protected void onPause() {
        pulse(0);
        super.onPause();
    }
    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) android.os.Process.killProcess(android.os.Process.myPid());
    }
}
