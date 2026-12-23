package org.rs3d.game;

import java.io.InputStream;
import java.io.RandomAccessFile;
import java.util.zip.CRC32;

/** Lists a disc image with the CRC-32 of every file outside DIRECTX and INSTALL: tests/android/disc.sh compares it with bsdtar's. */
public class DiscTest {
    public static void main(String[] a) throws Exception {
        try (RandomAccessFile f = new RandomAccessFile(a[0], "r")) {
            walk(new DiscImage(f.getChannel()), null, "");
        }
    }

    private static void walk(Source s, Source.Entry folder, String path) throws Exception {
        for (Source.Entry e : s.list(folder)) {
            if (e.folder) {
                if (!e.name.equals("DIRECTX") && !e.name.equals("INSTALL"))
                    walk(s, e, path + e.name + "/");
                continue;
            }
            CRC32 crc = new CRC32();
            byte[] part = new byte[100003];
            try (InputStream in = s.open(e)) {
                for (int n; (n = in.read(part)) > 0; )
                    crc.update(part, 0, n);
            }
            System.out.printf("%08x %s%n", crc.getValue(), (path + e.name).replace('_', ' '));
        }
    }
}
