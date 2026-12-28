package org.twinsanity.beyond;

import android.app.Activity;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.FrameLayout;
import android.widget.LinearLayout;

/** O editor do controle na tela: arrastar cada peça, mudar o tamanho, voltar ao padrão, salvar. */
public class ControlsActivity extends Activity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Ui ui = new Ui(this);
        FrameLayout root = new FrameLayout(this);
        root.addView(new Scenery(this));
        TouchPad pad = new TouchPad(this, true);
        root.addView(pad);
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER);
        bar.addView(ui.button("–", 22, () -> resize(pad, -0.1f)));
        bar.addView(ui.button("+", 22, () -> resize(pad, 0.1f)));
        bar.addView(ui.button("PADRÃO", 18, () -> {
            pad.layout.reset();
            pad.invalidate();
        }));
        bar.addView(ui.button("SALVAR", 18, () -> {
            pad.layout.save();
            finish();
        }));
        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setGravity(Gravity.CENTER);
        column.addView(ui.text("Arraste as peças. Toque numa e use – e + para o tamanho.", 15, false));
        column.addView(bar);
        root.addView(column, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.CENTER));
        setContentView(root);
        Ui.immersive(getWindow());
    }

    private static void resize(TouchPad pad, float by) {
        if (pad.selected >= 0) {
            pad.layout.size[pad.selected] = Math.max(0.6f, Math.min(1.8f, pad.layout.size[pad.selected] + by));
            pad.invalidate();
        }
    }
}
