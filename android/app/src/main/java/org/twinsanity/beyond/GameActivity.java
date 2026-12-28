package org.twinsanity.beyond;

import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ViewGroup;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** O jogo: a SDLActivity com o disco escolhido, as pastas do app e o controle na tela. */
public class GameActivity extends SDLActivity {
    private TouchPad pad;
    private boolean cutout;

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
            String env = getIntent().getStringExtra("env");
            for (String pair : env == null ? new String[0] : env.split(";")) {
                int equals = pair.indexOf('=');
                if (equals > 0) {
                    Os.setenv(pair.substring(0, equals), pair.substring(equals + 1), true);
                }
            }
        } catch (IOException | ErrnoException e) {
            Log.e("Twinsanity", "pastas do jogo", e);
        }
        super.onCreate(state);
        SharedPreferences prefs = getSharedPreferences("beyond", MODE_PRIVATE);
        cutout = prefs.getInt("app.cutout", 1) != 0;
        if (prefs.getInt("app.sustained", 0) != 0 && getSystemService(PowerManager.class).isSustainedPerformanceModeSupported()) {
            getWindow().setSustainedPerformanceMode(true);
        }
        if (prefs.getInt("app.touch", 1) != 0) {
            pad = new TouchPad(this, false);
            addContentView(pad, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        fullScreen();
    }

    private void fullScreen() {
        Ui.immersive(getWindow());
        WindowManager.LayoutParams window = getWindow().getAttributes();
        window.layoutInDisplayCutoutMode = cutout ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
                : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER;
        getWindow().setAttributes(window);
    }

    @Override
    public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) {
            fullScreen();
        }
    }

    // O botão voltar pergunta antes de sair (o de um controle físico é um botão do jogo)
    private void askToQuit() {
        new AlertDialog.Builder(this).setTitle("Sair do jogo?").setMessage("O que não foi salvo se perde.")
                .setPositiveButton("Sair", (dialog, which) -> {
                    finish();
                    Process.killProcess(Process.myPid());
                }).setNegativeButton("Continuar", null).show();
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
        boolean gamepad = (event.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || KeyEvent.isGamepadButton(event.getKeyCode());
        if (gamepad && pad != null) {
            pad.hide();
        }
        if (!gamepad && event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_UP) {
                askToQuit();
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (pad != null && (event.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
                && Math.abs(event.getX()) + Math.abs(event.getY()) > 0.5f) {
            pad.hide();
        }
        return super.dispatchGenericMotionEvent(event);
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
