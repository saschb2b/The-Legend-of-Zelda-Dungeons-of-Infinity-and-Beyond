package io.github.saschb2b.beyond;

import java.io.*;
import java.security.*;
import java.util.function.IntConsumer;
import java.util.zip.*;

/** Only verified input can be unpacked into a new private game directory. */
final class Patch {
    private static void verify(byte[] actual, byte[] expected, String label) throws IOException {
        if (!MessageDigest.isEqual(actual, expected)) throw new IOException("Wrong " + label + ". Check the download.");
    }

    private static byte[] read(DataInputStream in, int n) throws IOException {
        byte[] bytes = new byte[n];
        in.readFully(bytes);
        return bytes;
    }

    static void copy(InputStream in, OutputStream out, long limit) throws IOException {
        copy(in, out, limit, null);
    }

    private static void copy(InputStream in, OutputStream out, long limit, IntConsumer progress) throws IOException {
        final long size = limit;
        int previous = 0;
        byte[] buffer = new byte[65536];
        for (int n; (n = in.read(buffer)) != -1;) {
            limit -= n;
            if (limit < 0) throw new IOException("File is too large.");
            out.write(buffer, 0, n);
            if (progress != null) {
                int percent = (int) (100 * (size - limit) / size);
                if (percent > previous) progress.accept(percent);
                previous = percent;
            }
        }
    }

    // The build expands BSDIFF's bzip2 streams and interleaves each operation
    // with its bytes, so Android's normal APK compression is the only codec needed.
    private static byte[] apply(DataInputStream patch, byte[] original, MessageDigest sha) throws IOException {
        verify(sha.digest(original), read(patch, 32), "original game");
        byte[] output = new byte[patch.readInt()];
        int old = 0, pos = 0;
        while (pos < output.length) {
            int add = patch.readInt(), literal = patch.readInt(), seek = patch.readInt();
            patch.readFully(output, pos, add + literal);
            for (int i = 0; i < add; i++, old++)
                if (old >= 0 && old < original.length) output[pos + i] += original[old];
            old += seek;
            pos += add + literal;
        }
        verify(sha.digest(output), read(patch, 32), "patched game");
        for (int n = patch.readInt(); n > 0; n--) {
            int offset = patch.readInt();
            patch.readFully(output, offset, 4);
        }
        verify(sha.digest(output), read(patch, 32), "gmRunner conversion");
        return output;
    }

    private static File child(File folder, String name) throws IOException {
        File file = new File(folder, name);
        if (!file.getCanonicalPath().startsWith(folder.getCanonicalPath() + File.separator))
            throw new IOException("Unexpected asset name.");
        File parent = file.getParentFile();
        if (!parent.mkdirs() && !parent.isDirectory()) throw new IOException("Could not create game folder.");
        return file;
    }

    // Only the app writes this directory. The caller serializes setup and supplies a
    // fresh, versioned destination. A killed process leaves only disposable staging files.
    static void install(InputStream source, InputStream delta, File root, File result, IntConsumer progress)
            throws IOException, NoSuchAlgorithmException {
        MessageDigest sha = MessageDigest.getInstance("SHA-256");
        File original = new File(root, "port.zip");
        File temp = new File(root, "port.part");
        File stage = new File(root, "preparing");
        if (result.exists()) throw new IOException("Game folder already exists.");
        remove(stage);
        try (DataInputStream patch = new DataInputStream(new BufferedInputStream(delta))) {
            long length = patch.readLong();
            byte[] expected = read(patch, 32);
            if (source != null) {
                try (OutputStream disk = new DigestOutputStream(new FileOutputStream(temp), sha)) {
                    copy(source, disk, length, progress);
                }
                verify(sha.digest(), expected, "PortMaster ZIP");
                if (!temp.renameTo(original)) throw new IOException("Could not save download.");
            } else {
                try (InputStream disk = new FileInputStream(original)) {
                    byte[] buffer = new byte[65536];
                    for (int n; (n = disk.read(buffer)) != -1;) sha.update(buffer, 0, n);
                }
                if (!MessageDigest.isEqual(sha.digest(), expected)) {
                    original.delete();
                    throw new IOException("Damaged download. Please retry.");
                }
            }
            try (ZipFile port = new ZipFile(original);
                 ZipInputStream game = new ZipInputStream(new BufferedInputStream(
                         port.getInputStream(port.getEntry("zeldadoi/zeldadoi.port"))))) {
                boolean applied = false;
                for (ZipEntry e; (e = game.getNextEntry()) != null;) {
                    String path = e.getName();
                    if (e.isDirectory() || !path.startsWith("assets/")) continue;
                    String name = path.substring(7);
                    boolean main = name.equals("game.droid");
                    try (OutputStream out = new FileOutputStream(child(stage, main ? "data.win" : name))) {
                        if (main) {
                            byte[] bytes = read(new DataInputStream(game), patch.readInt());
                            if (game.read() != -1) throw new IOException("Wrong game size.");
                            out.write(apply(patch, bytes, sha));
                            applied = true;
                        } else {
                            copy(game, out, 100000000);
                        }
                    }
                }
                if (!applied) throw new IOException("Missing game.");
                for (String name : new String[]{"patch-version.txt", "gmrunner.ini"}) {
                    try (OutputStream out = new FileOutputStream(child(stage, name))) {
                        out.write(read(patch, patch.readInt()));
                    }
                }
                for (java.util.Enumeration<? extends ZipEntry> it = port.entries(); it.hasMoreElements();) {
                    ZipEntry e = it.nextElement();
                    if (!e.isDirectory() && e.getName().startsWith("zeldadoi/license/")) {
                        try (InputStream license = port.getInputStream(e);
                             OutputStream out = new FileOutputStream(child(stage, e.getName().substring(9)))) {
                            copy(license, out, 10000000);
                        }
                    }
                }
            }
            if (!stage.renameTo(result)) throw new IOException("Could not finish game setup.");
        } finally {
            temp.delete();
            remove(stage);
        }
    }

    static void remove(File folder) {
        File[] children = folder.listFiles();
        if (children != null) for (File file : children) remove(file);
        folder.delete();
    }
}
