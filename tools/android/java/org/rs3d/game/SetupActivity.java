package org.rs3d.game;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.os.ParcelFileDescriptor;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * The first screen. The app holds nothing of the original: the player chooses the folder with the game or an image of its CD, and
 * the files that are needed are copied into the app's own storage. When they are there it goes straight to the game.
 */
public class SetupActivity extends Activity {
    private static final String[] NEEDED = {"BUNDLE.000", "BUNDLE.001", "BUNDLE.002", "BUNDLE.003", "DATA/BUNDLE.000",
        "DATA/BUNDLE.001", "DATA/OUT/DATA.HDR", "DATA/OUT/DATA.DAT"};
    private static final int FOLDER = 1, DISC = 2;
    private static final int EXE_TIME = 0x3777F753;     // every version 1.2: CD with the update, GOG, Steam

    private TextView text;
    private LinearLayout buttons;
    private File game, ready;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        game = new File(getFilesDir(), "game");
        ready = new File(getFilesDir(), "ready");       // made last: a copy that was broken off does not count
        if (ready.exists()) {
            play();
            return;
        }
        final int gap = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        page.setPadding(2 * gap, gap, 2 * gap, gap);
        text = new TextView(this);
        text.setTextSize(18);
        text.setGravity(Gravity.CENTER);
        text.setPadding(0, 0, 0, gap);
        buttons = new LinearLayout(this);
        Button folder = new Button(this), disc = new Button(this);
        folder.setText("Choose folder");
        folder.setOnClickListener(v -> choose(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), FOLDER));
        disc.setText("Choose disc image");
        disc.setOnClickListener(v -> choose(
            new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), DISC));
        buttons.addView(folder);
        buttons.addView(disc);
        page.addView(text);
        page.addView(buttons, new LinearLayout.LayoutParams(-2, -2));
        setContentView(page);
        folder.requestFocus();
        text.setText("This is an unofficial fan project. It needs the original PC game (GOG, Steam, or CD with update 1.2).\n\n"
            + "Copy the game's folder from your PC to this device and choose it here: the one with ROGUE SQUADRON.EXE, BUNDLE.000 "
            + "and DATA. Or choose an image of the CD (.iso or .bin).\n\nA controller is needed to play.");
    }

    /** Starts in Download, where files from a PC usually go. */
    private void choose(Intent intent, int what) {
        intent.putExtra(DocumentsContract.EXTRA_INITIAL_URI,
            DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:Download"));
        startActivityForResult(intent, what);
    }

    private void play() {
        // for tests: adb shell am start -n org.rs3d.game/.SetupActivity -e RE_LEVEL 3 (docs/running.md)
        Bundle more = getIntent().getExtras();
        if (more != null && (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0)
            for (String name : more.keySet())
                if (name.startsWith("RE_") && more.getString(name) != null)
                    try {
                        Os.setenv(name, more.getString(name), true);
                    } catch (ErrnoException e) {
                        Log.w("rs3d", e);
                    }
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null)
            return;
        final Uri uri = data.getData();
        buttons.setVisibility(View.GONE);
        text.setText("Looking for the game…");
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            String error;
            try {
                error = request == DISC ? copyDisc(uri) : copy(new Folder(uri));
            } catch (Exception e) {
                error = "The files could not be copied: " + e.getMessage();
            }
            final String message = error;
            runOnUiThread(() -> {
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                if (isDestroyed())
                    return;
                if (message == null) {
                    play();
                    return;
                }
                text.setText(message);
                buttons.setVisibility(View.VISIBLE);
                buttons.getChildAt(0).requestFocus();
            });
        }).start();
    }

    private class Folder implements Source {
        private final Uri tree;

        Folder(Uri tree) {
            this.tree = tree;
        }

        @Override
        public List<Source.Entry> list(Source.Entry folder) {
            String id = folder == null ? DocumentsContract.getTreeDocumentId(tree) : folder.id;
            List<Source.Entry> out = new ArrayList<>();
            String[] want = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE};
            try (Cursor c = getContentResolver().query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), want, null, null, null)) {
                while (c != null && c.moveToNext()) {
                    Source.Entry e = new Source.Entry();
                    e.id = c.getString(0);
                    e.name = c.getString(1);
                    e.folder = Document.MIME_TYPE_DIR.equals(c.getString(2));
                    e.size = c.getLong(3);
                    if (e.name != null && !e.name.contains("/") && !e.name.equals("..") && !e.name.equals("."))
                        out.add(e);
                }
            }
            return out;
        }

        @Override
        public InputStream open(Source.Entry file) throws IOException {
            return getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, file.id));
        }
    }

    private String copyDisc(Uri uri) throws IOException {
        try (ParcelFileDescriptor file = getContentResolver().openFileDescriptor(uri, "r");
             FileInputStream in = new FileInputStream(file.getFileDescriptor())) {
            return copy(new DiscImage(in.getChannel()));
        }
    }

    private static Source.Entry find(List<Source.Entry> entries, String name, boolean folder) {
        for (Source.Entry e : entries)
            if (e.folder == folder && e.name.equalsIgnoreCase(name))
                return e;
        return null;
    }

    /** null: all is there. */
    private String copy(Source from) throws IOException {
        List<Source.Entry> files = from.list(null);
        Source.Entry below = find(files, "ROGUE", true);       // Steam and the CD: the game is one folder further down
        if (find(files, "BUNDLE.000", false) == null && below != null)
            files = from.list(below);
        Source.Entry data = find(files, "DATA", true);
        if (find(files, "BUNDLE.000", false) == null || data == null)
            return "The game is not there. It needs the folder with ROGUE SQUADRON.EXE, BUNDLE.000 and DATA, or an image of the CD.";

        delete(game);
        ready.delete();
        if (!game.mkdirs())
            return "The app's own folder cannot be written.";
        boolean exe = false;
        for (Source.Entry e : files) {
            String name = e.name.toUpperCase(Locale.ROOT);
            if (e.folder)
                continue;
            if (name.startsWith("BUNDLE.")) {
                copyFile(from, e, new File(game, name));
            } else if (name.endsWith(".EXE") && e.size < 16 << 20 && !exe) {
                File to = new File(game, "ROGUE SQUADRON.EXE");
                copyFile(from, e, to);
                exe = isGame(to);
                if (!exe)
                    to.delete();
            }
        }
        if (!exe)
            return "The ROGUE SQUADRON.EXE there is not version 1.2. The first CD has 1.0: install it on a PC with the 1.2 update and "
                + "choose that folder. GOG, Steam and later CDs have 1.2.";
        copyFolder(from, data, new File(game, "DATA"), 0);
        for (String f : NEEDED)
            if (!new File(game, f).isFile())
                return f + " is missing there.";
        new FileOutputStream(ready).close();
        return null;
    }

    private void copyFolder(Source from, Source.Entry folder, File to, int depth) throws IOException {
        if (!to.mkdirs() && !to.isDirectory())
            throw new IOException(to.getName());
        for (Source.Entry e : from.list(folder)) {
            File f = new File(to, e.name.toUpperCase(Locale.ROOT));
            if (!e.folder)
                copyFile(from, e, f);
            else if (depth < 8)
                copyFolder(from, e, f, depth + 1);
        }
    }

    private void copyFile(Source from, Source.Entry e, File to) throws IOException {
        runOnUiThread(() -> text.setText("Copying " + e.name + "…"));
        try (InputStream in = from.open(e);
             OutputStream out = new FileOutputStream(to)) {
            if (in == null)
                throw new IOException(e.name);
            byte[] part = new byte[1 << 18];
            for (int n; (n = in.read(part)) > 0; )
                out.write(part, 0, n);
        }
    }

    private static boolean isGame(File f) throws IOException {
        byte[] b = Files.readAllBytes(f.toPath());
        int pe = b.length > 0x40 ? word(b, 0x3c) : -1;
        return pe >= 0 && pe < b.length - 12 && word(b, pe) == 0x4550 && word(b, pe + 8) == EXE_TIME;
    }

    private static int word(byte[] b, int at) {
        return b[at] & 0xff | (b[at + 1] & 0xff) << 8 | (b[at + 2] & 0xff) << 16 | (b[at + 3] & 0xff) << 24;
    }

    private static void delete(File f) {
        File[] below = f.listFiles();
        if (below != null)
            for (File g : below)
                delete(g);
        f.delete();
    }
}
