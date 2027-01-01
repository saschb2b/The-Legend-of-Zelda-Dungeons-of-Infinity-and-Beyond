package io.github.saschb2b.beyond;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Insets;
import android.hardware.display.DisplayManager;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.os.Build;
import android.view.Display;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.FrameLayout;

/** The lower display belongs to the game only during an adventure. Its window never takes the gamepad or the main window's focus. */
final class Companion implements DisplayManager.DisplayListener, SurfaceHolder.Callback {
    private final GameActivity activity;
    private final DisplayManager manager;
    private Presentation page;
    private SurfaceView view;
    private boolean resumed, wanted;
    private volatile boolean available;

    Companion(GameActivity owner) {
        activity = owner;
        manager = (DisplayManager) owner.getSystemService(Context.DISPLAY_SERVICE);
    }

    void resume() {
        resumed = true;
        manager.registerDisplayListener(this, null);
        follow();
    }

    void pause() {
        resumed = false;
        manager.unregisterDisplayListener(this);
        close();
    }

    @Override public void onDisplayAdded(int id) { follow(); }
    @Override public void onDisplayChanged(int id) { follow(); }
    @Override public void onDisplayRemoved(int id) { follow(); }

    boolean available() { return available; }

    void enable(boolean on) {
        activity.runOnUiThread(() -> {
            wanted = on;
            follow();
        });
    }

    private Display second() {
        int main = activity.getWindowManager().getDefaultDisplay().getDisplayId();
        for (Display display : manager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (display.getDisplayId() != main && display.isValid() && display.getState() != Display.STATE_OFF) return display;
        }
        return null;
    }

    private void close() {
        if (page == null) return;
        Presentation old = page;
        page = null;
        old.dismiss();
        view = null;
    }

    private void follow() {
        Display next = second();
        available = next != null;
        if (!resumed || !wanted || next == null) {
            close();
            return;
        }
        if (page != null && page.getDisplay().getDisplayId() == next.getDisplayId()) return;
        close();
        try {
            show(next);
        } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException | SecurityException unavailable) {
            view = null; // It went away, or this display is reserved by the system.
        }
    }

    private void show(Display next) {
        Presentation made = new Presentation(activity, next);
        made.getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        FrameLayout screen = new FrameLayout(made.getContext());
        screen.setBackgroundColor(0xff100e18);
        view = new SurfaceView(made.getContext());
        view.getHolder().addCallback(this);
        view.setOnTouchListener(this::touch);
        screen.addView(view);
        // Some second displays keep a taskbar even in full screen. Shrink the actual surface so touches stay in its coordinates.
        if (Build.VERSION.SDK_INT >= 30) {
            made.getWindow().setDecorFitsSystemWindows(false);
            screen.setOnApplyWindowInsetsListener((window, insets) -> {
                Insets edge = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                window.setPadding(edge.left, edge.top, edge.right, edge.bottom);
                return insets;
            });
        } else {
            screen.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN);
        }
        made.setContentView(screen);
        made.setOnDismissListener(dialog -> {
            if (page == made) {
                page = null;
                view = null;
            }
        });
        made.show();
        page = made;
        if (Build.VERSION.SDK_INT >= 30 && screen.getWindowInsetsController() != null)
            screen.getWindowInsetsController().hide(WindowInsets.Type.systemBars());
    }

    // The UI thread owns the view. The game thread takes at most one completed tap with each picture.
    private SurfaceHolder holder;
    private int width, height, startX, startY, tapX = -1, tapY;
    private boolean tracking;
    private int slop;

    private synchronized boolean touch(View source, MotionEvent event) {
        if (source != view || holder == null) return false;
        int action = event.getActionMasked(), x = (int) event.getX(), y = (int) event.getY();
        if (action == MotionEvent.ACTION_DOWN) {
            tracking = true;
            startX = x;
            startY = y;
            slop = ViewConfiguration.get(source.getContext()).getScaledTouchSlop();
        } else if (action == MotionEvent.ACTION_CANCEL || event.getPointerCount() != 1 ||
                   Math.abs(x - startX) > slop || Math.abs(y - startY) > slop) {
            tracking = false;
        } else if (action == MotionEvent.ACTION_UP && tracking) {
            tapX = x;
            tapY = y;
            tracking = false;
        }
        return true;
    }

    @Override public void surfaceCreated(SurfaceHolder surface) { }

    @Override public synchronized void surfaceChanged(SurfaceHolder surface, int format, int w, int h) {
        if (view == null || view.getHolder() != surface) return;
        holder = surface;
        width = w;
        height = h;
        tracking = false;
        tapX = -1;
    }

    @Override public synchronized void surfaceDestroyed(SurfaceHolder surface) {
        if (holder != surface) return;
        holder = null;
        tracking = false;
        tapX = -1;
        // The game thread never needs the UI thread to finish a picture.
        while (drawing) {
            try { wait(); } catch (InterruptedException interrupted) { Thread.currentThread().interrupt(); break; }
        }
        release();
    }

    synchronized int[] frame() {
        if (holder == null || width <= 0 || height <= 0) return null;
        int[] state = {width, height, tapX, tapY};
        tapX = -1;
        return state;
    }

    // Reuse SDL's context and the game's texture. No pixels travel through Java. Only the main display sets the pace.
    private EGLDisplay display;
    private EGLContext context;
    private EGLSurface lower = EGL14.EGL_NO_SURFACE, draw, read;
    private boolean drawing;

    private void release() {
        if (lower != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, lower);
        lower = EGL14.EGL_NO_SURFACE;
    }

    private EGLSurface create() {
        int[] id = new int[1], count = new int[1];
        EGLConfig[] config = new EGLConfig[1];
        if (!EGL14.eglQueryContext(display, context, EGL14.EGL_CONFIG_ID, id, 0) ||
            !EGL14.eglChooseConfig(display, new int[]{EGL14.EGL_CONFIG_ID, id[0], EGL14.EGL_NONE}, 0, config, 0, 1, count, 0) || count[0] == 0)
            return EGL14.EGL_NO_SURFACE;
        try {
            return EGL14.eglCreateWindowSurface(display, config[0], holder.getSurface(), new int[]{EGL14.EGL_NONE}, 0);
        } catch (IllegalArgumentException lost) {
            return EGL14.EGL_NO_SURFACE;
        }
    }

    synchronized boolean begin(int w, int h) {
        if (holder == null || width != w || height != h || !holder.getSurface().isValid()) return false;
        EGLContext current = EGL14.eglGetCurrentContext();
        if (current.equals(EGL14.EGL_NO_CONTEXT)) return false;
        if (!current.equals(context)) {
            release();
            context = current;
            display = EGL14.eglGetCurrentDisplay();
        }
        if (lower == EGL14.EGL_NO_SURFACE) lower = create();
        if (lower == EGL14.EGL_NO_SURFACE) return false;
        draw = EGL14.eglGetCurrentSurface(EGL14.EGL_DRAW);
        read = EGL14.eglGetCurrentSurface(EGL14.EGL_READ);
        if (!EGL14.eglMakeCurrent(display, lower, lower, context)) {
            release();
            return false;
        }
        EGL14.eglSwapInterval(display, 0);
        drawing = true;
        return true;
    }

    synchronized void end() {
        boolean shown = EGL14.eglSwapBuffers(display, lower);
        EGL14.eglMakeCurrent(display, draw, read, context);
        if (!shown) release();
        drawing = false;
        notifyAll();
    }
}
