package org.twinsanity.beyond;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/** O Launcher: o disco, os ajustes por abas, os logs, e o botão de jogar. */
public class LauncherActivity extends Activity {
    private Ui ui;
    private GameSettings settings;
    private String gpu;
    private SettingsPanel panel;
    private TextView disc;
    private Ui.CartoonButton play;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        // Só na versão de teste: abre o jogo direto, com variáveis (am start -n .../.LauncherActivity --es iso ... --es env "A=1;B=2")
        boolean debug = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String test = getIntent().getStringExtra("iso");
        if (debug && test != null) {
            startActivity(new Intent(this, GameActivity.class).putExtra("iso", test)
                    .putExtra("env", getIntent().getStringExtra("env")));
            finish();
            return;
        }
        ui = new Ui(this);
        gpu = Gpu.name();
        build();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (ui == null) {
            return;
        }
        // O menu dentro do jogo pode ter mudado os ajustes
        settings = new GameSettings(this);
        if (!settings.configured()) {
            Gpu.apply(settings, Gpu.profileFor(gpu));
            settings.setShape(GameSettings.SHAPE_SCREEN);
            settings.setConfigured();
        }
        findDisc();
        panel.use(settings);
    }

    @Override
    public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) {
            Ui.immersive(getWindow());
        }
    }

    // --- a tela

    private void build() {
        FrameLayout root = new FrameLayout(this);
        root.addView(new Scenery(this));
        LinearLayout columns = new LinearLayout(this);
        columns.setPadding(ui.dp(28), ui.dp(12), ui.dp(28), ui.dp(12));
        root.addView(columns);

        LinearLayout left = new LinearLayout(this);
        left.setOrientation(LinearLayout.VERTICAL);
        left.setGravity(Gravity.CENTER);
        ImageView logo = new ImageView(this);
        logo.setImageResource(R.drawable.logo);
        logo.setAdjustViewBounds(true);
        left.addView(logo, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        play = ui.button("JOGAR", 34, this::play);
        play.colours(0xFFFFE04A, 0xFFFF7A1A, 0xFFFFFFFF);
        left.addView(play);
        disc = ui.text("", 13, false);
        disc.setGravity(Gravity.CENTER);
        left.addView(disc);
        left.addView(ui.button("TROCAR DISCO", 13, this::chooseDisc));
        columns.addView(left, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.36f));

        panel = new SettingsPanel(this, ui, gpu, 140);
        panel.setPadding(ui.dp(18), 0, 0, 0);
        columns.addView(panel, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.64f));
        setContentView(root);
    }

    // --- o disco

    private boolean allowed() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) == 0;
    }

    private void findDisc() {
        if (!allowed()) {
            play.setLabel("PERMITIR");
            disc.setText("Permita o acesso aos arquivos para ler o seu disco.");
            return;
        }
        play.setLabel("JOGAR");
        String iso = settings.iso();
        if (iso == null || !new File(iso).canRead()) {
            List<File> found = discs();
            iso = found.isEmpty() ? null : found.get(0).getAbsolutePath();
            settings.setIso(iso);
        }
        disc.setText(iso == null ? "Ponha o .iso do seu disco PAL (SLES-52568) na pasta Download." : new File(iso).getName());
    }

    private List<File> discs() {
        List<File> found = new ArrayList<>();
        find(Environment.getExternalStorageDirectory(), 0, found);
        File own = getExternalFilesDir(null);
        if (own != null) {
            find(own, 0, found);
        }
        return found;
    }

    private static void find(File folder, int depth, List<File> found) {
        File[] files = folder.listFiles();
        if (files == null) {
            return;
        }
        for (File file : files) {
            String name = file.getName().toLowerCase();
            if (file.isDirectory()) {
                if (depth < 2 && !name.equals("android") && !name.startsWith(".")) {
                    find(file, depth + 1, found);
                }
            } else if ((name.endsWith(".iso") || name.endsWith(".bin") || name.endsWith(".img"))
                    && (name.contains("twins") || name.contains("sles") || name.contains("slus_209"))) {
                found.add(file);
            }
        }
    }

    private void chooseDisc() {
        if (!allowed()) {
            ask();
            return;
        }
        List<File> found = discs();
        String[] names = new String[found.size()];
        for (int i = 0; i < names.length; i++) {
            names[i] = found.get(i).getName();
        }
        new AlertDialog.Builder(this).setTitle(names.length == 0 ? "Nenhum disco encontrado" : "Escolha o disco")
                .setItems(names, (dialog, which) -> {
                    settings.setIso(found.get(which).getAbsolutePath());
                    findDisc();
                }).setNegativeButton("Voltar", null).show();
    }

    private void ask() {
        if (Build.VERSION.SDK_INT >= 30) {
            startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
        } else {
            requestPermissions(new String[] {android.Manifest.permission.READ_EXTERNAL_STORAGE,
                    android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, 1);
        }
    }

    private void play() {
        if (!allowed()) {
            ask();
            return;
        }
        if (settings.iso() == null) {
            chooseDisc();
            return;
        }
        settings.save();
        startActivity(new Intent(this, GameActivity.class).putExtra("iso", settings.iso()).putExtra("env", settings.environment())
                .putExtra("gpu", gpu));
    }

}
