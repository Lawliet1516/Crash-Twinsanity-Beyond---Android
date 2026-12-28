package org.twinsanity.beyond;

import android.app.AlertDialog;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.RelativeLayout;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** O jogo: a SDLActivity com o disco escolhido, as pastas do app e o controle na tela. */
public class GameActivity extends SDLActivity {
    private TouchPad pad;
    private boolean cutout, open;
    private Ui ui;
    private Ui.CartoonButton gear;
    private LinearLayout drawer;
    private SettingsPanel panel;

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
        GameSettings prefs = new GameSettings(this);
        cutout = prefs.get("app.cutout", 1) != 0;
        if (prefs.get("app.sustained", 0) != 0 && getSystemService(PowerManager.class).isSustainedPerformanceModeSupported()) {
            getWindow().setSustainedPerformanceMode(true);
        }
        ui = new Ui(this);
        makePad();
        makeDrawer();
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

    private void makePad() {
        if (pad != null) {
            ((ViewGroup) pad.getParent()).removeView(pad);
            pad = null;
        }
        if (new GameSettings(this).get("app.touch", 1) != 0) {
            pad = new TouchPad(this, false);
            mLayout.addView(pad, new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        if (gear != null) {
            gear.bringToFront();
            drawer.bringToFront();
        }
    }

    // --- a barra lateral: o mesmo painel do Launcher, com o jogo à vista ao lado

    private void makeDrawer() {
        gear = ui.button("≡", 16, this::openDrawer);
        gear.setAlpha(0.55f);
        gear.setFocusable(false);
        RelativeLayout.LayoutParams top = new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        top.addRule(RelativeLayout.CENTER_HORIZONTAL);
        top.topMargin = ui.dp(4);
        mLayout.addView(gear, top);

        drawer = new LinearLayout(this);
        drawer.setOrientation(LinearLayout.VERTICAL);
        drawer.setPadding(ui.dp(10), ui.dp(8), ui.dp(14), ui.dp(8));
        drawer.setBackgroundColor(0xB3140626);
        drawer.setClickable(true);
        LinearLayout bar = new LinearLayout(this);
        bar.addView(ui.button("VOLTAR AO JOGO", 17, this::closeDrawer));
        Ui.CartoonButton quit = ui.button("SAIR", 17, this::askToQuit);
        quit.colours(0xFFFF7A7A, 0xFFB3202E, 0xFFFFFFFF);
        bar.addView(quit);
        drawer.addView(bar);
        String gpu = getIntent().getStringExtra("gpu");
        panel = new SettingsPanel(this, ui, gpu == null ? Gpu.name() : gpu, 112);
        drawer.addView(panel, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        int width = Math.max(ui.dp(400), getResources().getDisplayMetrics().widthPixels / 2);
        RelativeLayout.LayoutParams side = new RelativeLayout.LayoutParams(width, ViewGroup.LayoutParams.MATCH_PARENT);
        side.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        drawer.setVisibility(View.GONE);
        mLayout.addView(drawer, side);
    }

    private void openDrawer() {
        if (open) {
            return;
        }
        open = true;
        if (pad != null) {
            pad.hide();
            pad.setVisibility(View.GONE);
        }
        gear.setVisibility(View.GONE);
        nativePanel(true);
        panel.use(new GameSettings(this, GameActivity::nativeSetting));
        drawer.setVisibility(View.VISIBLE);
        drawer.setTranslationX(drawer.getLayoutParams().width);
        drawer.animate().translationX(0).setDuration(180);
        drawer.requestFocus();
    }

    private void closeDrawer() {
        open = false;
        drawer.animate().translationX(drawer.getLayoutParams().width).setDuration(140)
                .withEndAction(() -> drawer.setVisibility(View.GONE));
        gear.setVisibility(View.VISIBLE);
        // A posição, a opacidade e o tipo dos controles podem ter mudado
        makePad();
        mSurface.requestFocus();
        nativePanel(false);
    }

    private static native void nativeSetting(String name, int value);

    private static native void nativePanel(boolean open);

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
        if (gamepad && open) {
            // Na barra o controle anda pelos botões: A escolhe, B fecha
            if (event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_B) {
                if (event.getAction() == KeyEvent.ACTION_UP) {
                    closeDrawer();
                }
                return true;
            }
            return drawer.dispatchKeyEvent(event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_A
                    ? new KeyEvent(event.getAction(), KeyEvent.KEYCODE_DPAD_CENTER) : event);
        }
        if (gamepad && pad != null) {
            pad.hide();
        }
        if (!gamepad && event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_UP) {
                if (open) {
                    closeDrawer();
                } else {
                    openDrawer();
                }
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
