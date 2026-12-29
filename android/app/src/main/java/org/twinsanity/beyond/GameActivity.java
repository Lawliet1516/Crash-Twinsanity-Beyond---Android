package org.twinsanity.beyond;

import android.app.AlertDialog;
import android.app.Dialog;
import android.graphics.drawable.ColorDrawable;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Gravity;
import android.view.Window;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;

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
    private Ui ui;
    private Ui.CartoonButton gear;
    private Dialog drawer;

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
            copy("beyond.bin", new File(files, "beyond.bin"));
            copy("mergulho/mergulho.bin", new File(files, "mergulho.bin"));
            copy("porto/porto.bin", new File(files, "porto.bin"));
            File menu = new File(files, "menu");
            menu.mkdirs();
            for (String name : getAssets().list("menu")) {
                copy("menu/" + name, new File(menu, name));
            }
            Os.setenv("TWIN_WOOD_MENUS", menu.getAbsolutePath(), true);
            if (java.util.Arrays.asList(getAssets().list("")).contains("voz.wav")) {
                copy("voz.wav", new File(files, "voz.wav"));
            }
            // As texturas do app, no armazenamento interno: a água nova, e o remaster se houver
            File textures = new File(getFilesDir(), "textures");
            File water = new File(textures, "SLES-52568/replacements/water");
            water.mkdirs();
            for (String name : getAssets().list("water")) {
                copy("water/" + name, new File(water, name));
            }
            Os.setenv("TWIN_OWN_TEXTURES", textures.getAbsolutePath(), true);
            Os.setenv("TWIN_WATER", "1", true);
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
        pad = new TouchPad(this, false);
        addContentView(pad, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        gear = ui.button("≡", 18, this::openDrawer);
        gear.setAlpha(0.6f);
        gear.setFocusable(false);
        FrameLayout.LayoutParams top = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        top.topMargin = ui.dp(4);
        addContentView(gear, top);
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

    // --- a barra lateral: o painel do Launcher numa janela própria à direita, que o Android desenha sempre por cima do jogo. Com
    // ela na frente a do jogo perde o foco, e ele se pausa sozinho (e o som), como quando o app vai para trás

    private void openDrawer() {
        if (drawer != null) {
            return;
        }
        pad.hide();
        gear.setAlpha(0);
        LinearLayout side = new LinearLayout(this);
        side.setOrientation(LinearLayout.VERTICAL);
        side.setPadding(ui.dp(10), ui.dp(8), ui.dp(14), ui.dp(8));
        LinearLayout bar = new LinearLayout(this);
        bar.addView(ui.button("VOLTAR AO JOGO", 17, this::closeDrawer));
        Ui.CartoonButton quit = ui.button("SAIR", 17, this::askToQuit);
        quit.colours(0xFFFF7A7A, 0xFFB3202E, 0xFFFFFFFF);
        bar.addView(quit);
        side.addView(bar);
        String gpu = getIntent().getStringExtra("gpu");
        SettingsPanel panel = new SettingsPanel(this, ui, gpu == null ? Gpu.name() : gpu, false);
        panel.use(new GameSettings(this, GameActivity::nativeSetting));
        side.addView(panel, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));

        drawer = new Dialog(this, android.R.style.Theme_DeviceDefault_NoActionBar);
        drawer.setContentView(side);
        drawer.setCanceledOnTouchOutside(true);
        drawer.setOnDismissListener(dialog -> {
            drawer = null;
            gear.setAlpha(0.6f);
            pad.reload();
            fullScreen();
        });
        Window window = drawer.getWindow();
        window.setBackgroundDrawable(new ColorDrawable(0xB3140626));
        window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        window.setGravity(Gravity.END);
        window.setLayout(Math.max(ui.dp(400), mLayout.getWidth() / 2), ViewGroup.LayoutParams.MATCH_PARENT);
        window.setWindowAnimations(android.R.style.Animation_Translucent);
        Ui.immersive(window);
        drawer.show();
    }

    private void closeDrawer() {
        if (drawer != null) {
            drawer.dismiss();
        }
    }

    private static native void nativeSetting(String name, int value);

    private void askToQuit() {
        new AlertDialog.Builder(drawer != null ? drawer.getContext() : this).setTitle("Sair do jogo?").setMessage("O que não foi salvo se perde.")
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
                openDrawer();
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
