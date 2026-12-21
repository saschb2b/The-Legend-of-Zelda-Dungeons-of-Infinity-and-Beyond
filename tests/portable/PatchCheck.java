package io.github.saschb2b.beyond;

import java.io.*;

/** Run the same patch implementation used by downloads and the Android picker. */
final class PatchCheck {
    public static void main(String[] args) throws Exception {
        File directory = new File(args[0]);
        File result = new File(directory, "Beyond.zip");
        File delta = new File(directory, "patch.bin");
        try (InputStream bad = new ByteArrayInputStream(new byte[5]);
             InputStream patch = new FileInputStream(delta)) {
            Patch.build(bad, patch, directory, result);
            throw new AssertionError("Invalid archive accepted");
        } catch (IOException expected) {
            if (result.exists() || !expected.getMessage().contains("PortMaster ZIP")) throw expected;
        }
        try (InputStream source = new FileInputStream(args[1]);
             InputStream patch = new FileInputStream(delta)) {
            int[] progress = {0};
            Patch.build(source, patch, directory, result, percent -> {
                if (percent <= progress[0] || percent > 100) throw new AssertionError("Invalid progress");
                progress[0] = percent;
            });
            if (progress[0] != 100) throw new AssertionError("Incomplete download");
        }
    }
}
