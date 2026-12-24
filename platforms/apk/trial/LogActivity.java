package io.github.saschb2b.beyond;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Point;
import android.os.Build;
import android.os.Bundle;
import android.view.Display;
import java.io.File;
import java.io.FileNotFoundException;
import java.util.Scanner;

/** Only a trial has it: a second icon that hands over what the program had to say, because nobody else can look into the app's folder. */
public final class LogActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        Display display = getWindowManager().getDefaultDisplay();
        Point size = new Point();
        display.getRealSize(size);
        String chip = Build.VERSION.SDK_INT >= 31 ? Build.SOC_MODEL : Build.HARDWARE;
        String text = Build.MANUFACTURER + " " + Build.MODEL + ", " + chip + ", Android " + Build.VERSION.RELEASE + ", " + size.x + "x" + size.y
            + ", " + Math.round(display.getRefreshRate()) + " Hz\n" + logs();
        startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text), null));
        finish();
    }

    /** The program names the other file in its log if the start before did not end by itself. */
    private String logs() {
        String log = read("log.txt"), before = "log-before.txt";
        return log.contains(before) ? log + "\n" + before + "\n" + read(before) : log;
    }

    private String read(String name) {
        try (Scanner file = new Scanner(new File(getFilesDir(), name), "UTF-8")) {
            return file.useDelimiter("\\A").next();
        } catch (FileNotFoundException error) {
            return "The game has not been started yet.";
        }
    }
}
