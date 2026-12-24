package io.github.saschb2b.beyond;

import android.app.Application;
import java.io.File;

/** Clears away what versions up to 2.2.4 kept beside the saves, about 100 MB: their changed copy of the game, whole or half made. */
public final class App extends Application {
    @Override public void onCreate() {
        super.onCreate();
        File[] old = getFilesDir().listFiles((folder, name) -> name.matches("game-\\d+\\.\\d+\\.\\d+-[0-9a-f]{16}|preparing|port\\.part|gmrunner\\.log"));
        if (old != null) for (File file : old) delete(file);
    }

    private static void delete(File file) {
        File[] inside = file.listFiles();
        if (inside != null) for (File one : inside) delete(one);
        file.delete();
    }
}
