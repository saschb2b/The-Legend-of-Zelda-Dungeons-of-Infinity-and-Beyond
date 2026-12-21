package io.github.saschb2b.beyond;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Typeface;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import java.io.*;
import java.net.URL;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import javax.net.ssl.HttpsURLConnection;

/** Keep the original launcher component so installed shortcuts survive the upgrade. */
public final class Installer extends Activity {
    private static final ExecutorService SETUP = Executors.newSingleThreadExecutor();
    private TextView status;
    private ProgressBar progress;
    private Button retry;
    private boolean ready, resumed;

    private TextView text(LinearLayout panel, String label, int size, int color) {
        TextView view = new TextView(this);
        view.setText(label);
        view.setTextSize(size);
        view.setTextColor(color);
        view.setGravity(Gravity.CENTER);
        view.setPadding(0, 12, 0, 12);
        panel.addView(view);
        return view;
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout panel = new LinearLayout(this);
        panel.setBackgroundColor(0xff0c2123);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER);
        int space = Math.round(24 * getResources().getDisplayMetrics().density);
        panel.setPadding(space, space, space, space);
        ImageView key = new ImageView(this);
        key.setImageDrawable(getApplicationInfo().loadIcon(getPackageManager()));
        panel.addView(key, space * 3, space * 3);
        text(panel, "Dungeons of Infinity\nand Beyond", 30, 0xfffff3d4).setTypeface(Typeface.SERIF, Typeface.BOLD);
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setProgressTintList(android.content.res.ColorStateList.valueOf(0xfff9c163));
        panel.addView(progress, space * 10, space);
        status = text(panel, "", 16, 0xffc1d9cc);
        retry = new Button(this);
        retry.setText("Try again");
        retry.setOnClickListener(v -> prepare());
        panel.addView(retry);
        setContentView(panel);
        prepare();
    }

    private void prepare() {
        retry.setVisibility(View.GONE);
        progress.setIndeterminate(true);
        progress.setVisibility(View.VISIBLE);
        status.setText("Opening the dungeon…");
        SETUP.execute(() -> {
            File root = getFilesDir();
            File game = new File(root, InstallerInfo.GAME);
            try {
                if (!game.isDirectory()) {
                    install(root, game);
                    File[] prior = root.listFiles(f -> f.isDirectory() &&
                        f.getName().matches("game-[0-9]+\\.[0-9]+\\.[0-9]+-[0-9a-f]{16}") && !f.equals(game));
                    if (prior != null) for (File old : prior) Patch.remove(old);
                }
                runOnUiThread(() -> { ready = true; play(); });
            } catch (Exception error) {
                runOnUiThread(() -> {
                    progress.setVisibility(View.GONE);
                    status.setText(error instanceof java.net.UnknownHostException || error instanceof java.net.SocketException
                            || error instanceof java.net.SocketTimeoutException
                            ? "Connect to the internet to download the game."
                            : "Could not prepare the game. Check your connection and free space.");
                    retry.setVisibility(View.VISIBLE);
                });
            }
        });
    }

    private void install(File root, File game) throws Exception {
        HttpsURLConnection connection = null;
        try {
            if (!new File(root, "port.zip").isFile()) {
                runOnUiThread(() -> status.setText("Downloading from PortMaster · 44 MiB"));
                connection = (HttpsURLConnection) new URL(InstallerInfo.ZIP).openConnection();
                connection.setConnectTimeout(15000);
                connection.setReadTimeout(30000);
                connection.setRequestProperty("User-Agent", "Dungeons-of-Infinity-and-Beyond");
                int code = connection.getResponseCode();
                if (code != 200) throw new IOException("PortMaster returned HTTP " + code);
            } else runOnUiThread(() -> status.setText("Updating the game…"));
            try (InputStream source = connection == null ? null : connection.getInputStream();
                 InputStream patch = getAssets().open("patch.bin")) {
                Patch.install(source, patch, root, game, percent -> runOnUiThread(() -> {
                    progress.setIndeterminate(percent == 100);
                    progress.setProgress(percent);
                    status.setText(percent == 100 ? "Preparing the game…" : "Downloading from PortMaster · " + percent + "%");
                }));
            }
        } finally {
            if (connection != null) connection.disconnect();
        }
    }

    @Override protected void onResume() { super.onResume(); resumed = true; play(); }
    @Override protected void onPause() { resumed = false; super.onPause(); }

    private void play() {
        if (!resumed || !ready || isFinishing() || isDestroyed()) return;
        ready = false;
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }
}
