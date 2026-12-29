package com.tb710.gppbridge;

import android.app.Application;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.MediaCodec;
import android.media.MediaCrypto;
import android.media.MediaDescrambler;
import android.media.MediaFormat;
import android.os.BatteryManager;
import android.os.Build;
import android.provider.Settings;
import android.util.Log;
import android.view.Surface;

import java.io.BufferedReader;
import java.io.FileReader;
import java.lang.reflect.Method;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.XposedHelpers;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

/**
 * TB710FU MagicOS 10 Qualcomm Native VPP Video Super-Resolution (AIS 2x) + Optical-Flow FRC Hook (v1.1.4).
 * Injects Qualcomm Codec2 VPP MediaFormat keys into c2.qti.* hardware video decoders ONLY.
 * Zero injection into games, cameras, screen recorders, IM apps, or low-latency remote streaming.
 */
public class VideoVppHook implements IXposedHookLoadPackage {
    public static final String LOG_TAG = "TB710VppBridge";

    public static final String KEY_AIS_ENABLE    = "tb710_vpp_ais_enable";
    public static final String KEY_FRC_ENABLE    = "tb710_vpp_frc_enable";
    public static final String KEY_FRC_INTERP    = "tb710_vpp_frc_interp";
    public static final String KEY_FRC_LEVEL     = "tb710_vpp_frc_level";
    public static final String KEY_ALLOW_60_FRC  = "tb710_vpp_allow_60_frc";
    public static final String KEY_DEMO_SPLIT    = "tb710_vpp_demo_split";
    public static final String KEY_SCOPE_MODE    = "tb710_vpp_scope_mode";
    public static final String KEY_WHITELIST     = "tb710_vpp_whitelist";
    public static final String KEY_TEMP_LIMIT    = "tb710_vpp_temp_limit";

    private static final Set<String> HARD_BLACKLIST = new HashSet<>(Arrays.asList(
            "android",
            "com.android.systemui",
            "com.hihonor.gameassistant",
            "com.hihonor.camera",
            "com.hihonor.screenrecorder",
            "com.hihonor.videoeditor",
            "com.tencent.mm",
            "com.tencent.mobileqq",
            "com.limelight",
            "com.limelight.noir",
            "tv.parsec.client",
            "com.oray.sunlogin"
    ));

    private static volatile long sLastCfgMs = 0L;
    private static volatile long sLastTempMs = 0L;
    private static volatile float sCachedTempC = 30.0f;

    private static volatile boolean sAisEnable = true;
    private static volatile boolean sFrcEnable = true;
    private static volatile String sFrcInterp = "2X";
    private static volatile String sFrcLevel = "HIGH";
    private static volatile boolean sAllow60Frc = false;
    private static volatile boolean sDemoSplit = false;
    private static volatile String sScopeMode = "whitelist";
    private static volatile String sWhitelistCsv = "";
    private static volatile int sTempLimitC = 45;

    private static String getSystemProp(String key, String defVal) {
        try {
            Class<?> sp = Class.forName("android.os.SystemProperties");
            Method m = sp.getMethod("get", String.class, String.class);
            Object r = m.invoke(null, key, defVal);
            return (r instanceof String) ? (String) r : defVal;
        } catch (Throwable ignored) {
            return defVal;
        }
    }

    private static boolean isHardBlacklisted(String pkg) {
        if (pkg == null || pkg.isEmpty()) return true;
        if (HARD_BLACKLIST.contains(pkg)) return true;
        String low = pkg.toLowerCase(Locale.US);
        return low.contains("camera") || low.contains("recorder") || low.contains("wallpaper")
                || low.contains("mihoyo") || low.contains("hoyoverse") || low.contains("kurogame")
                || low.contains("hypergryph") || low.contains("hottagames") || low.contains("papegames")
                || low.contains("tmgp.");
    }

    @Override
    public void handleLoadPackage(final XC_LoadPackage.LoadPackageParam lpparam) throws Throwable {
        final String pkg = lpparam.packageName;
        if (isHardBlacklisted(pkg)) {
            return;
        }
        if (!"1".equals(getSystemProp("ro.tb710.vpp_video_ready", "0"))) {
            return;
        }

        XC_MethodHook configureHook = new XC_MethodHook() {
            @Override
            protected void beforeHookedMethod(MethodHookParam param) {
                try {
                    handleConfigure(pkg, (MediaCodec) param.thisObject, param.args);
                } catch (Throwable t) {
                    Log.w(LOG_TAG, "configure hook err in " + pkg + ": " + t);
                }
            }
        };

        try {
            XposedHelpers.findAndHookMethod(
                    MediaCodec.class,
                    "configure",
                    MediaFormat.class, Surface.class, MediaCrypto.class, int.class,
                    configureHook);
        } catch (Throwable t) {
            XposedBridge.log("[" + LOG_TAG + "] hook configure(MediaCrypto) err in " + pkg + ": " + t);
        }

        if (Build.VERSION.SDK_INT >= 26) {
            try {
                XposedHelpers.findAndHookMethod(
                        MediaCodec.class,
                        "configure",
                        MediaFormat.class, Surface.class, int.class, MediaDescrambler.class,
                        configureHook);
            } catch (Throwable ignored) {
            }
        }

        Log.i(LOG_TAG, "READY|" + pkg + "|MediaCodec VPP hook installed");
    }

    private void refreshConfigIfNeeded() {
        long now = System.currentTimeMillis();
        if (now - sLastCfgMs < 1500L) return;
        sLastCfgMs = now;
        try {
            Class<?> atCls = Class.forName("android.app.ActivityThread");
            Application app = (Application) atCls.getMethod("currentApplication").invoke(null);
            if (app == null) return;
            ContentResolver cr = app.getContentResolver();
            if (cr == null) return;

            sAisEnable = Settings.Global.getInt(cr, KEY_AIS_ENABLE, 1) == 1;
            sFrcEnable = Settings.Global.getInt(cr, KEY_FRC_ENABLE, 1) == 1;
            String interp = Settings.Global.getString(cr, KEY_FRC_INTERP);
            sFrcInterp = ("2X".equals(interp) || "3X".equals(interp) || "4X".equals(interp)) ? interp : "2X";
            String lvl = Settings.Global.getString(cr, KEY_FRC_LEVEL);
            sFrcLevel = ("LOW".equals(lvl) || "MEDIUM".equals(lvl) || "HIGH".equals(lvl)) ? lvl : "HIGH";
            sAllow60Frc = Settings.Global.getInt(cr, KEY_ALLOW_60_FRC, 0) == 1;
            sDemoSplit = Settings.Global.getInt(cr, KEY_DEMO_SPLIT, 0) == 1;
            String sm = Settings.Global.getString(cr, KEY_SCOPE_MODE);
            sScopeMode = "all".equals(sm) ? "all" : "whitelist";
            String wl = Settings.Global.getString(cr, KEY_WHITELIST);
            sWhitelistCsv = (wl != null) ? wl : "";
            sTempLimitC = Settings.Global.getInt(cr, KEY_TEMP_LIMIT, 45);
        } catch (Throwable ignored) {
        }
    }

    private boolean isPkgAllowedByConfig(String pkg) {
        if ("all".equals(sScopeMode)) return true;
        if (sWhitelistCsv == null || sWhitelistCsv.isEmpty()) return true;
        for (String item : sWhitelistCsv.split(",")) {
            if (pkg.equals(item.trim())) return true;
        }
        return false;
    }

    private float readBatteryTempC() {
        long now = System.currentTimeMillis();
        if (now - sLastTempMs < 5000L) return sCachedTempC;
        sLastTempMs = now;
        // Prefer standard permission-free sticky broadcast (works in all unprivileged video app processes under Enforcing SELinux)
        try {
            Class<?> atCls = Class.forName("android.app.ActivityThread");
            Application app = (Application) atCls.getMethod("currentApplication").invoke(null);
            if (app != null) {
                Intent bat = app.registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
                if (bat != null) {
                    int raw = bat.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, Integer.MIN_VALUE);
                    if (raw > -500 && raw < 1500) {
                        sCachedTempC = raw / 10.0f;
                        return sCachedTempC;
                    }
                }
            }
        } catch (Throwable ignored) {
        }
        // Fallback to sysfs if Application context is temporarily unavailable
        BufferedReader br = null;
        try {
            br = new BufferedReader(new FileReader("/sys/class/power_supply/battery/temp"));
            String line = br.readLine();
            if (line != null) {
                float raw = Float.parseFloat(line.trim());
                sCachedTempC = (raw > 1000f) ? (raw / 1000f) : (raw / 10f);
            }
        } catch (Throwable ignored) {
        } finally {
            if (br != null) {
                try { br.close(); } catch (Throwable ignored) {}
            }
        }
        return sCachedTempC;
    }

    private static int readIntKey(MediaFormat fmt, String key, int defVal) {
        try {
            if (fmt.containsKey(key)) {
                Number n = fmt.getNumber(key);
                if (n != null) return n.intValue();
            }
        } catch (Throwable ignored) {
            try {
                return fmt.getInteger(key);
            } catch (Throwable ignored2) {
            }
        }
        return defVal;
    }

    private static float readFloatKey(MediaFormat fmt, String key, float defVal) {
        try {
            if (fmt.containsKey(key)) {
                Number n = fmt.getNumber(key);
                if (n != null) return n.floatValue();
            }
        } catch (Throwable ignored) {
            try {
                return fmt.getFloat(key);
            } catch (Throwable ignored2) {
                try {
                    return (float) fmt.getInteger(key);
                } catch (Throwable ignored3) {
                }
            }
        }
        return defVal;
    }

    private void handleConfigure(String pkg, MediaCodec codec, Object[] args) {
        if (codec == null || args == null || args.length < 4) return;
        if (!(args[0] instanceof MediaFormat)) return;
        MediaFormat format = (MediaFormat) args[0];
        Surface surface = (args[1] instanceof Surface) ? (Surface) args[1] : null;
        boolean hasCrypto = (args[2] instanceof MediaCrypto);
        int flags = (args[2] instanceof Integer)
                ? (Integer) args[2]
                : ((args[3] instanceof Integer) ? (Integer) args[3] : 0);

        // Must be hardware display video decode (not encode, not thumbnail/transcode, not DRM crypto)
        if (surface == null) return;
        if ((flags & MediaCodec.CONFIGURE_FLAG_ENCODE) != 0) return;
        if (hasCrypto) return;

        String mime = format.getString(MediaFormat.KEY_MIME);
        if (mime == null || !mime.startsWith("video/")) return;

        String codecName = "";
        try {
            codecName = codec.getName();
        } catch (Throwable ignored) {
        }
        if (codecName == null || !codecName.startsWith("c2.qti.")) return;
        if (codecName.contains(".low_latency") || codecName.contains(".sw.")
                || codecName.contains(".secure") || codecName.contains("encoder")) {
            return;
        }

        refreshConfigIfNeeded();
        if (!sAisEnable && !sFrcEnable) return;
        if (!isPkgAllowedByConfig(pkg)) return;

        int w = readIntKey(format, MediaFormat.KEY_WIDTH, 0);
        int h = readIntKey(format, MediaFormat.KEY_HEIGHT, 0);
        if (w <= 0 || h <= 0) return;
        float fps = readFloatKey(format, MediaFormat.KEY_FRAME_RATE, 0f);
        String spec = w + "x" + h + (fps > 0f ? ("@" + Math.round(fps) + "fps") : "");

        // Skip low-latency streams (video calls / remote desktop / Moonlight)
        if (readIntKey(format, "low-latency", 0) == 1
                || readIntKey(format, "vendor.qti-ext-dec-low-latency.enable", 0) == 1) {
            Log.i(LOG_TAG, "BYPASS|" + pkg + "|" + spec + "|low-latency");
            return;
        }

        // Thermal protection fuse
        if (sTempLimitC > 0) {
            float tempC = readBatteryTempC();
            if (tempC >= (float) sTempLimitC) {
                Log.i(LOG_TAG, String.format(Locale.US, "BYPASS|%s|%s|thermal(%.1fC>=%dC)",
                        pkg, spec, tempC, sTempLimitC));
                return;
            }
        }

        int shortSide = Math.min(w, h);
        int longSide = Math.max(w, h);

        boolean doAis = sAisEnable && shortSide >= 240 && shortSide <= 720 && longSide <= 1280;
        boolean doFrc = sFrcEnable && shortSide >= 240 && shortSide <= 1080 && longSide <= 1920
                && (fps <= 0f || fps < 45f || (sAllow60Frc && fps <= 62f));

        if (!doAis && !doFrc) {
            Log.i(LOG_TAG, "BYPASS|" + pkg + "|" + spec + "|spec-out-of-range");
            return;
        }

        // Auto-clamp 1080p FRC to 2X to guarantee zero frame drops
        String effInterp = sFrcInterp;
        if (doFrc && (longSide > 1280 || shortSide > 720) && !"2X".equals(effInterp)) {
            effInterp = "2X";
        }

        format.setString("vendor.qti-ext-vpp.mode", "HQV_MODE_MANUAL");
        StringBuilder act = new StringBuilder();
        if (doAis) {
            format.setString("vendor.qti-ext-vpp-ais.mode", "AIS_AUTO");
            act.append("AIS-2X");
        }
        if (doFrc) {
            format.setString("vendor.qti-ext-vpp-frc.mode", "FRC_MODE_SMOOTH_MOTION");
            format.setString("vendor.qti-ext-vpp-frc.interp", "FRC_INTERP_" + effInterp);
            format.setString("vendor.qti-ext-vpp-frc.level", "FRC_LEVEL_" + sFrcLevel);
            if (act.length() > 0) act.append("+");
            act.append("FRC-").append(effInterp).append("(").append(sFrcLevel).append(")");
        }
        if (sDemoSplit) {
            format.setInteger("vendor.qti-ext-vpp-demo.process-percent", 50);
            format.setString("vendor.qti-ext-vpp-demo.process-side", "PROCESS_RIGHT");
            act.append("+DEMO50");
        }

        Log.i(LOG_TAG, "HIT|" + pkg + "|" + spec + "|" + act.toString() + "|" + codecName);
    }
}
