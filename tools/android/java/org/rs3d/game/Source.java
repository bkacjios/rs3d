package org.rs3d.game;

import java.io.IOException;
import java.io.InputStream;
import java.util.List;

/** Where the game's files are copied from: a folder that the player chose, or a disc image. */
interface Source {
    class Entry {
        String name;
        boolean folder;
        long size;
        String id;      // in a folder
        long sector;    // on a disc
    }

    /** null: the top folder. */
    List<Entry> list(Entry folder) throws IOException;

    InputStream open(Entry file) throws IOException;
}
