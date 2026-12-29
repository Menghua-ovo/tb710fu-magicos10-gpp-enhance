package com.tb710.gppbridge;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;

/**
 * Native left-docked "帧画" (Frame & Visual) page embedded directly inside Honor GameAssistant's
 * own sidebar ViewPager (replacing WelfareView). ZERO screen dimming, ZERO center occlusion!
 * Right ~72% of the game screen stays 100% live and unobstructed for real-time HDR comparison.
 */
public final class FrameVisualPageBuilder {
    public static final String ROOT_TAG = "TB710_NATIVE_FRAME_VISUAL_PAGE";

    public interface BridgeHost {
        String getActiveGamePkg(Context ctx);
        String read(Context ctx, String key, String defVal);
        void write(Context ctx, String key, String value, String pkgName);
        void toast(Context ctx, String msg);
    }

    // Pro GameVisual/HDR v1.1.4 calibrated preset table: {vib, shad, cont, temp, hiso, clar}
    private static final String[] PRESET_NAMES = {
        "默认原画", "自然 HDR", "鲜艳通透", "暗区夜视 FPS", "电影青橙 HDR", "暖纸护眼"
    };
    private static final int[][] PRESET_DEFAULTS = {
        {   0,  0,   0,   0,  0,  0 }, // 0: 默认原画
        {  16, 12,  14,   0, 16, 18 }, // 1: 自然 HDR
        {  28, 10,  18,  -4, 12, 26 }, // 2: 鲜艳通透
        {  10, 48,  10,   0, 18, 28 }, // 3: 暗区夜视 FPS
        {  18,  8,  20, -10, 18, 16 }, // 4: 电影青橙 HDR
        {  -8,  6,  -6,  24, 38,  0 }  // 5: 暖纸护眼
    };

    private static final String[][] FRC_OPTS = {
        { "1", "关" }, { "2", "2×" }, { "3", "3×" }, { "4", "4×" }
    };
    private static final String[][] RES_OPTS = {
        { "native", "原生" }, { "2240x1400", "2.2K" }, { "2560x1600", "2.5K" }, { "3200x2000", "3.2K" }
    };
    private static final String[][] SGSR_OPTS = {
        { "0", "关" }, { "1", "均衡" }, { "2", "锐利" }, { "3", "分屏" }
    };

    private static final String[] SLIDER_LABELS = {
        "鲜艳度", "暗部提亮", "动态对比", "色温冷暖", "高光柔化", "局部清晰"
    };
    private static final int[] SLIDER_MIN = { -50,   0, -30, -50,   0,   0 };
    private static final int[] SLIDER_MAX = { 100, 100,  60,  50, 100, 100 };

    // Honor GameAssistant native palette: Charcoal-gray surface + Vibrant Orange accent + White text
    private static final int COL_CARD_BG       = 0xD9242426; // 深灰黑卡片底（与荣耀 #191919/#212121 侧边栏融为一体）
    private static final int COL_CARD_STROKE   = 0x1FFFFFFF; // 1dp 极细白灰描边
    private static final int COL_PILL_BG       = 0xFF333338; // 未选中灰黑药丸底
    private static final int COL_PILL_STROKE   = 0x1AFFFFFF; // 未选中微描边
    private static final int COL_ORANGE_FILL   = 0xFFFA782D; // 荣耀原厂活力橙标签底
    private static final int COL_ORANGE_STROKE = 0xFFFF9E52; // 亮橙高光边框
    private static final int COL_ORANGE_TEXT   = 0xFFFF8C38; // 亮橙数值/图标高亮
    private static final int COL_TEXT_WHITE    = 0xFFFFFFFF; // 纯白主字
    private static final int COL_TEXT_SUB      = 0xB8FFFFFF; // 柔和浅白副字

    public static Bitmap createFrameTabIcon(Context ctx, boolean selected) {
        int size = dp(ctx, 24);
        Bitmap bmp = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(bmp);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        int color = selected ? COL_ORANGE_TEXT : 0xB8FFFFFF;
        p.setColor(color);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(dp(ctx, 2));
        float pad = dp(ctx, 3);
        float rad = dp(ctx, 5);
        c.drawRoundRect(new RectF(pad, pad, size - pad, size - pad), rad, rad, p);

        // 4-point sparkle star in center (matching ChronoEngine "帧画" aesthetic)
        p.setStyle(Paint.Style.FILL);
        float cx = size * 0.5f;
        float cy = size * 0.5f;
        float rOut = size * 0.24f;
        float rIn = size * 0.08f;
        Path star = new Path();
        star.moveTo(cx, cy - rOut);
        star.quadTo(cx + rIn * 0.4f, cy - rIn * 0.4f, cx + rOut, cy);
        star.quadTo(cx + rIn * 0.4f, cy + rIn * 0.4f, cx, cy + rOut);
        star.quadTo(cx - rIn * 0.4f, cy + rIn * 0.4f, cx - rOut, cy);
        star.quadTo(cx - rIn * 0.4f, cy - rIn * 0.4f, cx, cy - rOut);
        star.close();
        c.drawPath(star, p);
        return bmp;
    }

    public static View build(final Context ctx, final BridgeHost host) {
        final ScrollView scroll = new ScrollView(ctx);
        scroll.setTag(ROOT_TAG);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.setFillViewport(true);
        scroll.setLayoutParams(new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        final LinearLayout root = new LinearLayout(ctx);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(ctx, 8), dp(ctx, 6), dp(ctx, 8), dp(ctx, 14));
        scroll.addView(root, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        final boolean[] showSliders = new boolean[] { false };
        final Runnable[] renderRef = new Runnable[1];

        renderRef[0] = new Runnable() {
            @Override
            public void run() {
                root.removeAllViews();
                final String pkg = host.getActiveGamePkg(ctx);
                final boolean hasPkg = (pkg != null && !pkg.isEmpty());
                final String effPkg = hasPkg ? pkg : "__global__";

                // Top header bar
                LinearLayout header = new LinearLayout(ctx);
                header.setOrientation(LinearLayout.HORIZONTAL);
                header.setGravity(Gravity.CENTER_VERTICAL);
                header.setPadding(dp(ctx, 4), dp(ctx, 2), dp(ctx, 4), dp(ctx, 8));

                TextView tvBrand = new TextView(ctx);
                tvBrand.setText("✦ TB710 帧画引擎");
                tvBrand.setTextColor(COL_TEXT_WHITE);
                tvBrand.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
                tvBrand.setTypeface(Typeface.DEFAULT_BOLD);
                tvBrand.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

                TextView tvTag = new TextView(ctx);
                tvTag.setText(hasPkg ? "实时生效" : "待进游戏");
                tvTag.setTextColor(COL_TEXT_WHITE);
                tvTag.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f);
                tvTag.setTypeface(Typeface.DEFAULT_BOLD);
                tvTag.setPadding(dp(ctx, 7), dp(ctx, 2), dp(ctx, 7), dp(ctx, 2));
                tvTag.setBackground(roundRect(
                        hasPkg ? COL_ORANGE_FILL : COL_PILL_BG,
                        hasPkg ? COL_ORANGE_STROKE : COL_PILL_STROKE,
                        dp(ctx, 1), dp(ctx, 10)));
                header.addView(tvBrand);
                header.addView(tvTag);
                root.addView(header);

                // ================= CARD 1: 超帧与超分 =================
                LinearLayout card1 = makeCard(ctx);
                card1.addView(makeCardHeader(ctx, "超帧与超分", "零游戏注入", null));

                // 1.1 超帧倍率
                String curFrc = host.read(ctx, "frc." + effPkg, "1");
                String curMult = host.read(ctx, "mult." + effPkg, "2");
                if ("0".equals(curFrc)) curMult = "1";
                else if ("0".equals(curMult) || curMult.isEmpty()) curMult = "2";

                card1.addView(makeSubLabel(ctx, "高通 G-FRC 超帧（1 秒热切）"));
                card1.addView(makePillRow(ctx, FRC_OPTS, curMult, new PillClick() {
                    @Override
                    public void onSelect(String val) {
                        if ("1".equals(val)) {
                            host.write(ctx, "frc." + effPkg, "0", effPkg);
                            host.write(ctx, "mult." + effPkg, "1", effPkg);
                        } else {
                            host.write(ctx, "frc." + effPkg, "1", effPkg);
                            host.write(ctx, "mult." + effPkg, val, effPkg);
                        }
                        renderRef[0].run();
                    }
                }));

                // 1.2 超分分辨率
                String curRes = host.read(ctx, "res." + effPkg, "2560x1600");
                if ("0".equals(curRes) || curRes.isEmpty()) curRes = "2560x1600";
                card1.addView(makeSubLabel(ctx, "目标分辨率（重进游戏生效）"));
                card1.addView(makePillRow(ctx, RES_OPTS, curRes, new PillClick() {
                    @Override
                    public void onSelect(String val) {
                        host.write(ctx, "res." + effPkg, val, effPkg);
                        host.write(ctx, "sr." + effPkg, "1", effPkg);
                        host.toast(ctx, "分辨率已设为 " + val + "（重进游戏生效）");
                        renderRef[0].run();
                    }
                }));

                // 1.3 SGSR 超分锐化
                String curSr = host.read(ctx, "sr." + effPkg, "1");
                String curSgsr = host.read(ctx, "sgsr." + effPkg, "2");
                if ("0".equals(curSr)) curSgsr = "0";
                else if ("-1".equals(curSgsr) || curSgsr.isEmpty()) curSgsr = "2";
                card1.addView(makeSubLabel(ctx, "SGSR 超分锐化（1 秒热切）"));
                card1.addView(makePillRow(ctx, SGSR_OPTS, curSgsr, new PillClick() {
                    @Override
                    public void onSelect(String val) {
                        host.write(ctx, "sgsr." + effPkg, val, effPkg);
                        host.write(ctx, "sr." + effPkg, "0".equals(val) ? "0" : "1", effPkg);
                        renderRef[0].run();
                    }
                }));
                root.addView(card1);

                // ================= CARD 2: 游戏视效 HDR =================
                final int curHdr = parseIntSafe(host.read(ctx, "hdr." + effPkg, "0"), 0);
                final int[] curParams = parseParamsOrDefault(
                        host.read(ctx, "hdr_params." + effPkg, ""), curHdr);
                final boolean curSplit = (curParams[6] != 0);

                LinearLayout card2 = makeCard(ctx);
                card2.addView(makeCardHeader(ctx, "游戏视效",
                        showSliders[0] ? "收起微调 ▴" : "参数微调 ▾",
                        new View.OnClickListener() {
                            @Override
                            public void onClick(View v) {
                                showSliders[0] = !showSliders[0];
                                renderRef[0].run();
                            }
                        }));

                // 2-column × 3-row ChronoEngine-style preset grid
                for (int r = 0; r < 3; r++) {
                    LinearLayout row = new LinearLayout(ctx);
                    row.setOrientation(LinearLayout.HORIZONTAL);
                    LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                    rlp.bottomMargin = dp(ctx, 6);
                    row.setLayoutParams(rlp);

                    for (int c = 0; c < 2; c++) {
                        final int pid = r * 2 + c;
                        boolean active = (curHdr == pid);
                        TextView pill = makePill(ctx, PRESET_NAMES[pid], active, 11.5f);
                        LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(
                                0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
                        if (c == 1) plp.leftMargin = dp(ctx, 6);
                        pill.setLayoutParams(plp);
                        pill.setOnClickListener(new View.OnClickListener() {
                            @Override
                            public void onClick(View v) {
                                int[] def = PRESET_DEFAULTS[pid];
                                int sp = (pid == 0) ? 0 : (curSplit ? 1 : 0);
                                host.write(ctx, "hdr." + effPkg, String.valueOf(pid), effPkg);
                                host.write(ctx, "hdr_params." + effPkg, formatParams(def, sp), effPkg);
                                renderRef[0].run();
                            }
                        });
                        row.addView(pill);
                    }
                    card2.addView(row);
                }

                // Universal 50/50 Split-Screen toggle pill
                TextView splitBtn = makePill(ctx,
                        curSplit ? "✓ 左右 50/50 分屏对比已开启（左原画 / 右视效）" : "开启左右 50/50 实时分屏对比",
                        curSplit, 11f);
                LinearLayout.LayoutParams splp = new LinearLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                splp.topMargin = dp(ctx, 2);
                splitBtn.setLayoutParams(splp);
                splitBtn.setOnClickListener(new View.OnClickListener() {
                    @Override
                    public void onClick(View v) {
                        int targetHdr = (curHdr == 0) ? 1 : curHdr;
                        int[] base = (curHdr == 0) ? PRESET_DEFAULTS[1] : curParams;
                        int nextSplit = curSplit ? 0 : 1;
                        host.write(ctx, "hdr." + effPkg, String.valueOf(targetHdr), effPkg);
                        host.write(ctx, "hdr_params." + effPkg, formatParams(base, nextSplit), effPkg);
                        renderRef[0].run();
                    }
                });
                card2.addView(splitBtn);

                // Expandable 6-slider live fine-tuner
                if (showSliders[0]) {
                    LinearLayout sliderWrap = new LinearLayout(ctx);
                    sliderWrap.setOrientation(LinearLayout.VERTICAL);
                    LinearLayout.LayoutParams swlp = new LinearLayout.LayoutParams(
                            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                    swlp.topMargin = dp(ctx, 8);
                    sliderWrap.setLayoutParams(swlp);

                    final int[] liveVals = new int[] {
                        curParams[0], curParams[1], curParams[2],
                        curParams[3], curParams[4], curParams[5], curParams[6]
                    };

                    for (int i = 0; i < 6; i++) {
                        final int idx = i;
                        final int minV = SLIDER_MIN[i];
                        final int maxV = SLIDER_MAX[i];

                        LinearLayout sRow = new LinearLayout(ctx);
                        sRow.setOrientation(LinearLayout.VERTICAL);
                        LinearLayout.LayoutParams srlp = new LinearLayout.LayoutParams(
                                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                        srlp.bottomMargin = dp(ctx, 4);
                        sRow.setLayoutParams(srlp);

                        LinearLayout lblRow = new LinearLayout(ctx);
                        lblRow.setOrientation(LinearLayout.HORIZONTAL);
                        TextView tvName = new TextView(ctx);
                        tvName.setText(SLIDER_LABELS[i]);
                        tvName.setTextColor(COL_TEXT_WHITE);
                        tvName.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
                        tvName.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

                        final TextView tvVal = new TextView(ctx);
                        tvVal.setText(String.valueOf(liveVals[idx]));
                        tvVal.setTextColor(COL_ORANGE_TEXT);
                        tvVal.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
                        tvVal.setTypeface(Typeface.DEFAULT_BOLD);
                        lblRow.addView(tvName);
                        lblRow.addView(tvVal);
                        sRow.addView(lblRow);

                        SeekBar sb = new SeekBar(ctx);
                        sb.setMax(maxV - minV);
                        sb.setProgress(Math.max(0, Math.min(maxV - minV, liveVals[idx] - minV)));
                        sb.setProgressTintList(ColorStateList.valueOf(COL_ORANGE_FILL));
                        sb.setThumbTintList(ColorStateList.valueOf(COL_ORANGE_FILL));
                        sb.setProgressBackgroundTintList(ColorStateList.valueOf(0x4DFFFFFF));
                        sb.setOnTouchListener(new View.OnTouchListener() {
                            @Override
                            public boolean onTouch(View v, MotionEvent event) {
                                if (v.getParent() != null) {
                                    v.getParent().requestDisallowInterceptTouchEvent(true);
                                }
                                return false;
                            }
                        });
                        final long[] lastWriteMs = new long[] { 0L };
                        sb.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                            @Override
                            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                                if (!fromUser) return;
                                int v = minV + progress;
                                liveVals[idx] = v;
                                tvVal.setText(String.valueOf(v));
                                long now = System.currentTimeMillis();
                                if (now - lastWriteMs[0] >= 250L) {
                                    lastWriteMs[0] = now;
                                    int h = (curHdr == 0) ? 6 : curHdr;
                                    host.write(ctx, "hdr." + effPkg, String.valueOf(h), effPkg);
                                    host.write(ctx, "hdr_params." + effPkg, formatParams(liveVals, liveVals[6]), effPkg);
                                }
                            }
                            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
                            @Override
                            public void onStopTrackingTouch(SeekBar seekBar) {
                                int h = (curHdr == 0) ? 6 : curHdr;
                                host.write(ctx, "hdr." + effPkg, String.valueOf(h), effPkg);
                                host.write(ctx, "hdr_params." + effPkg, formatParams(liveVals, liveVals[6]), effPkg);
                            }
                        });
                        sRow.addView(sb);
                        sliderWrap.addView(sRow);
                    }

                    TextView resetBtn = makePill(ctx, "恢复当前预设默认参数", false, 11f);
                    resetBtn.setOnClickListener(new View.OnClickListener() {
                        @Override
                        public void onClick(View v) {
                            int p = (curHdr >= 0 && curHdr <= 5) ? curHdr : 1;
                            host.write(ctx, "hdr." + effPkg, String.valueOf(p), effPkg);
                            host.write(ctx, "hdr_params." + effPkg, formatParams(PRESET_DEFAULTS[p], liveVals[6]), effPkg);
                            renderRef[0].run();
                        }
                    });
                    sliderWrap.addView(resetBtn);
                    card2.addView(sliderWrap);
                }

                root.addView(card2);
            }
        };

        // Store refresh callback in tag for onVisibilityChanged / re-attach sync
        scroll.setTag(0x710B0001, renderRef[0]);
        renderRef[0].run();
        return scroll;
    }

    public static void refreshIfBuilt(View root) {
        if (root == null) return;
        Object r = root.getTag(0x710B0001);
        if (r instanceof Runnable) {
            ((Runnable) r).run();
        }
    }

    private interface PillClick {
        void onSelect(String val);
    }

    private static int dp(Context ctx, int v) {
        return (int) TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, v, ctx.getResources().getDisplayMetrics());
    }

    private static GradientDrawable roundRect(int fill, int stroke, int strokePx, int radPx) {
        GradientDrawable gd = new GradientDrawable();
        gd.setShape(GradientDrawable.RECTANGLE);
        gd.setColor(fill);
        gd.setCornerRadius(radPx);
        if (strokePx > 0) gd.setStroke(strokePx, stroke);
        return gd;
    }

    private static LinearLayout makeCard(Context ctx) {
        LinearLayout ll = new LinearLayout(ctx);
        ll.setOrientation(LinearLayout.VERTICAL);
        ll.setBackground(roundRect(
                COL_CARD_BG,
                COL_CARD_STROKE,
                dp(ctx, 1),
                dp(ctx, 12)));
        ll.setPadding(dp(ctx, 10), dp(ctx, 10), dp(ctx, 10), dp(ctx, 10));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(ctx, 8);
        ll.setLayoutParams(lp);
        return ll;
    }

    private static LinearLayout makeCardHeader(Context ctx, String title, String rightText, View.OnClickListener rightClick) {
        LinearLayout h = new LinearLayout(ctx);
        h.setOrientation(LinearLayout.HORIZONTAL);
        h.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams hlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        hlp.bottomMargin = dp(ctx, 7);
        h.setLayoutParams(hlp);

        TextView tv = new TextView(ctx);
        tv.setText(title);
        tv.setTextColor(COL_TEXT_WHITE);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        h.addView(tv);

        if (rightText != null && !rightText.isEmpty()) {
            TextView rt = new TextView(ctx);
            rt.setText(rightText);
            if (rightClick != null) {
                rt.setTextColor(COL_TEXT_WHITE);
                rt.setTypeface(Typeface.DEFAULT_BOLD);
                rt.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
                rt.setPadding(dp(ctx, 8), dp(ctx, 3), dp(ctx, 8), dp(ctx, 3));
                rt.setBackground(roundRect(COL_ORANGE_FILL, COL_ORANGE_STROKE, dp(ctx, 1), dp(ctx, 10)));
                rt.setOnClickListener(rightClick);
            } else {
                rt.setTextColor(COL_TEXT_SUB);
                rt.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
            }
            h.addView(rt);
        }
        return h;
    }

    private static TextView makeSubLabel(Context ctx, String text) {
        TextView tv = new TextView(ctx);
        tv.setText(text);
        tv.setTextColor(COL_TEXT_SUB);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.8f);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 4);
        lp.bottomMargin = dp(ctx, 4);
        tv.setLayoutParams(lp);
        return tv;
    }

    private static TextView makePill(Context ctx, String label, boolean active, float sp) {
        TextView tv = new TextView(ctx);
        tv.setText(label);
        tv.setGravity(Gravity.CENTER);
        tv.setSingleLine(true);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        tv.setTextColor(active ? COL_TEXT_WHITE : 0xE6FFFFFF);
        tv.setTypeface(active ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT);
        tv.setPadding(dp(ctx, 4), dp(ctx, 7), dp(ctx, 4), dp(ctx, 7));
        tv.setBackground(roundRect(
                active ? COL_ORANGE_FILL : COL_PILL_BG,
                active ? COL_ORANGE_STROKE : COL_PILL_STROKE,
                dp(ctx, 1),
                dp(ctx, 14)));
        return tv;
    }

    private static LinearLayout makePillRow(Context ctx, String[][] opts, String activeVal, final PillClick cb) {
        LinearLayout row = new LinearLayout(ctx);
        row.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rlp.bottomMargin = dp(ctx, 4);
        row.setLayoutParams(rlp);

        for (int i = 0; i < opts.length; i++) {
            final String val = opts[i][0];
            boolean act = val.equals(activeVal);
            TextView pill = makePill(ctx, opts[i][1], act, 11.2f);
            LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(
                    0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) plp.leftMargin = dp(ctx, 5);
            pill.setLayoutParams(plp);
            pill.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    cb.onSelect(val);
                }
            });
            row.addView(pill);
        }
        return row;
    }

    private static int parseIntSafe(String s, int defVal) {
        if (s == null || s.isEmpty()) return defVal;
        try { return Integer.parseInt(s.trim()); } catch (Throwable ignored) { return defVal; }
    }

    private static int[] parseParamsOrDefault(String csv, int presetId) {
        int pid = (presetId >= 0 && presetId <= 5) ? presetId : 0;
        int[] def = PRESET_DEFAULTS[pid];
        int[] out = new int[] { def[0], def[1], def[2], def[3], def[4], def[5], 0 };
        if (csv == null || csv.isEmpty()) return out;
        String[] ps = csv.split(",");
        if (ps.length >= 6) {
            for (int i = 0; i < 6; i++) out[i] = parseIntSafe(ps[i], out[i]);
            if (ps.length >= 7) out[6] = parseIntSafe(ps[6], 0) != 0 ? 1 : 0;
        }
        return out;
    }

    private static String formatParams(int[] arr, int split) {
        return arr[0] + "," + arr[1] + "," + arr[2] + "," + arr[3] + "," + arr[4] + "," + arr[5] + "," + split;
    }
}
