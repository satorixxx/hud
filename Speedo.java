package speedo;

import android.app.Activity;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.View;
import android.view.ViewGroup;

public class Speedo extends View {
    static native void speedo(float[] data);

    private final float[] sp = new float[6];
    private final android.graphics.RectF busur = new android.graphics.RectF();
    private final Paint cat = new Paint(Paint.ANTI_ALIAS_FLAG);

    Speedo(Context c) { super(c); }

    public static void pasang(final Activity a) {
        System.loadLibrary("speedo");
        a.getWindow().getDecorView().post(new Runnable() {
            public void run() {
                a.addContentView(new Speedo(a), new ViewGroup.LayoutParams(-1, -1));
            }
        });
    }

    private void tulis(Canvas k, String s, float x, float y, float ukuran, int warna) {
        cat.setStyle(Paint.Style.FILL);
        cat.setColor(warna);
        cat.setTextSize(ukuran);
        cat.setTextAlign(Paint.Align.CENTER);
        k.drawText(s, x, y, cat);
    }

    // Panel ramping: gigi di kiri, km/jam di kanan, bar RPM lurus di bawah
    private void gambarSpeedo(Canvas k, float dp) {
        speedo(sp);
        if (sp[0] != 1) return;
        float w = 170 * dp, t = 38 * dp;
        float x = getWidth() / 2f - w / 2, y = getHeight() - t - 6 * dp;
        float rpm = Math.max(0f, Math.min(1f, sp[3]));
        boolean batas = rpm > 0.9f;
        boolean kedip = batas && (System.currentTimeMillis() / 90) % 2 == 0;

        cat.setStyle(Paint.Style.FILL);
        cat.setColor(0x99000000);
        busur.set(x, y, x + w, y + t);
        k.drawRoundRect(busur, 6 * dp, 6 * dp, cat);

        tulis(k, String.valueOf((char) (int) sp[2]), x + 24 * dp, y + 25 * dp, 26 * dp, 0xFF4FE3E8);
        tulis(k, String.valueOf((int) sp[1]), x + 94 * dp, y + 24 * dp, 24 * dp, 0xFFFFFFFF);
        tulis(k, "km/h", x + 140 * dp, y + 24 * dp, 10 * dp, 0xAAFFFFFF);

        cat.setStyle(Paint.Style.FILL);
        float kiri = x + 8 * dp, lebar = (w - 16 * dp) / 32;
        for (int i = 0; i < 32; i++) {
            float f = i / 32f;
            int warna = f > 0.86f ? 0x66FF4540 : 0x33FFFFFF;
            if (f < rpm) warna = batas ? (kedip ? 0xFFFFFFFF : 0xFFFF4540) : 0xFF4FE3E8;
            cat.setColor(warna);
            k.drawRect(kiri + i * lebar, y + t - 9 * dp, kiri + i * lebar + lebar * 0.7f, y + t - 4 * dp, cat);
        }

        if (sp[5] >= 0) {  // kotak ban di kiri
            float bw = 46 * dp, bx = x - 4 * dp - bw;
            float ban = Math.min(1f, sp[5]);
            int warna = ban > 0.5f ? 0xFF6BE37A : ban > 0.25f ? 0xFFFFC929 : 0xFFFF4540;
            cat.setStyle(Paint.Style.FILL);
            cat.setColor(0x99000000);
            busur.set(bx, y, bx + bw, y + t);
            k.drawRoundRect(busur, 6 * dp, 6 * dp, cat);
            tulis(k, "BAN", bx + bw / 2, y + 11 * dp, 8 * dp, 0xAAFFFFFF);
            tulis(k, Math.round(ban * 100) + "%", bx + bw / 2, y + 25 * dp, 14 * dp, warna);
            cat.setColor(0x33FFFFFF);
            k.drawRect(bx + 6 * dp, y + t - 9 * dp, bx + bw - 6 * dp, y + t - 4 * dp, cat);
            cat.setColor(warna);
            k.drawRect(bx + 6 * dp, y + t - 9 * dp, bx + 6 * dp + (bw - 12 * dp) * ban, y + t - 4 * dp, cat);
        }

        if (sp[4] >= 0) {  // kotak turbo, hanya untuk mobil berturbo
            float bx = x + w + 4 * dp, bw = 46 * dp;
            cat.setColor(0x99000000);
            busur.set(bx, y, bx + bw, y + t);
            k.drawRoundRect(busur, 6 * dp, 6 * dp, cat);
            tulis(k, "TURBO", bx + bw / 2, y + 11 * dp, 8 * dp, 0xAAFFFFFF);
            tulis(k, String.format(java.util.Locale.US, "%.1f", sp[4]), bx + bw / 2, y + 25 * dp, 14 * dp, 0xFFFFFFFF);
            float isi = Math.min(1f, sp[4] / 2f);
            cat.setColor(0x33FFFFFF);
            k.drawRect(bx + 6 * dp, y + t - 9 * dp, bx + bw - 6 * dp, y + t - 4 * dp, cat);
            cat.setColor(0xFF4FE3E8);
            k.drawRect(bx + 6 * dp, y + t - 9 * dp, bx + 6 * dp + (bw - 12 * dp) * isi, y + t - 4 * dp, cat);
        }
    }

    @Override
    protected void onDraw(Canvas k) {
        postInvalidateDelayed(33);
        gambarSpeedo(k, getResources().getDisplayMetrics().density);
    }
}
