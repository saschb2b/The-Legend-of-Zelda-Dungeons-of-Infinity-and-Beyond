package io.github.saschb2b.beyond;

import java.io.*;
import java.security.*;
import java.util.function.IntConsumer;
import java.util.zip.*;

/** The installer reads only the known ZIP. Nothing from the port is ever executed. */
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

    static void build(InputStream source, InputStream delta, File cache, File result)
            throws IOException, NoSuchAlgorithmException {
        build(source, delta, cache, result, null);
    }

    static void build(InputStream source, InputStream delta, File cache, File result, IntConsumer progress)
            throws IOException, NoSuchAlgorithmException {
        MessageDigest sha = MessageDigest.getInstance("SHA-256");
        File temp = File.createTempFile("original", ".zip", cache);
        try (DataInputStream patch = new DataInputStream(new BufferedInputStream(delta))) {
            try (OutputStream disk = new DigestOutputStream(new FileOutputStream(temp), sha)) {
                copy(source, disk, patch.readLong(), progress);
            }
            verify(sha.digest(), read(patch, 32), "PortMaster ZIP");
            try (ZipFile port = new ZipFile(temp);
                 ZipInputStream game = new ZipInputStream(new BufferedInputStream(
                         port.getInputStream(port.getEntry("zeldadoi/zeldadoi.port"))));
                 ZipOutputStream out = new ZipOutputStream(new BufferedOutputStream(new FileOutputStream(result)))) {
                // All entries are covered by the pinned outer ZIP hash above.
                boolean applied = false;
                for (ZipEntry e; (e = game.getNextEntry()) != null;) {
                    String path = e.getName();
                    if (e.isDirectory() || !path.startsWith("assets/")) continue;
                    String name = path.substring(7);
                    if (name.equals("game.droid")) {
                        out.putNextEntry(new ZipEntry("Beyond/data.win"));
                        byte[] original = read(new DataInputStream(game), patch.readInt());
                        if (game.read() != -1) throw new IOException("Wrong game size.");
                        out.write(apply(patch, original, sha));
                        applied = true;
                    } else {
                        out.putNextEntry(new ZipEntry("Beyond/" + name));
                        copy(game, out, 100000000);
                    }
                }
                if (!applied) throw new IOException("Missing game.");
                for (String name : new String[]{"patch-version.txt", "gmrunner.ini"}) {
                    out.putNextEntry(new ZipEntry("Beyond/" + name));
                    out.write(read(patch, patch.readInt()));
                }
                for (java.util.Enumeration<? extends ZipEntry> it = port.entries(); it.hasMoreElements();) {
                    ZipEntry e = it.nextElement();
                    if (!e.isDirectory() && e.getName().startsWith("zeldadoi/license/")) {
                        out.putNextEntry(new ZipEntry("Beyond/" + e.getName().substring(9)));
                        try (InputStream license = port.getInputStream(e)) {
                            copy(license, out, 10000000);
                        }
                    }
                }
            }
        } finally {
            temp.delete();
        }
    }
}
