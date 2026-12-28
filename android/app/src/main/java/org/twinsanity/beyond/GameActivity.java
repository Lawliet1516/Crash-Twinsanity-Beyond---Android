package org.twinsanity.beyond;

import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** O jogo: a SDLActivity com o disco escolhido, as pastas do app e o controle na tela. */
public class GameActivity extends SDLActivity {
    private TouchPad pad;

    @Override
    protected void onCreate(Bundle state) {
        // Antes do SDL chamar o main: os ajustes, os saves e o log.txt ficam em Android/data/org.twinsanity.beyond/files
        File files = getExternalFilesDir(null);
        File fonts = new File(files, "fonts");
        fonts.mkdirs();
        try {
            for (String name : getAssets().list("fonts")) {
                copy("fonts/" + name, new File(fonts, name));
            }
            Os.setenv("HOME", files.getAbsolutePath(), true);
            Os.setenv("XDG_CONFIG_HOME", files.getAbsolutePath(), true);
            Os.setenv("TWIN_UI_FONTS", fonts.getAbsolutePath(), true);
        } catch (IOException | ErrnoException e) {
            Log.e("Twinsanity", "pastas do jogo", e);
        }
        super.onCreate(state);
        pad = new TouchPad(this);
        addContentView(pad, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    @Override
    protected String[] getArguments() {
        String iso = getIntent().getStringExtra("iso");
        return iso == null ? new String[0] : new String[] {"--iso", iso};
    }

    // Um controle físico em uso esconde o da tela; um toque o traz de volta (TouchPad)
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (pad != null && (event.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD) {
            pad.hide();
        }
        return super.dispatchKeyEvent(event);
    }

    private void copy(String asset, File target) throws IOException {
        try (InputStream in = getAssets().open(asset); OutputStream out = new FileOutputStream(target)) {
            byte[] buffer = new byte[65536];
            for (int n; (n = in.read(buffer)) > 0;) {
                out.write(buffer, 0, n);
            }
        }
    }
}
