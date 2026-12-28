package org.twinsanity.beyond;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.view.View;

/** O fundo do Launcher: uma praia tropical ao pôr do sol, com um portal roxo no céu, desenhada aqui (nada do jogo). */
final class Scenery extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private Shader sky, sea, portal, glow;
    private final long start = System.nanoTime();

    Scenery(Context context) {
        super(context);
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldW, int oldH) {
        float horizon = h * 0.68f;
        sky = new LinearGradient(0, 0, 0, horizon, new int[] {0xFF2A1258, 0xFF8A2E86, 0xFFF0605A, 0xFFFFB347},
                new float[] {0, 0.42f, 0.78f, 1}, Shader.TileMode.CLAMP);
        sea = new LinearGradient(0, horizon, 0, h, 0xFF2BA6C4, 0xFF0B3A6B, Shader.TileMode.CLAMP);
        portal = new RadialGradient(w * 0.24f, h * 0.3f, h * 0.42f, new int[] {0xFF14062E, 0xFF5B21A8, 0x99C04BEB, 0},
                new float[] {0, 0.45f, 0.72f, 1}, Shader.TileMode.CLAMP);
        glow = new RadialGradient(w * 0.7f, horizon, h * 0.6f, 0xCCFFE28A, 0x00FFB347, Shader.TileMode.CLAMP);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        int w = getWidth(), h = getHeight();
        float horizon = h * 0.68f, time = (System.nanoTime() - start) / 1e9f;
        fill(canvas, sky, 0, horizon + 1);
        paint.setShader(portal);
        canvas.save();
        canvas.rotate(time * 6, w * 0.24f, h * 0.3f);
        canvas.scale(1.12f, 0.92f, w * 0.24f, h * 0.3f);
        canvas.drawCircle(w * 0.24f, h * 0.3f, h * 0.42f, paint);
        canvas.restore();
        paint.setShader(glow);
        canvas.drawCircle(w * 0.7f, horizon, h * 0.6f, paint);
        paint.setShader(null);
        paint.setColor(0xFFFFF0B8);
        canvas.drawCircle(w * 0.7f, horizon, h * 0.1f, paint);
        rock(canvas, 0xFF5A2A5C, w * 0.42f, horizon, w * 0.13f, h * 0.2f);
        rock(canvas, 0xFF6E3558, w * 0.93f, horizon, w * 0.16f, h * 0.27f);
        fill(canvas, sea, horizon, h);
        paint.setStrokeCap(Paint.Cap.ROUND);
        for (int i = 0; i < 26; i++) {
            float depth = (i * 37 % 26) / 26f, y = horizon + 6 + depth * (h - horizon);
            float x = (i * 131 % 97) / 97f * w + (float) Math.sin(time * 0.8f + i) * 14;
            paint.setColor(i % 3 == 0 ? 0x66FFE9A8 : 0x44FFFFFF);
            paint.setStrokeWidth(2 + depth * 4);
            canvas.drawLine(x, y, x + 30 + depth * 90, y, paint);
        }
        paint.setColor(0xFF2B1636);
        path.reset();
        path.moveTo(0, h);
        path.lineTo(0, h * 0.86f);
        path.quadTo(w * 0.14f, h * 0.8f, w * 0.34f, h);
        path.close();
        canvas.drawPath(path, paint);
        palm(canvas, w * 0.045f, h * 0.88f, h * 0.55f, 0.16f, time);
        palm(canvas, w * 0.12f, h * 0.88f, h * 0.36f, -0.12f, time + 2);
        // Escurece à direita, onde ficam os ajustes
        paint.setShader(new LinearGradient(w * 0.3f, 0, w * 0.5f, 0, 0, 0x66100520, Shader.TileMode.CLAMP));
        canvas.drawRect(w * 0.3f, 0, w, h, paint);
        paint.setShader(null);
        postInvalidateDelayed(40);
    }

    private void fill(Canvas canvas, Shader shader, float top, float bottom) {
        paint.setShader(shader);
        canvas.drawRect(0, top, getWidth(), bottom, paint);
        paint.setShader(null);
    }

    private void rock(Canvas canvas, int colour, float x, float base, float width, float height) {
        paint.setColor(colour);
        path.reset();
        path.moveTo(x - width / 2, base);
        path.lineTo(x - width * 0.36f, base - height * 0.7f);
        path.lineTo(x - width * 0.12f, base - height);
        path.lineTo(x + width * 0.16f, base - height * 0.92f);
        path.lineTo(x + width * 0.34f, base - height * 0.45f);
        path.lineTo(x + width / 2, base);
        path.close();
        canvas.drawPath(path, paint);
    }

    private void palm(Canvas canvas, float x, float base, float height, float lean, float time) {
        float sway = (float) Math.sin(time * 0.9f) * height * 0.02f;
        float topX = x + height * lean + sway, topY = base - height;
        paint.setColor(0xFF2B1636);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(height * 0.05f);
        path.reset();
        path.moveTo(x, base);
        path.quadTo(x + height * lean * 0.2f, base - height * 0.6f, topX, topY);
        canvas.drawPath(path, paint);
        paint.setStyle(Paint.Style.FILL);
        for (int i = 0; i < 7; i++) {
            double angle = Math.PI * (0.06 + i * 0.147) + Math.sin(time + i) * 0.03;
            float reach = height * 0.48f, ex = topX - (float) Math.cos(angle) * reach;
            float ey = topY - (float) Math.sin(angle) * reach * 0.5f + height * 0.12f;
            float mx = (topX + ex) / 2, my = Math.min(topY, ey) - height * 0.1f;
            path.reset();
            path.moveTo(topX, topY);
            path.quadTo(mx, my - height * 0.05f, ex, ey);
            path.quadTo(mx, my + height * 0.07f, topX, topY);
            canvas.drawPath(path, paint);
        }
    }
}
