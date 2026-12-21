package io.github.saschb2b.beyond;

import java.io.*;
import java.nio.file.Files;
import java.util.Arrays;

/** Exercise the app's first install, interrupted installation and offline update. */
final class PatchCheck {
    public static void main(String[] args) throws Exception {
        File root = new File(args[0], "android");
        if (!root.mkdir()) throw new IOException("Missing Android test folder");
        File result = new File(root, "Beyond");
        File delta = new File(args[0], "patch.bin");
        try (InputStream bad = new ByteArrayInputStream(new byte[5]);
             InputStream patch = new FileInputStream(delta)) {
            Patch.install(bad, patch, root, result, null);
            throw new AssertionError("Invalid archive accepted");
        } catch (IOException expected) {
            if (result.exists() || !expected.getMessage().contains("PortMaster ZIP")) throw expected;
        }
        File partial = new File(root, "preparing");
        if (!partial.mkdir() || !new File(partial, "stale").createNewFile()) throw new IOException();
        try (InputStream source = new FileInputStream(args[1]);
             InputStream patch = new FileInputStream(delta)) {
            int[] progress = {0};
            Patch.install(source, patch, root, result, percent -> {
                if (percent <= progress[0] || percent > 100) throw new AssertionError("Invalid progress");
                progress[0] = percent;
            });
            if (progress[0] != 100) throw new AssertionError("Incomplete download");
        }
        File saves = new File(root, "Saves");
        if (!saves.mkdir()) throw new IOException();
        File slot = new File(saves, "slot");
        Files.write(slot.toPath(), new byte[]{1, 2, 3});
        File update = new File(root, "update");
        try (InputStream patch = new FileInputStream(delta)) {
            Patch.install(null, patch, root, update, null);
        }
        if (!Arrays.equals(Files.readAllBytes(slot.toPath()), new byte[]{1, 2, 3})
                || !new File(result, "data.win").isFile()) throw new AssertionError("Lost previous data");
    }
}
