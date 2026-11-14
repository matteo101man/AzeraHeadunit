package local.azera.bridge;

import java.io.*;
import java.nio.file.Files;
import java.security.SecureRandom;
import java.util.Locale;
import java.util.concurrent.*;
import java.util.zip.CRC32;

/** Bounded disk snapshot and serial stop-and-wait sender, shared by JVM tests and Android. */
public final class FileSender implements AutoCloseable {
    public interface Source { InputStream open() throws IOException; }
    public interface Listener { void send(String message); void status(String text, boolean busy); }
    private final ScheduledExecutorService work = Executors.newSingleThreadScheduledExecutor();
    private final Listener listener;
    private final File cache;
    private final SecureRandom random = new SecureRandom();
    private RandomAccessFile input;
    private File snapshot;
    private long id, size, offset, expected;
    private String phase = "idle", last;
    private ScheduledFuture<?> timeout;
    public FileSender(File cache, Listener listener) { this.cache = cache; this.listener = listener; }
    static String hex(long value) { return String.format(Locale.ROOT, "%08X", value & 0xffffffffL); }
    public static boolean validName(String name) {
        return name != null && name.matches("[A-Za-z0-9][A-Za-z0-9 ._-]{0,63}") && !name.endsWith(".") && !name.endsWith(" ");
    }
    private void status(String text) { listener.status(text, id != 0); }
    private void send(String text) {
        last = text;
        if (timeout != null) timeout.cancel(false);
        listener.send(text);
        timeout = work.schedule(() -> status("No file acknowledgement. Retry or cancel."), 15, TimeUnit.SECONDS);
    }
    private void clean() {
        if (timeout != null) timeout.cancel(false);
        timeout = null;
        if (input != null) try { input.close(); } catch (IOException ignored) { }
        input = null;
        if (snapshot != null) snapshot.delete();
        snapshot = null; id = 0; phase = "idle"; last = null;
    }
    public void start(Source source, String name) {
        work.execute(() -> {
            if (id != 0) { status("Finish or cancel the current transfer first."); return; }
            if (!validName(name)) { status("Use a filename of up to 64 letters, numbers, spaces, dots, - or _."); return; }
            try {
                id = Integer.toUnsignedLong(random.nextInt()); if (id == 0) id = 1;
                phase = "preparing"; status("Preparing file...");
                snapshot = Files.createTempFile(cache.toPath(), "azera-", ".azsend").toFile();
                CRC32 crc = new CRC32(); size = 0;
                try (InputStream from = source.open(); FileOutputStream to = new FileOutputStream(snapshot)) {
                    byte[] buffer = new byte[65536]; int n;
                    while ((n = from.read(buffer)) != -1) {
                        if (n == 0) throw new IOException("Input stream did not advance");
                        if (size + n > 64L * 1024 * 1024) throw new IOException("File exceeds 64 MiB");
                        to.write(buffer, 0, n); crc.update(buffer, 0, n); size += n;
                    }
                    to.getFD().sync();
                }
                input = new RandomAccessFile(snapshot, "r"); offset = expected = 0; phase = "begin";
                send("AZF1 B " + hex(id) + " " + hex(size) + " " + hex(crc.getValue()) + " " + name);
                status("Waiting for the headunit to accept the file.");
            } catch (Exception e) { clean(); status("Cannot prepare file: " + e.getMessage()); }
        });
    }
    private void next() throws IOException {
        if (offset == size) { phase = "end"; send("AZF1 E " + hex(id)); status("Verifying and saving on the headunit..."); return; }
        int count = (int) Math.min(64, size - offset); byte[] bytes = new byte[count];
        input.seek(offset); input.readFully(bytes); expected = offset + count; phase = "data";
        StringBuilder text = new StringBuilder("AZF1 D " + hex(id) + " " + hex(offset) + " ");
        for (byte b : bytes) text.append("0123456789ABCDEF".charAt((b & 255) >>> 4)).append("0123456789ABCDEF".charAt(b & 15));
        send(text.toString()); status("Sending: " + offset + " / " + size + " bytes acknowledged");
    }
    public void receive(String message) {
        work.execute(() -> {
            if (id == 0) return;
            String[] p = message.split(" ", -1);
            if (p.length != 4 || !p[0].equals("AZF1") || !p[2].matches("[0-9A-F]{8}") || !p[3].matches("[0-9A-F]{8}")) return;
            long incoming = Long.parseLong(p[2], 16), value = Long.parseLong(p[3], 16);
            if (incoming != id) return;
            if (p[1].equals("R")) {
                boolean confirmed = value == 0 && phase.equals("end") && offset == size;
                clean(); status(confirmed ? "File verified and saved on the headunit." : "Transfer rejected or completion unverified (code " + value + ")."); return;
            }
            if (!p[1].equals("A") || !(phase.equals("begin") || phase.equals("data"))) return;
            if (value < offset || (phase.equals("data") && value == offset)) return;
            if (value != expected) { send("AZF1 C " + hex(id)); clean(); status("Headunit offset mismatch; transfer stopped."); return; }
            offset = value;
            if (timeout != null) timeout.cancel(false);
            try { next(); } catch (IOException e) { send("AZF1 C " + hex(id)); clean(); status("File read failed; transfer stopped."); }
        });
    }
    public void retry() { work.execute(() -> { if (last != null) { send(last); status("Retrying the same file message."); } }); }
    public void cancel(boolean sendCancel) {
        work.execute(() -> {
            if (id == 0) return;
            boolean finishing = phase.equals("end");
            if (sendCancel) send("AZF1 C " + hex(id));
            clean(); status(finishing ? "Stopped; final save was not confirmed." : "Transfer stopped.");
        });
    }
    public void close() { work.execute(this::clean); work.shutdown(); }
}
