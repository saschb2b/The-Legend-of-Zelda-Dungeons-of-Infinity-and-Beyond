package io.github.saschb2b.beyond;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.UnknownHostException;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLPeerUnverifiedException;
import javax.net.ssl.TrustManager;
import javax.net.ssl.X509TrustManager;

/** Loads an address in a thread of its own, or sends something there. system/download_android.cpp calls everything that is public here, once in each picture. */
public final class Download extends Thread {
    private final String address;
    private final long from;
    private final boolean checked;
    private final String[] sent; // GameActivity.load
    private final byte[] bytes; // those that wait to be taken: a ring
    private int begin, count;
    private String answer = "", problem = "";
    private boolean ended, left;

    Download(String address, long from, boolean checked, String[] sent) {
        this.address = address;
        this.from = from;
        this.checked = checked;
        this.sent = sent;
        bytes = new byte[sent == null ? 4 << 20 : 1 << 16];
        setDaemon(true);
        start();
    }

    /** Copies what has arrived, at most so many bytes, and says how many these are. */
    public synchronized int take(byte[] to, int most) {
        int some = Math.min(Math.min(count, to.length), most);
        int first = Math.min(some, bytes.length - begin);
        System.arraycopy(bytes, begin, to, 0, first);
        System.arraycopy(bytes, 0, to, first, some - first);
        begin = (begin + some) % bytes.length;
        count -= some;
        if (some > 0) notifyAll();
        return some;
    }

    /** Whether take() has given everything and nothing more comes. */
    public synchronized boolean ended() { return ended && count == 0; }

    /** What the server says before the first byte, in lines as in HTTP. Empty as long as it has said nothing. */
    public synchronized String answer() { return answer; }

    /** "network", "answer" or "certificate" and what Java says about it. Empty if nothing went wrong. */
    public synchronized String problem() { return problem; }

    /** Nobody is interested any more. */
    public synchronized void leave() {
        left = true;
        notifyAll();
    }

    @Override public void run() {
        String wrong = "";
        try {
            load();
        } catch (IOException | RuntimeException | InterruptedException | GeneralSecurityException error) {
            wrong = kind(error) + " " + error;
        }
        synchronized (this) {
            problem = wrong;
            ended = true;
        }
    }

    private static String kind(Throwable error) {
        if (error instanceof UnknownHostException) return "network";
        if (error instanceof SSLPeerUnverifiedException) return "certificate";
        for (Throwable cause = error; cause != null; cause = cause.getCause()) {
            if (cause instanceof CertificateException) return "certificate";
        }
        return "answer";
    }

    // For a file with a known checksum, which may come from anybody.
    private static void takeAnyCertificate(HttpsURLConnection connection) throws GeneralSecurityException {
        TrustManager anybody = new X509TrustManager() {
            @Override public void checkClientTrusted(X509Certificate[] chain, String kind) {}
            @Override public void checkServerTrusted(X509Certificate[] chain, String kind) {}
            @Override public X509Certificate[] getAcceptedIssuers() { return new X509Certificate[0]; }
        };
        SSLContext context = SSLContext.getInstance("TLS");
        context.init(null, new TrustManager[]{anybody}, null);
        connection.setSSLSocketFactory(context.getSocketFactory());
        connection.setHostnameVerifier((name, session) -> true);
    }

    // It follows to other addresses by itself, but not from https to http.
    private void load() throws IOException, InterruptedException, GeneralSecurityException {
        HttpURLConnection connection = (HttpURLConnection) new URL(address).openConnection();
        if (!checked && connection instanceof HttpsURLConnection) takeAnyCertificate((HttpsURLConnection) connection);
        connection.setConnectTimeout(20000);
        connection.setReadTimeout(30000);
        connection.setUseCaches(false);
        connection.setRequestProperty("User-Agent", sent == null ? "app" : sent[1]); // otherwise it names the phone
        connection.setRequestProperty("Accept-Encoding", "identity"); // otherwise nobody knows how much comes
        if (from > 0) connection.setRequestProperty("Range", "bytes=" + from + "-");
        try {
            if (sent != null) send(connection);
            int status = connection.getResponseCode();
            String length = connection.getHeaderField("Content-Length"), range = connection.getHeaderField("Content-Range");
            synchronized (this) {
                answer = "HTTP/1.1 " + status + "\nContent-Length: " + (length == null ? "" : length) + "\nContent-Range: " + (range == null ? "" : range);
            }
            if (status != 200 && status != 206) return;
            try (InputStream stream = connection.getInputStream()) {
                byte[] piece = new byte[1 << 16];
                for (int some; (some = stream.read(piece)) >= 0;) {
                    if (!keep(piece, some)) return;
                }
            }
        } finally {
            connection.disconnect();
        }
    }

    private void send(HttpURLConnection connection) throws IOException {
        byte[] json = sent[0].getBytes(StandardCharsets.UTF_8);
        connection.setRequestProperty("Content-Type", "application/json");
        int colon = sent[2].indexOf(": ");
        if (colon > 0) connection.setRequestProperty(sent[2].substring(0, colon), sent[2].substring(colon + 2));
        connection.setDoOutput(true); // which makes it a POST
        connection.setFixedLengthStreamingMode(json.length);
        try (OutputStream stream = connection.getOutputStream()) {
            stream.write(json);
        }
    }

    // Waits until there is room. False if nobody wants the bytes any more.
    private synchronized boolean keep(byte[] piece, int some) throws InterruptedException {
        while (!left && count + some > bytes.length) wait();
        int end = (begin + count) % bytes.length, first = Math.min(some, bytes.length - end);
        System.arraycopy(piece, 0, bytes, end, first);
        System.arraycopy(piece, first, bytes, 0, some - first);
        count += some;
        return !left;
    }
}
