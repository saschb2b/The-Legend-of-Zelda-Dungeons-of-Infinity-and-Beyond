package io.github.saschb2b.beyond;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.view.View;
import android.widget.*;
import java.io.*;

public final class Installer extends Activity {
    private static final int PICK = 1, SAVE = 2;
    private Button pick;
    private TextView status;
    private LinearLayout panel;
    private File result;

    private TextView line(String text, int size, int color) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        view.setTextColor(color);
        view.setPadding(0, 20, 0, 20);
        panel.addView(view);
        return view;
    }

    private Button button(String text) {
        Button view = new Button(this);
        view.setText(text);
        view.setAllCaps(false);
        view.setTextColor(0xff0c2123);
        view.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xffc1d9cc));
        panel.addView(view);
        return view;
    }

    private void link(String label, String url) {
        button(label).setOnClickListener(v -> {
            try {
                startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
            } catch (ActivityNotFoundException error) {
                status.setText("No app can open this link. Install a browser or Obtainium first.");
            }
        });
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        result = new File(getCacheDir(), "Beyond.zip");
        ScrollView scroll = new ScrollView(this);
        panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        int space = Math.round(24 * getResources().getDisplayMetrics().density);
        panel.setPadding(space, space, space, space);
        scroll.setBackgroundColor(Color.rgb(12, 33, 35));
        scroll.addView(panel);
        setContentView(scroll);
        line("BEYOND   /   PATCH INSTALLER", 13, 0xffffc163);
        line("Dungeons of Infinity\nand Beyond", 32, 0xfffff3d4);
        line("Choose the original PortMaster zeldadoi.zip (1.1.6 VM). The patch runs on this device. Allow 250 MB of free space.", 17, 0xffc1d9cc);
        pick = button("Choose PortMaster ZIP");
        pick.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xfff9c163));
        pick.setOnClickListener(v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK));
        status = line("", 17, 0xffffc163);
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        line("After saving Beyond.zip, extract it into Internal storage → gmrunner. Open Beyond in gmRunner 0.3.1 with shared storage enabled. Keep the Saves folder when updating.", 16, 0xffc1d9cc);
        Button run = button("Open gmRunner");
        run.setOnClickListener(v -> {
            Intent intent = getPackageManager().getLaunchIntentForPackage("org.gmrunner.app");
            if (intent != null) startActivity(intent);
            else status.setText("Install gmRunner 0.3.1 separately first.");
        });
        line("Downloads", 20, 0xfffff3d4);
        link("Original PortMaster ZIP", InstallerInfo.ZIP);
        link("gmRunner 0.3.1 for Android", InstallerInfo.RUNNER);
        if (InstallerInfo.RELEASE)
            link("Track installer updates in Obtainium",
                    "obtainium://add/https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond");
    }

    @Override protected void onActivityResult(int request, int code, Intent data) {
        super.onActivityResult(request, code, data);
        if (code != RESULT_OK || data == null || data.getData() == null) {
            result.delete();
            pick.setEnabled(true);
            status.setText("Cancelled.");
            return;
        }
        Uri uri = data.getData();
        pick.setEnabled(false);
        status.setText(request == PICK ? "Checking and patching…" : "Saving…");
        new Thread(() -> {
            try {
                if (request == PICK) {
                    try (InputStream input = getContentResolver().openInputStream(uri);
                         InputStream patch = getAssets().open("patch.bin")) {
                        Patch.build(input, patch, getCacheDir(), result);
                    }
                    runOnUiThread(() -> {
                        if (!isDestroyed()) startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT)
                                .setType("application/zip").putExtra(Intent.EXTRA_TITLE, "Beyond.zip"), SAVE);
                    });
                } else {
                    try (InputStream in = new FileInputStream(result);
                         OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                        Patch.copy(in, out, Long.MAX_VALUE);
                    }
                    finishWork("Saved. Extract Beyond.zip into the gmrunner folder.");
                }
            } catch (Exception error) {
                finishWork("Installation failed. " + error.getMessage());
            }
        }).start();
    }

    private void finishWork(String message) {
        result.delete();
        runOnUiThread(() -> {
            pick.setEnabled(true);
            status.setText(message);
        });
    }
}
