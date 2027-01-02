package io.github.saschb2b.beyond;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.Settings;
import android.view.Display;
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

    // Display > Rotation in options.ini. Zero follows the hand even if system rotation is off, then the four turns from upright.
    private static final int[] DIRECTIONS = {ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR, ActivityInfo.SCREEN_ORIENTATION_PORTRAIT,
        ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE, ActivityInfo.SCREEN_ORIENTATION_REVERSE_PORTRAIT, ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE};
    private int rotation;  // on the UI thread

    private int directionOnScreen() {
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode mode = display.getMode();
        // The turns of a tablet can start in landscape. The shape of our window says nothing about that in split screen.
        int first = mode.getPhysicalWidth() > mode.getPhysicalHeight() ? 1 : 0;
        return 1 + (first + display.getRotation()) % 4;
    }

    private void applyRotation() {
        boolean here = rotation != 0 && rotation == directionOnScreen();
        setRequestedOrientation(here ? ActivityInfo.SCREEN_ORIENTATION_LOCKED : DIRECTIONS[rotation]);
    }

    /** -1 locks this very picture. Remember its direction, since LOCKED alone would keep whatever direction the next launch found. */
    public int setRotation(int saved) {
        int direction = saved == -1 ? directionOnScreen() : saved;
        runOnUiThread(() -> {
            rotation = direction;
            applyRotation();
        });
        return direction;
    }

    // SDL would ask for FULL_USER each time it opens a window. Keep our choice instead.
    @Override public void setOrientationBis(int width, int height, boolean resizable, String hint) {
        runOnUiThread(this::applyRotation);
    }

    // SDL skips a surface whose shape disagrees with a fixed portrait or landscape request. Android may have overruled it,
    // or kept a previous request while we went back to Automatic. Accept the surface that actually arrived.
    @Override public int getRequestedOrientation() {
        int request = super.getRequestedOrientation();
        if (request == ActivityInfo.SCREEN_ORIENTATION_PORTRAIT || request == ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE)
            return rotation == 0 ? ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR : ActivityInfo.SCREEN_ORIENTATION_LOCKED;
        return request;
    }

    private Companion companion;

    public boolean hasCompanion() { return companion != null && companion.available(); }
    public void setCompanion(boolean on) { if (companion != null) companion.enable(on); }
    public int[] companionFrame() { return companion == null ? null : companion.frame(); }
    public boolean beginCompanion(int width, int height) { return companion != null && companion.begin(width, height); }
    public void endCompanion() { companion.end(); }

    @Override protected void onResume() {
        super.onResume();
        if (companion != null) companion.resume();
        if (rotation != 0 || super.getRequestedOrientation() != ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR) applyRotation();
    }

    /**
     * A thumb that comes down at an edge and slides inwards is a gesture of the system: its bars come over the game, and the next one means "back". While
     * they are away, a game may keep the edges for itself. A swipe from the lower edge still belongs to the system.
     */
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        companion = new Companion(this);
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

    /**
     * Whether the phone itself has a keyboard with letters, and it is not folded away. One that is only connected does not count: whoever takes it away needs the buttons
     * on the glass. Neither does one with F1, as a PC has it: tablets that fold and every emulator say that they have one inside.
     */
    public boolean hasLetterKeys() {
        Configuration now = getResources().getConfiguration();
        if (Build.VERSION.SDK_INT < 29 || now.keyboard != Configuration.KEYBOARD_QWERTY || now.hardKeyboardHidden != Configuration.HARDKEYBOARDHIDDEN_NO) return false;
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device == null || device.isVirtual() || device.isExternal() || device.getKeyboardType() != InputDevice.KEYBOARD_TYPE_ALPHABETIC) continue;
            boolean hasAll = true;
            for (boolean has : device.hasKeys(KeyEvent.KEYCODE_W, KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_D, KeyEvent.KEYCODE_J, KeyEvent.KEYCODE_K)) hasAll &= has;
            if (hasAll && !device.hasKeys(KeyEvent.KEYCODE_F1)[0]) return true;
        }
        return false;
    }

    /** Keys of Japanese keyboards. SDL knows them, no phone with letters on its keys has them, and system/keyboard.cpp gives them numbers of their own. */
    private static final int[] CARRIERS = {KeyEvent.KEYCODE_YEN, KeyEvent.KEYCODE_HENKAN, KeyEvent.KEYCODE_MUHENKAN, KeyEvent.KEYCODE_KATAKANA_HIRAGANA, KeyEvent.KEYCODE_ZENKAKU_HANKAKU};

    /**
     * Phones with real keys have some that SDL throws away, because it has no name for them: SYM, FN, and those that only their maker knows (the Titan has AGUI_SYM and
     * FUNC3). One of these goes on as a key that SDL knows. 0 for all others, and for those that belong to the system.
     */
    private static int carrierOf(KeyEvent event) {
        int key = event.getKeyCode();
        if (key == KeyEvent.KEYCODE_SYM || key == KeyEvent.KEYCODE_PICTSYMBOLS || key == KeyEvent.KEYCODE_SWITCH_CHARSET) return CARRIERS[0];
        if (key == KeyEvent.KEYCODE_FUNCTION) return CARRIERS[1];
        boolean isOfMaker = key > LAST_KEY || (key == KeyEvent.KEYCODE_UNKNOWN && event.getScanCode() > 0);
        if (!isOfMaker) return 0;
        String name = KeyEvent.keyCodeToString(key);
        if (name.contains("SYM") || event.getScanCode() == 253) return CARRIERS[0];
        if (name.contains("FUNC3") || name.endsWith("_FN") || event.getScanCode() == 251) return CARRIERS[1];
        return CARRIERS[2 + event.getScanCode() % 3];
    }
    private static final int LAST_KEY = 337; // of Android itself, KEYCODE_F24

    /** Buttons of a gamepad that belong to no device: an app or another computer sends them, and SDL has no use for those. */
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        boolean isCross = key >= KeyEvent.KEYCODE_DPAD_UP && key <= KeyEvent.KEYCODE_DPAD_RIGHT;
        if (!KeyEvent.isGamepadButton(key) && !(isCross && sendsPadKeys)) {
            int carrier = carrierOf(event);
            if (carrier == 0) return super.dispatchKeyEvent(event);
            if (event.getRepeatCount() > 0) return true;
            if (event.getAction() == KeyEvent.ACTION_DOWN) onNativeKeyDown(carrier);
            else if (event.getAction() == KeyEvent.ACTION_UP) onNativeKeyUp(carrier);
            return true;
        }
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
        if (companion != null) companion.pause();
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
