package org.rs3d.game;

import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** The files on a CD image (ISO 9660): plain sectors (.iso), or whole ones as in a .bin. */
class DiscImage implements Source {
    private static final int DATA = 2048;
    private static final int[][] SECTORS = {{2048, 0}, {2352, 16}, {2352, 24}, {2336, 8}};     // size, where the data starts

    private final FileChannel file;
    private int size, skip;
    private Entry top;

    DiscImage(FileChannel file) throws IOException {
        this.file = file;
        for (int[] s : SECTORS) {
            size = s[0];
            skip = s[1];
            if (file.size() < 17L * size)
                continue;
            byte[] b = sector(16);
            if (b[0] == 1 && new String(b, 1, 5, StandardCharsets.US_ASCII).equals("CD001")) {
                top = entry(b, 156);
                return;
            }
        }
        throw new IOException("this is not an image of a CD");
    }

    private byte[] sector(long n) throws IOException {
        ByteBuffer b = ByteBuffer.allocate(DATA);
        long at = n * size + skip;
        while (b.hasRemaining()) {
            int got = file.read(b, at + b.position());
            if (got <= 0)
                throw new IOException("the disc image ends too early");
        }
        return b.array();
    }

    private static long word(byte[] b, int at) {
        return b[at] & 0xffL | (b[at + 1] & 0xffL) << 8 | (b[at + 2] & 0xffL) << 16 | (b[at + 3] & 0xffL) << 24;
    }

    private static Entry entry(byte[] b, int at) {
        Entry e = new Entry();
        e.sector = word(b, at + 2);
        e.size = word(b, at + 10);
        e.folder = (b[at + 25] & 2) != 0;
        e.name = new String(b, at + 33, Math.min(b[at + 32] & 0xff, DATA - at - 33), StandardCharsets.ISO_8859_1);
        int version = e.name.indexOf(';');
        if (version >= 0)
            e.name = e.name.substring(0, version);
        return e;
    }

    @Override
    public List<Entry> list(Entry folder) throws IOException {
        Entry f = folder == null ? top : folder;
        List<Entry> out = new ArrayList<>();
        for (long n = 0; n * DATA < Math.min(f.size, 1 << 20); n++) {
            byte[] b = sector(f.sector + n);
            for (int at = 0; at + 34 <= DATA && b[at] != 0; at += b[at] & 0xff) {
                if ((b[at + 32] & 0xff) == 1 && b[at + 33] <= 1 && b[at + 33] >= 0)
                    continue;       // the folder itself and the one above
                Entry e = entry(b, at);
                if (!e.name.isEmpty() && !e.name.contains("/") && !e.name.startsWith(".."))
                    out.add(e);
            }
        }
        return out;
    }

    @Override
    public InputStream open(Entry e) {
        return new InputStream() {
            private long next = e.sector, left = e.size;
            private byte[] part = new byte[0];
            private int at;

            @Override
            public int read() throws IOException {
                byte[] one = new byte[1];
                return read(one, 0, 1) == 1 ? one[0] & 0xff : -1;
            }

            @Override
            public int read(byte[] to, int start, int count) throws IOException {
                if (left <= 0)
                    return -1;
                int done = 0;
                while (done < count && left > 0) {
                    if (at == part.length) {
                        part = sector(next++);
                        at = 0;
                    }
                    int n = (int) Math.min(Math.min(count - done, part.length - at), left);
                    System.arraycopy(part, at, to, start + done, n);
                    at += n;
                    done += n;
                    left -= n;
                }
                return done;
            }
        };
    }
}
