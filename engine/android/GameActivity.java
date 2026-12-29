package io.github.saschb2b.beyond;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.graphics.Rect;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.Settings;
import android.view.DisplayCutout;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.SurfaceControl;
import android.view.WindowInsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLControllerManager;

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

    /** The system animation scale, independent of temporary battery saving. */
    public boolean reduceMotion() {
        return Settings.Global.getFloat(getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1f) == 0f;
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

    // Retain the script in zh-Hant and zh-Hans even when there is no country.
    public String languageTags() { return getResources().getConfiguration().getLocales().toLanguageTags(); }

    /** What a display with HDR gives beyond white, what else is to be said about that, and a surface for its pictures. See Light. */
    public float[] light() { return knowsLight() ? light.now() : null; }
    public String aboutLight() { return knowsLight() ? light.about() : ""; }
    public SurfaceControl surfaceAbove() { return knowsLight() ? Light.surfaceAbove(mSurface) : null; }

    private Light light;

    private boolean knowsLight() {
        if (light == null && Build.VERSION.SDK_INT >= 34) light = new Light(this);
        return light != null;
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

    /**
     * What Android has noted down about the end of the start before, since version 11: "crash", "memory" if there was too little of it, "hung" if the app did not
     * answer any more, or "-" for everything else, and behind that a line for the log. Empty if it knows of none.
     */
    public String lastEnd() {
        if (Build.VERSION.SDK_INT < 30) return "";
        List<ApplicationExitInfo> ends = ((ActivityManager) getSystemService(ACTIVITY_SERVICE)).getHistoricalProcessExitReasons(getPackageName(), 0, 1);
        if (ends.isEmpty()) return "";
        ApplicationExitInfo end = ends.get(0);
        int reason = end.getReason();
        boolean crashed = reason == ApplicationExitInfo.REASON_CRASH || reason == ApplicationExitInfo.REASON_CRASH_NATIVE;
        String word = crashed ? "crash" : reason == ApplicationExitInfo.REASON_LOW_MEMORY ? "memory" : reason == ApplicationExitInfo.REASON_ANR ? "hung" : "-";
        return word + " reason " + reason + ", status " + end.getStatus() + ", importance " + end.getImportance() + ", " + end.getRss() / 1024 + " MB, "
            + end.getDescription();
    }

    /** The keys of a gamepad, in the order of SDL's buttons. */
    private static final int[] PAD_KEYS = {KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y,
        KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_BUTTON_MODE, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR,
        KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT};
    private final HashSet<Integer> knownDevices = new HashSet<>();
    private final ArrayList<Integer> padKeys = new ArrayList<>();
    private boolean sendsPadKeys;
    private long looksAgain;

    /**
     * A gamepad that only has keys, for its cross as well: the oldest ones, and the buttons in the case of some handhelds. SDL takes a device without sticks for a remote control
     * and makes a few keys of a keyboard of it. So it is told of this one, as its own SDLControllerManager tells it of all others, which also says when it has gone.
     */
    private static void tellOfPad(InputDevice device) {
        if (device == null || device.getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC) return;
        int axes = 0;
        for (InputDevice.MotionRange range : device.getMotionRanges()) if ((range.getSource() & InputDevice.SOURCE_CLASS_JOYSTICK) != 0) axes++;
        boolean[] has = device.hasKeys(PAD_KEYS);
        boolean isPad = axes < 2 && has[0] && has[1] && (has[2] || has[4] || has[6]);  // A, B, and one of X, SELECT and START, which no remote control has
        if (!isPad) return;
        int buttons = 0;
        for (int i = 0; i < has.length; i++) if (has[i]) buttons |= 1 << i;
        SDLControllerManager.nativeAddJoystick(device.getId(), device.getName(), device.getDescriptor(), device.getVendorId(), device.getProductId(), false, buttons, 0, 0, 1, 0);
    }

    /** Buttons of a gamepad that belong to no device: an app or another computer sends them, and SDL has no use for those. */
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        boolean isCross = key >= KeyEvent.KEYCODE_DPAD_UP && key <= KeyEvent.KEYCODE_DPAD_RIGHT;
        if (!KeyEvent.isGamepadButton(key) && !(isCross && sendsPadKeys)) return super.dispatchKeyEvent(event);
        if (SDLControllerManager.isDeviceSDLJoystick(event.getDeviceId())) return super.dispatchKeyEvent(event);
        sendsPadKeys = true;
        if (event.getRepeatCount() > 0) return true;
        synchronized (padKeys) { padKeys.add(event.getAction() == KeyEvent.ACTION_DOWN ? key : -key); }
        return true;
    }

    /** In each step: looks for new gamepads now and then, and gives those keys that have come since the last time, below 0 for those that were let go, or null. */
    public int[] padKeys() {
        long now = SystemClock.uptimeMillis();
        if (now >= looksAgain) {
            looksAgain = now + 3000;
            for (int id : InputDevice.getDeviceIds()) if (id >= 0 && knownDevices.add(id)) tellOfPad(InputDevice.getDevice(id));
        }
        synchronized (padKeys) {
            if (padKeys.isEmpty()) return null;
            int[] keys = new int[padKeys.size()];
            for (int i = 0; i < keys.length; i++) keys[i] = padKeys.get(i);
            padKeys.clear();
            return keys;
        }
    }

    /** Begins to load an address, from this byte on. Without `checked` the server need not prove who it is. `sent` is null, or it is what goes
     *  there: JSON, who sends it, and one more line for the request or "". */
    public Download load(String address, long from, boolean checked, String[] sent) { return new Download(address, from, checked, sent); }

    private WifiManager.MulticastLock listening;

    /** Only while a friend can still knock, or while looking for an invitation. */
    public synchronized void listenForFriends(boolean on) {
        try {
            if (on && listening == null) {
                WifiManager wifi = getApplicationContext().getSystemService(WifiManager.class);
                if (wifi == null) return;
                listening = wifi.createMulticastLock("Beyond");
                listening.setReferenceCounted(false);
            }
            if (on && !listening.isHeld()) listening.acquire();
            if (!on && listening != null && listening.isHeld()) listening.release();
        } catch (SecurityException refused) { } // Unicast can still work.
    }

    @Override protected void onPause() {
        pulse(0);
        super.onPause();
    }

    /** Whatever takes the activity away takes the program along, also when Android only wants its memory back: the program cannot begin twice, so the next
     *  start needs a fresh one. */
    @Override protected void onDestroy() {
        listenForFriends(false);
        super.onDestroy();
        if (light != null) light.close();
        android.os.Process.killProcess(android.os.Process.myPid());
    }
}
