package org.twinsanity.beyond;

import android.app.Activity;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.TextView;

/** As peças do visual: letras do jogo com contorno, botões gordos laranja, textos. */
final class Ui {
    final Typeface title, body;
    private final Context context;

    Ui(Activity context) {
        this.context = context;
        title = Typeface.createFromAsset(context.getAssets(), "fonts/LuckiestGuy-Regular.ttf");
        body = Typeface.createFromAsset(context.getAssets(), "fonts/Fredoka-SemiBold.ttf");
    }

    int dp(float value) {
        return Math.round(value * context.getResources().getDisplayMetrics().density);
    }

    static void immersive(Window window) {
        window.getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    TextView text(String value, float size, boolean heading) {
        TextView view = new TextView(context);
        view.setText(value);
        view.setTextSize(size);
        view.setTypeface(heading ? title : body);
        view.setTextColor(heading ? 0xFFFFD23C : 0xFFFFF4DC);
        view.setShadowLayer(dp(2), 0, dp(1.5f), 0xCC1A0830);
        return view;
    }

    CartoonButton button(String label, float size, Runnable action) {
        CartoonButton button = new CartoonButton(context, label, dp(size), title);
        button.setOnClickListener(v -> action.run());
        LinearLayout.LayoutParams place = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        place.setMargins(dp(4), dp(4), dp(4), dp(4));
        place.gravity = Gravity.CENTER;
        button.setLayoutParams(place);
        return button;
    }

    /** Um botão com volume: a base escura, a face em degradê, a letra com contorno; afunda ao apertar, brilha com o foco. */
    static final class CartoonButton extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF box = new RectF();
        private final float size;
        private String label;
        int top = 0xFFFFC02E, bottom = 0xFFF2641E, ink = 0xFFFFFFFF;

        CartoonButton(Context context, String label, float size, Typeface font) {
            super(context);
            this.label = label;
            this.size = size;
            paint.setTypeface(font);
            paint.setTextAlign(Paint.Align.CENTER);
            setFocusable(true);
            setClickable(true);
            setContentDescription(label);
        }

        void setLabel(String value) {
            label = value;
            setContentDescription(value);
            requestLayout();
            invalidate();
        }

        void colours(int top, int bottom, int ink) {
            this.top = top;
            this.bottom = bottom;
            this.ink = ink;
            invalidate();
        }

        @Override
        protected void onMeasure(int width, int height) {
            paint.setTextSize(size);
            setMeasuredDimension(resolveSize(Math.round(paint.measureText(label) + size * 1.6f), width),
                    resolveSize(Math.round(size * 2.1f), height));
        }

        @Override
        protected void drawableStateChanged() {
            super.drawableStateChanged();
            invalidate();
        }

        @Override
        protected void onDraw(Canvas canvas) {
            float depth = size * 0.16f, down = isPressed() ? depth * 0.8f : 0, round = size * 0.55f, edge = size * 0.08f;
            box.set(edge, depth + edge, getWidth() - edge, getHeight() - edge);
            paint.setColor(isFocused() ? 0xFFFFFFFF : 0xFF3A1140);
            canvas.drawRoundRect(box, round, round, paint);
            box.set(edge * 2, edge + down, getWidth() - edge * 2, getHeight() - depth - edge * 2 + down);
            paint.setShader(new LinearGradient(0, box.top, 0, box.bottom, top, bottom, Shader.TileMode.CLAMP));
            canvas.drawRoundRect(box, round, round, paint);
            paint.setShader(null);
            paint.setTextSize(size);
            float y = box.centerY() + size * 0.36f;
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(size * 0.16f);
            paint.setStrokeJoin(Paint.Join.ROUND);
            paint.setColor(0xFF3A1140);
            canvas.drawText(label, getWidth() / 2f, y, paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(ink);
            canvas.drawText(label, getWidth() / 2f, y, paint);
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            boolean used = super.onTouchEvent(event);
            invalidate();
            return used;
        }
    }
}
