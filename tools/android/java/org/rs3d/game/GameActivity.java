package org.rs3d.game;

import android.app.AlertDialog;
import android.os.Process;
import android.text.InputFilter;
import android.text.InputType;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;

import org.libsdl.app.SDLActivity;

import java.util.concurrent.CountDownLatch;

/** The game: everything is in libmain.so, SDL included. */
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        Process.killProcess(Process.myPid());       // the game cannot start twice in one process
    }

    /**
     * A text field of the game (src/linux/android.c), from its thread, which waits. null: cancelled.
     * A passcode takes only A to Z and the space, a name what the game's font has.
     */
    public String askText(String title, String text, int max, boolean passcode) {
        final String[] typed = {null};
        final CountDownLatch done = new CountDownLatch(1);
        runOnUiThread(() -> {
            if (isFinishing() || isDestroyed()) {
                done.countDown();
                return;
            }
            EditText field = new EditText(this);
            field.setSingleLine(true);
            field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                | (passcode ? InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
                            : InputType.TYPE_TEXT_FLAG_CAP_WORDS));
            field.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
            InputFilter allowed = (in, start, end, to, from, until) -> {
                StringBuilder out = new StringBuilder();
                for (int i = start; i < end; i++) {
                    char c = in.charAt(i);
                    if (passcode)
                        c = Character.toUpperCase(c);
                    if (passcode ? c >= 'A' && c <= 'Z' || c == ' ' : c >= ' ' && c <= '~')
                        out.append(c);
                }
                return out.toString().contentEquals(in.subSequence(start, end)) ? null : out;
            };
            field.setFilters(new InputFilter[] {allowed, new InputFilter.LengthFilter(max)});
            field.setText(text);
            field.setSelection(field.length());
            AlertDialog dialog = new AlertDialog.Builder(this).setTitle(title).setView(field)
                .setPositiveButton(android.R.string.ok, (d, which) -> typed[0] = field.getText().toString())
                .setNegativeButton(android.R.string.cancel, null)
                .setOnDismissListener(d -> done.countDown()).create();
            field.setOnEditorActionListener((view, action, event) -> {
                dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick();
                return true;
            });
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE
                | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
            dialog.show();
            field.requestFocus();
        });
        try {
            done.await();
        } catch (InterruptedException e) {
            return null;
        }
        return typed[0];
    }
}
