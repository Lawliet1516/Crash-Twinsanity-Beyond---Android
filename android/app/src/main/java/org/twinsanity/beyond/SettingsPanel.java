package org.twinsanity.beyond;

import android.app.Activity;
import android.content.Intent;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.ViewGroup;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;

/** Os ajustes por abas: no Launcher e na barra lateral dentro do jogo, onde cada mudança vale na hora. */
final class SettingsPanel extends LinearLayout {
    private static final String[] TABS = {"GRÁFICOS", "DESEMPENHO", "TELA", "CONTROLES", "JOGO", "LOGS", "SOBRE"};
    private static final String[] TOGGLE = {"Não", "Sim"};
    private static final int[] SCALES = {1, 2, 3, 4, 6, 8};

    private final Activity activity;
    private final Ui ui;
    private final String gpu;
    private final boolean tall;
    private final LinearLayout rows;
    private final List<Ui.CartoonButton> tabs = new ArrayList<>();
    private GameSettings settings;
    int tab;

    SettingsPanel(Activity activity, Ui ui, String gpu, boolean tall) {
        super(activity);
        this.activity = activity;
        this.ui = ui;
        this.gpu = gpu;
        this.tall = tall;
        setOrientation(VERTICAL);
        HorizontalScrollView strip = new HorizontalScrollView(activity);
        strip.setHorizontalScrollBarEnabled(false);
        LinearLayout names = new LinearLayout(activity);
        for (int i = 0; i < TABS.length; i++) {
            int index = i;
            Ui.CartoonButton button = ui.button(TABS[i], 15, () -> show(index));
            tabs.add(button);
            names.addView(button);
        }
        strip.addView(names);
        addView(strip);
        ScrollView scroll = new ScrollView(activity);
        GradientDrawable panel = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, new int[] {0xD92A1148, 0xD9180A30});
        panel.setCornerRadius(ui.dp(18));
        panel.setStroke(ui.dp(3), 0xFFFFA62B);
        scroll.setBackground(panel);
        rows = new LinearLayout(activity);
        rows.setOrientation(VERTICAL);
        rows.setPadding(ui.dp(18), ui.dp(10), ui.dp(18), ui.dp(14));
        scroll.addView(rows);
        addView(scroll, new LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
    }

    void use(GameSettings now) {
        settings = now;
        show(tab);
    }

    private int scaleChoice() {
        int scale = settings.get("scale", 2), choice = 0;
        for (int i = 0; i < SCALES.length; i++) {
            choice = SCALES[i] <= scale ? i : choice;
        }
        return choice;
    }

    void show(int index) {
        tab = index;
        for (int i = 0; i < tabs.size(); i++) {
            boolean on = i == index;
            tabs.get(i).colours(on ? 0xFFC77BFF : 0xFF5C3A86, on ? 0xFF7A2BD6 : 0xFF3A2160, on ? 0xFFFFFFFF : 0xFFE3CFFF);
        }
        rows.removeAllViews();
        switch (index) {
            case 0: graphics(); break;
            case 1: performance(); break;
            case 2: screen(); break;
            case 3: controls(); break;
            case 4: game(); break;
            case 5: logs(); break;
            default: about(); break;
        }
    }

    private void graphics() {
        note("Sua GPU: " + gpu + ". Perfil sugerido: " + Gpu.PROFILES[Gpu.profileFor(gpu)] + ".");
        choice("Perfil", "Muda de uma vez os ajustes abaixo e o pulo de quadros.", settings.get("app.profile", 1), Gpu.PROFILES,
                value -> {
                    Gpu.apply(settings, value);
                    show(tab);
                });
        choice("Resolução interna", "O que mais pesa na GPU. 1x é a do PlayStation 2.", scaleChoice(),
                new String[] {"1x", "2x", "3x", "4x", "6x", "8x"}, value -> settings.set("scale", SCALES[value]));
        option("Desenho rápido", "O cenário desenhado com menos processador. Desligue se algo aparecer errado.", "fast_renderer", 1, TOGGLE);
        option("Suavização das bordas", "FXAA é leve, SMAA é melhor, SSAA é muito pesado.", "anti_aliasing", 0,
                new String[] {"Não", "FXAA", "SSAA 2x", "SSAA 4x", "SMAA"});
        option("Texturas inclinadas", "Filtro anisotrópico: o chão ao longe mais nítido.", "anisotropic_filtering", 0,
                new String[] {"Não", "2x", "4x", "8x", "16x"});
        option("Distância de visão", "A curta alivia as fases abertas.", "render_distance", 0,
                new String[] {"Original", "Curta", "Média", "Longa", "Sem limite"});
        option("Cores", "O PS2 mostrava 16 bits com pontinhos.", "dithering", 0, new String[] {"Como no PS2", "Limpas"});
        option("Filtro de TV antiga", "Linhas e curvatura de tubo.", "crt_filter", 0, TOGGLE);
        option("Pacote de texturas", "Usa os pacotes HD do PCSX2 na pasta textures do jogo.", "texture_pack", 1, TOGGLE);
    }

    private void performance() {
        option("Limite de quadros", "Menos quadros esquentam menos. A velocidade do jogo não muda.", "app.limit", 0,
                new String[] {"60", "30", "40", "45"});
        option("Pulo de quadros", "O jogo segue a 60 e parte dos quadros não é desenhada. Automático: só quando atrasa.", "app.skip", 0,
                new String[] {"Não", "Automático", "1 a cada 2", "2 a cada 3", "3 a cada 4"});
        option("Mostrar FPS", "O contador no canto da tela.", "show_fps", 0, TOGGLE);
        option("Sincronia vertical", "Evita a imagem cortada.", "vsync", 1, TOGGLE);
        option("Desempenho estável", "Pede ao aparelho um ritmo que ele aguente sem esquentar (se ele tiver).", "app.sustained", 0, TOGGLE);
        option("Carregamento rápido", "Lê o disco sem esperar como o PS2 esperava.", "fast_loading", 1, TOGGLE);
    }

    private void screen() {
        choice("Tamanho da tela", "Tela cheia mostra mais dos lados, sem esticar.", settings.get("app.shape", GameSettings.SHAPE_SCREEN),
                new String[] {"4:3 original", "16:9", "Tela cheia", "21:9", "Esticada"}, value -> settings.setShape(value));
        option("Área da câmera", "Usa também a parte ao lado do furo da câmera.", "app.cutout", 1, TOGGLE);
        option("Imagem ampliada", "Como a imagem é ajustada à tela.", "texture_filter", 1, new String[] {"Nítida", "Suave"});
        option("Tremor da câmera", null, "camera_shake", 1, TOGGLE);
    }

    private void controls() {
        String pads = pads();
        note(pads.isEmpty() ? "Nenhum controle físico conectado. Pareie nas configurações de Bluetooth do Android: o jogo o reconhece "
                + "mesmo já aberto." : "Conectado: " + pads + ". O controle na tela some quando você usa o físico.");
        action("Posição e tamanho", "Arraste cada peça para onde preferir.", "EDITAR",
                () -> activity.startActivity(new Intent(activity, ControlsActivity.class)));
        option("Controle na tela", null, "app.touch", 1, new String[] {"Nunca", "Mostrar"});
        option("Opacidade", null, "app.opacity", 3, new String[] {"25%", "40%", "55%", "70%", "85%", "100%"});
        option("Analógico", "O que segue o dedo aparece onde você tocar.", "app.floating", 1, new String[] {"Fixo", "Segue o dedo"});
        option("Câmera", null, "app.camera", 0, new String[] {"Analógico e arrastar", "Só o analógico", "Só arrastar"});
        option("Vibrar ao tocar", null, "app.haptic", 1, TOGGLE);
        option("Vibração do controle", null, "vibration", 1, TOGGLE);
        numbers("Velocidade da câmera", "camera_speed", 5);
        option("Inverter câmera na horizontal", null, "invert_camera_x", 0, TOGGLE);
        option("Inverter câmera na vertical", null, "invert_camera_y", 0, TOGGLE);
        numbers("Zona morta do analógico", "stick_dead_zone", 0);
        option("Câmera automática", "Vira sozinha para trás do Crash.", "auto_camera", 0, new String[] {"Não", "Sim", "Assistida"});
    }

    private void game() {
        if (settings.live()) {
            note("Alguns ajustes desta aba só valem na próxima vez que o jogo abrir.");
        }
        String[] languages = {"Do sistema", "Inglês", "Francês", "Alemão", "Italiano", "Espanhol"};
        option("Menus de madeira", "Placas animadas com as letras do logo no lugar das rodelas azuis.", "wood_menus", 1, TOGGLE);
        option("Caverna e mergulho (teste)", "Uma caverna num canto da ilha, com a fase submersa no fundo. Vale na próxima vez que abrir.", "app.dive", 1, TOGGLE);
        option("Moinho com espólios", "O moinho num canto da praia do píer, com caixas, frutas e vida. Vale na próxima vez que abrir.", "app.porto", 1, TOGGLE);
        option("BEYOND no título", "O nome novo flutuando junto do logo. Vale na próxima vez que abrir.", "app.beyond", 1, TOGGLE);
        option("Voz no título", "A voz do Cortex quando o logo entra na tela. Vale na próxima vez que abrir.", "app.voice", 1, TOGGLE);
        option("Idioma dos textos", null, "language", 0, languages);
        option("Idioma das vozes", null, "speech_language", 0, new String[] {"Como os textos", "Inglês", "Francês", "Alemão", "Italiano",
                "Espanhol"});
        numbers("Música", "music_volume", 10);
        numbers("Efeitos", "effects_volume", 10);
        numbers("Vozes", "voice_volume", 10);
        option("Pular cenas", "Segure um botão durante a cena.", "skip_cutscenes", 0, TOGGLE);
        option("Correções", "Corrige defeitos do jogo original: chefes, colisão, gancho da Nina e outros. Vale na próxima fase.", "retail_fixes", 1, TOGGLE);
        option("Menus melhorados", "Continuar no menu principal e mais opções na pausa.", "improved_menus", 0, TOGGLE);
        option("Reiniciar do ponto salvo", "Mais uma opção na pausa.", "restart_checkpoint", 0, TOGGLE);
        option("Sombra no ar", "Ajuda a acertar os pulos.", "drop_shadow", 0, new String[] {"Não", "Sombra", "Sombra e anel"});
        option("Pulo duplo", null, "double_jump", 0, new String[] {"Original", "Mais tarde", "Em qualquer queda"});
        option("Vidas infinitas", null, "infinite_lives", 0, TOGGLE);
        option("Aku Aku mais forte", null, "strong_mask", 0, TOGGLE);
        option("Escolha de fases", "Usa saves separados dos seus.", "level_select", 0, TOGGLE);
        option("Cronômetro", null, "speedrun_timer", 0, TOGGLE);
    }

    private void logs() {
        if (Logs.crashed(activity)) {
            note("A última partida terminou com um erro. Salve o log e mande para quem cuida do porte.");
        }
        option("Log detalhado", "Anota mais coisas. Ligue antes de repetir um problema.", "detailed_log", 0, TOGGLE);
        action("Salvar os logs", "Um .zip na pasta Download, com o log, os ajustes e os dados do aparelho.", "BAIXAR", () -> saveLogs(false));
        action("Compartilhar", "Salva e abre a lista de aplicativos.", "ENVIAR", () -> saveLogs(true));
        action("Apagar os logs", null, "APAGAR", () -> {
            Logs.clear(activity);
            show(tab);
        });
        note(Logs.device(activity, gpu).trim());
        String last = Logs.last(activity);
        TextView text = ui.text(last.isEmpty() ? "Ainda não há log." : last.substring(Math.max(0, last.length() - 6000)), 10, false);
        text.setTypeface(android.graphics.Typeface.MONOSPACE);
        rows.addView(text);
    }

    private void about() {
        rows.addView(ui.text("CRASH TWINSANITY BEYOND", 22, true));
        note("Crash Twinsanity do PlayStation 2 rodando nativo no Android, sem emulador, com os dados do seu próprio disco.");
        note("Descompilação: Smartkin\nPorte para Mac: HAB3X\nPorte para Windows e Linux: GioPixelGH\nPorte para Android: Lawliet1516");
        note("Bibliotecas: SDL 3, FFmpeg (LGPL 2.1), glslang, SMAA. Letras: Luckiest Guy e Fredoka.");
        note("Projeto de fã, sem vínculo com a Activision nem com a Sony. Nenhum arquivo do jogo vem com o app.");
    }

    // --- as linhas

    private interface Change {
        void to(int value);
    }

    private LinearLayout row(String name, String description) {
        LinearLayout row = new LinearLayout(activity);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, ui.dp(5), 0, ui.dp(5));
        LinearLayout words = new LinearLayout(activity);
        words.setOrientation(LinearLayout.VERTICAL);
        words.addView(ui.text(name, 17, false));
        if (description != null) {
            TextView small = ui.text(description, 12, false);
            small.setTextColor(0xFFCDB4E8);
            words.addView(small);
        }
        row.addView(words, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        rows.addView(row);
        return row;
    }

    private void choice(String name, String description, int value, String[] values, Change change) {
        LinearLayout row = row(name, description);
        int[] now = {Math.max(0, Math.min(values.length - 1, value))};
        TextView shown = ui.text(values[now[0]], 16, true);
        shown.setGravity(Gravity.CENTER);
        Runnable[] step = new Runnable[2];
        for (int side = 0; side < 2; side++) {
            int by = side == 0 ? values.length - 1 : 1;
            step[side] = () -> {
                now[0] = (now[0] + by) % values.length;
                shown.setText(values[now[0]]);
                change.to(now[0]);
            };
        }
        row.addView(ui.button("‹", 18, step[0]));
        row.addView(shown, new LinearLayout.LayoutParams(ui.dp(tall ? 104 : 112), ViewGroup.LayoutParams.WRAP_CONTENT));
        row.addView(ui.button("›", 18, step[1]));
    }

    private void option(String name, String description, String key, int otherwise, String[] values) {
        choice(name, description, settings.get(key, otherwise), values, value -> settings.set(key, value));
    }

    private void numbers(String name, String key, int otherwise) {
        String[] values = new String[11];
        for (int i = 0; i < values.length; i++) {
            values[i] = Integer.toString(i);
        }
        option(name, null, key, otherwise, values);
    }

    private void action(String name, String description, String label, Runnable run) {
        row(name, description).addView(ui.button(label, 15, run));
    }

    private void note(String text) {
        TextView view = ui.text(text, 14, false);
        view.setTextColor(0xFFFFE7B0);
        view.setPadding(0, ui.dp(5), 0, ui.dp(7));
        rows.addView(view);
    }

    private static String pads() {
        StringBuilder names = new StringBuilder();
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device != null && !device.isVirtual()
                    && (device.getSources() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                    && (device.getSources() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) {
                names.append(names.length() == 0 ? "" : ", ").append(device.getName());
            }
        }
        return names.toString();
    }

    private void saveLogs(boolean share) {
        new Thread(() -> {
            String message;
            Uri uri = null;
            try {
                uri = Logs.save(activity, gpu);
                message = "Log salvo na pasta Download";
            } catch (IOException e) {
                message = "Não deu para salvar: " + e.getMessage();
            }
            String said = message;
            Uri saved = uri;
            activity.runOnUiThread(() -> {
                Toast.makeText(activity, said, Toast.LENGTH_LONG).show();
                if (share && saved != null) {
                    activity.startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("application/zip")
                            .putExtra(Intent.EXTRA_STREAM, saved).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), "Enviar o log"));
                }
            });
        }).start();
    }
}
