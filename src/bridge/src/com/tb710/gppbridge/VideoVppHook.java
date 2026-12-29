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
import android.os.Bundle;
import android.os.SystemClock;
import android.provider.Settings;
import android.util.Log;
import android.view.Surface;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.lang.reflect.Method;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.WeakHashMap;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.XposedHelpers;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

/**
 * TB710FU MagicOS 10 Qualcomm Native VPP Video Super-Resolution (AIS 2x) + Optical-Flow FRC Hook (v1.2.0).
 * - Java MediaCodec + Surface interception + dynamic 1.5x/2.0x playback speed auto-bypass (FRC_MODE_OFF/SMOOTH_MOTION).
 * - Native NDK AMediaCodec (libmediandk.so) ELF GOT/PLT interception for PiliPlus (libmpv.so) & Honor Video (libalita*.so).
 * - Zero injection into games, cameras, screen recorders, IM apps, or low-latency remote streaming.
 */
public class VideoVppHook implements IXposedHookLoadPackage {
    public static final String LOG_TAG = "TB710VppBridge";

    public static final String KEY_AIS_ENABLE    = "tb710_vpp_ais_enable";
    public static final String KEY_FRC_ENABLE    = "tb710_vpp_frc_enable";
    public static final String KEY_FRC_INTERP    = "tb710_vpp_frc_interp";
    public static final String KEY_FRC_LEVEL     = "tb710_vpp_frc_level";
    public static final String KEY_ALLOW_60_FRC  = "tb710_vpp_allow_60_frc";
    public static final String KEY_DEMO_SPLIT    = "tb710_vpp_demo_split";
    public static final String KEY_SPEED_BYPASS  = "tb710_vpp_speed_bypass";
    public static final String KEY_SCOPE_MODE    = "tb710_vpp_scope_mode";
    public static final String KEY_WHITELIST     = "tb710_vpp_whitelist";
    public static final String KEY_TEMP_LIMIT    = "tb710_vpp_temp_limit";

    private static final String NDK_LIB_NAME = "tb710_vpp_ndk";
    private static final String NDK_APK_ENTRY = "/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk!/lib/arm64-v8a/libtb710_vpp_ndk.so";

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

    private static final class StreamTracker {
        final String pkg;
        final String spec;
        final String interp;
        final String level;
        final long startWallUs;
        long resetWallUs;
        long winStartWallUs;
        long winStartPtsUs;
        long maxPtsUs;
        int winFrames;
        int highStreak;
        int normStreak;
        boolean seenInput;
        boolean frcPausedBySpeed;

        StreamTracker(String pkg, String spec, String interp, String level, long nowUs) {
            this.pkg = pkg;
            this.spec = spec;
            this.interp = interp;
            this.level = level;
            this.startWallUs = nowUs;
            this.resetWallUs = nowUs;
        }
    }

    private static final Map<MediaCodec, StreamTracker> sFrcStreams =
            Collections.synchronizedMap(new WeakHashMap<MediaCodec, StreamTracker>());
    private static final Map<Object, MediaCodec> sQueueReqCodec =
            Collections.synchronizedMap(new WeakHashMap<Object, MediaCodec>());
    private static final Map<Object, Long> sQueueReqPts =
            Collections.synchronizedMap(new WeakHashMap<Object, Long>());
    private static final ThreadLocal<Boolean> sInInternalSetParams = new ThreadLocal<Boolean>() {
        @Override
        protected Boolean initialValue() {
            return Boolean.FALSE;
        }
    };

    private static volatile long sLastCfgMs = 0L;
    private static volatile long sLastTempMs = 0L;
    private static volatile float sCachedTempC = 30.0f;
    private static volatile boolean sNdkLoaded = false;
    private static volatile String sBoundPkg = "";

    private static volatile boolean sAisEnable = true;
    private static volatile boolean sFrcEnable = true;
    private static volatile String sFrcInterp = "2X";
    private static volatile String sFrcLevel = "HIGH";
    private static volatile boolean sAllow60Frc = false;
    private static volatile boolean sDemoSplit = false;
    private static volatile boolean sSpeedBypass = true;
    private static volatile String sScopeMode = "whitelist";
    private static volatile String sWhitelistCsv = "";
    private static volatile int sTempLimitC = 45;

    private static native void nativeUpdateConfig(
            String pkg, int aisEn, int frcEn, String interp, String level,
            int allow60, int demoSplit, int speedBypass, int tempLimitC, float batTempC);

    private static native int nativeScanAndHook();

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

    private static boolean isNdkPlayerCandidate(String pkg) {
        if (pkg == null) return false;
        return "com.example.piliplus".equals(pkg)
                || "com.hihonor.hnvideoplayer".equals(pkg)
                || "org.videolan.vlc".equals(pkg)
                || pkg.contains("mpv")
                || pkg.contains("kodi")
                || pkg.contains("mxtech")
                || pkg.contains("hnvideo");
    }

    private static void syncConfigToNative(String pkg) {
        if (!sNdkLoaded) return;
        try {
            float tempC = readBatteryTempCStatic();
            nativeUpdateConfig(
                    pkg != null ? pkg : sBoundPkg,
                    sAisEnable ? 1 : 0,
                    sFrcEnable ? 1 : 0,
                    sFrcInterp,
                    sFrcLevel,
                    sAllow60Frc ? 1 : 0,
                    sDemoSplit ? 1 : 0,
                    sSpeedBypass ? 1 : 0,
                    sTempLimitC,
                    tempC);
        } catch (Throwable ignored) {
        }
    }

    private static void tryInitNativeNdkHook(final String pkg) {
        if (!isNdkPlayerCandidate(pkg)) return;
        try {
            if (!sNdkLoaded) {
                try {
                    System.loadLibrary(NDK_LIB_NAME);
                    sNdkLoaded = true;
                } catch (Throwable t1) {
                    System.load(NDK_APK_ENTRY);
                    sNdkLoaded = true;
                }
            }
            sBoundPkg = pkg;
            syncConfigToNative(pkg);
            int n = nativeScanAndHook();
            Log.i(LOG_TAG, "READY-NDK|" + pkg + "|libtb710_vpp_ndk loaded (initial_patched=" + n + ")");

            // Trigger GOT re-scan on harmless UI/Surface lifecycle events (NEVER hook
            // System.loadLibrary / Runtime.nativeLoad, which breaks ART's stack-based
            // FindClass / ClassLoader resolution inside JNI_OnLoad such as Flutter's libflutter.so!).
            // Complemented by a lightweight C-side watcher thread in libtb710_vpp_ndk.so
            // that catches Dart FFI dlopen("libmpv.so") and dynamic player libraries automatically.
            final long[] lastRescanMs = new long[] { 0L };
            XC_MethodHook rescanHook = new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    try {
                        long now = SystemClock.elapsedRealtime();
                        if (now - lastRescanMs[0] < 200L) return;
                        lastRescanMs[0] = now;
                        refreshConfigStatic(pkg);
                        int patched = nativeScanAndHook();
                        if (patched > 0) {
                            Log.i(LOG_TAG, "NDK-RESCAN|" + pkg + "|patched=" + patched);
                        }
                    } catch (Throwable ignored) {
                    }
                }
            };
            try {
                XposedBridge.hookAllConstructors(Surface.class, rescanHook);
                XposedHelpers.findAndHookMethod(android.app.Activity.class, "onResume", rescanHook);
            } catch (Throwable ignored) {
            }
        } catch (Throwable t) {
            Log.w(LOG_TAG, "NDK hook init err in " + pkg + ": " + t);
        }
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

        // Dynamic playback speed (1.5x/2.0x) FRC auto-bypass hooks
        // Covers: standard queueInputBuffer, Android 11+ BlockModel QueueRequest (Chromium/WebView),
        // sync dequeueOutputBuffer, and explicit KEY_OPERATING_RATE setParameters.
        try {
            XposedBridge.hookAllMethods(
                    MediaCodec.class,
                    "queueInputBuffer",
                    new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            try {
                                if (param.args != null && param.args.length >= 5
                                        && param.args[3] instanceof Long
                                        && param.args[4] instanceof Integer) {
                                    handleFramePts(
                                            (MediaCodec) param.thisObject,
                                            (Long) param.args[3],
                                            (Integer) param.args[4],
                                            false);
                                }
                            } catch (Throwable ignored) {
                            }
                        }
                    });
            XposedBridge.hookAllMethods(
                    MediaCodec.class,
                    "dequeueOutputBuffer",
                    new XC_MethodHook() {
                        @Override
                        protected void afterHookedMethod(MethodHookParam param) {
                            try {
                                Object res = param.getResult();
                                if (!(res instanceof Integer) || (Integer) res < 0) return;
                                if (param.args != null && param.args.length >= 1
                                        && param.args[0] instanceof MediaCodec.BufferInfo) {
                                    MediaCodec.BufferInfo info = (MediaCodec.BufferInfo) param.args[0];
                                    handleFramePts(
                                            (MediaCodec) param.thisObject,
                                            info.presentationTimeUs,
                                            info.flags,
                                            true);
                                }
                            } catch (Throwable ignored) {
                            }
                        }
                    });
            if (Build.VERSION.SDK_INT >= 30) {
                try {
                    XposedBridge.hookAllMethods(
                            MediaCodec.class,
                            "getQueueRequest",
                            new XC_MethodHook() {
                                @Override
                                protected void afterHookedMethod(MethodHookParam param) {
                                    Object req = param.getResult();
                                    if (req != null && param.thisObject instanceof MediaCodec) {
                                        sQueueReqCodec.put(req, (MediaCodec) param.thisObject);
                                    }
                                }
                            });
                    Class<?> qrCls = Class.forName("android.media.MediaCodec$QueueRequest");
                    XposedBridge.hookAllMethods(
                            qrCls,
                            "setPresentationTimeUs",
                            new XC_MethodHook() {
                                @Override
                                protected void beforeHookedMethod(MethodHookParam param) {
                                    if (param.thisObject != null && param.args != null
                                            && param.args.length >= 1 && param.args[0] instanceof Long) {
                                        sQueueReqPts.put(param.thisObject, (Long) param.args[0]);
                                    }
                                }
                            });
                    XposedBridge.hookAllMethods(
                            qrCls,
                            "queue",
                            new XC_MethodHook() {
                                @Override
                                protected void beforeHookedMethod(MethodHookParam param) {
                                    try {
                                        MediaCodec c = sQueueReqCodec.get(param.thisObject);
                                        Long pts = sQueueReqPts.get(param.thisObject);
                                        if (c != null && pts != null) {
                                            handleFramePts(c, pts, 0, false);
                                        }
                                    } catch (Throwable ignored) {
                                    }
                                }
                            });
                } catch (Throwable tQr) {
                    Log.w(LOG_TAG, "QueueRequest hook err in " + pkg + ": " + tQr);
                }
            }
            XposedHelpers.findAndHookMethod(
                    MediaCodec.class,
                    "setParameters",
                    Bundle.class,
                    new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            if (Boolean.TRUE.equals(sInInternalSetParams.get())) return;
                            try {
                                handleExternalSetParameters((MediaCodec) param.thisObject, (Bundle) param.args[0]);
                            } catch (Throwable ignored) {
                            }
                        }
                    });
            XposedHelpers.findAndHookMethod(
                    MediaCodec.class,
                    "flush",
                    new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            StreamTracker st = sFrcStreams.get(param.thisObject);
                            if (st != null) {
                                synchronized (st) {
                                    st.resetWallUs = SystemClock.elapsedRealtime() * 1000L;
                                    st.winStartWallUs = 0L;
                                    st.winStartPtsUs = 0L;
                                    st.maxPtsUs = 0L;
                                    st.winFrames = 0;
                                    st.highStreak = 0;
                                    st.normStreak = 0;
                                }
                            }
                        }
                    });
            XposedHelpers.findAndHookMethod(
                    MediaCodec.class,
                    "release",
                    new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            sFrcStreams.remove(param.thisObject);
                        }
                    });
        } catch (Throwable t) {
            Log.w(LOG_TAG, "speed bypass hook err in " + pkg + ": " + t);
        }

        // Refresh config when Application.onCreate completes so NDK players get live settings immediately
        if (isNdkPlayerCandidate(pkg)) {
            try {
                XposedHelpers.findAndHookMethod(
                        Application.class,
                        "onCreate",
                        new XC_MethodHook() {
                            @Override
                            protected void afterHookedMethod(MethodHookParam param) {
                                refreshConfigStatic(pkg);
                                if (sNdkLoaded) {
                                    nativeScanAndHook();
                                }
                            }
                        });
            } catch (Throwable ignored) {
            }
            tryInitNativeNdkHook(pkg);
        }

        Log.i(LOG_TAG, "READY|" + pkg + "|MediaCodec VPP hook installed");
    }

    private static void refreshConfigStatic(String pkg) {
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
            sSpeedBypass = Settings.Global.getInt(cr, KEY_SPEED_BYPASS, 1) == 1;
            String sm = Settings.Global.getString(cr, KEY_SCOPE_MODE);
            sScopeMode = "all".equals(sm) ? "all" : "whitelist";
            String wl = Settings.Global.getString(cr, KEY_WHITELIST);
            sWhitelistCsv = (wl != null) ? wl : "";
            sTempLimitC = Settings.Global.getInt(cr, KEY_TEMP_LIMIT, 45);
            syncConfigToNative(pkg);
        } catch (Throwable ignored) {
        }
    }

    private void refreshConfigIfNeeded(String pkg) {
        refreshConfigStatic(pkg);
    }

    private boolean isPkgAllowedByConfig(String pkg) {
        if ("all".equals(sScopeMode)) return true;
        if (sWhitelistCsv == null || sWhitelistCsv.isEmpty()) return true;
        for (String item : sWhitelistCsv.split(",")) {
            if (pkg.equals(item.trim())) return true;
        }
        return false;
    }

    private static float readBatteryTempCStatic() {
        long now = System.currentTimeMillis();
        if (now - sLastTempMs < 5000L) return sCachedTempC;
        sLastTempMs = now;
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

    private static void switchDynamicFrc(MediaCodec codec, StreamTracker st, boolean enable, String reason) {
        if (codec == null) return;
        Bundle b = new Bundle();
        if (!enable) {
            b.putString("vendor.qti-ext-vpp-frc.mode", "FRC_MODE_OFF");
        } else {
            b.putString("vendor.qti-ext-vpp-frc.mode", "FRC_MODE_SMOOTH_MOTION");
            b.putString("vendor.qti-ext-vpp-frc.interp", "FRC_INTERP_" + st.interp);
            b.putString("vendor.qti-ext-vpp-frc.level", "FRC_LEVEL_" + st.level);
        }
        sInInternalSetParams.set(Boolean.TRUE);
        try {
            codec.setParameters(b);
            Log.i(LOG_TAG, (enable ? "SPEED-RESUME|" : "SPEED-BYPASS|")
                    + st.pkg + "|" + st.spec + "|" + reason + (enable ? "->FRC-ON" : "->FRC-OFF"));
        } catch (Throwable t) {
            Log.w(LOG_TAG, "switchDynamicFrc err: " + t);
        } finally {
            sInInternalSetParams.set(Boolean.FALSE);
        }
    }

    private void handleExternalSetParameters(MediaCodec codec, Bundle params) {
        if (!sSpeedBypass || codec == null || params == null) return;
        StreamTracker st = sFrcStreams.get(codec);
        if (st == null) return;
        if (!params.containsKey(MediaFormat.KEY_OPERATING_RATE)) return;
        float opRate = 0f;
        try {
            Object v = params.get(MediaFormat.KEY_OPERATING_RATE);
            if (v instanceof Number) opRate = ((Number) v).floatValue();
        } catch (Throwable ignored) {
        }
        if (opRate <= 0f) return;
        synchronized (st) {
            if (opRate >= 45f && !st.frcPausedBySpeed) {
                st.frcPausedBySpeed = true;
                switchDynamicFrc(codec, st, false, String.format(Locale.US, "opRate=%.0f", opRate));
            } else if (opRate <= 36f && st.frcPausedBySpeed) {
                st.frcPausedBySpeed = false;
                switchDynamicFrc(codec, st, true, String.format(Locale.US, "opRate=%.0f", opRate));
            }
        }
    }

    private void handleFramePts(MediaCodec codec, long ptsUs, int flags, boolean isOutputFallback) {
        if (!sSpeedBypass || codec == null || ptsUs <= 0L) return;
        if ((flags & (MediaCodec.BUFFER_FLAG_CODEC_CONFIG | MediaCodec.BUFFER_FLAG_END_OF_STREAM)) != 0) {
            return;
        }
        StreamTracker st = sFrcStreams.get(codec);
        if (st == null) return;

        long nowUs = SystemClock.elapsedRealtime() * 1000L;
        int action = 0; // 1=pause, 2=resume
        String reason = null;

        synchronized (st) {
            if (!isOutputFallback) {
                st.seenInput = true;
            } else if (st.seenInput) {
                return; // prefer input timestamps when available to avoid double counting
            }
            if (nowUs - st.startWallUs < 1_000_000L || nowUs - st.resetWallUs < 400_000L) {
                return;
            }
            // B-frame-safe PTS tracking: ignore small DTS/PTS reordering (<1s backward);
            // only reset window on real seek (>1s backward or >2.5s forward jump).
            if (st.winStartWallUs == 0L
                    || (ptsUs + 1_000_000L) < st.maxPtsUs
                    || (ptsUs - st.maxPtsUs) > 2_500_000L) {
                st.winStartWallUs = nowUs;
                st.winStartPtsUs = ptsUs;
                st.maxPtsUs = ptsUs;
                st.winFrames = 1;
                return;
            }
            if (ptsUs > st.maxPtsUs) {
                st.maxPtsUs = ptsUs;
            }
            st.winFrames++;
            long dWall = nowUs - st.winStartWallUs;
            if (st.winFrames >= 8 && dWall >= 300_000L) {
                long dPts = st.maxPtsUs - st.winStartPtsUs;
                if (dPts > 0L) {
                    float speed = (float) dPts / (float) dWall;
                    float wallFps = (float) st.winFrames * 1_000_000f / (float) dWall;
                    if (speed >= 1.25f && speed <= 6.0f) {
                        st.highStreak++;
                        st.normStreak = 0;
                        if (!st.frcPausedBySpeed && st.highStreak >= 2) {
                            st.frcPausedBySpeed = true;
                            action = 1;
                            reason = String.format(Locale.US, "%.2fx(%.0ffps)", speed, wallFps);
                        }
                    } else if (speed >= 0.65f && speed <= 1.15f) {
                        st.normStreak++;
                        st.highStreak = 0;
                        if (st.frcPausedBySpeed && st.normStreak >= 2) {
                            st.frcPausedBySpeed = false;
                            action = 2;
                            reason = String.format(Locale.US, "%.2fx(%.0ffps)", speed, wallFps);
                        }
                    }
                }
                st.winStartWallUs = nowUs;
                st.winStartPtsUs = st.maxPtsUs;
                st.winFrames = 0;
            }
        }

        if (action == 1) {
            switchDynamicFrc(codec, st, false, reason);
        } else if (action == 2) {
            switchDynamicFrc(codec, st, true, reason);
        }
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

        refreshConfigIfNeeded(pkg);
        if (!sAisEnable && !sFrcEnable) return;
        if (!isPkgAllowedByConfig(pkg)) return;

        int w = readIntKey(format, MediaFormat.KEY_WIDTH, 0);
        int h = readIntKey(format, MediaFormat.KEY_HEIGHT, 0);
        if (w <= 0 || h <= 0) return;
        float fps = readFloatKey(format, MediaFormat.KEY_FRAME_RATE, 0f);
        String spec = w + "x" + h + (fps > 0f ? ("@" + Math.round(fps) + "fps") : "");

        if (readIntKey(format, "low-latency", 0) == 1
                || readIntKey(format, "vendor.qti-ext-dec-low-latency.enable", 0) == 1) {
            Log.i(LOG_TAG, "BYPASS|" + pkg + "|" + spec + "|low-latency");
            return;
        }

        if (sTempLimitC > 0) {
            float tempC = readBatteryTempCStatic();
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
            sFrcStreams.put(codec, new StreamTracker(pkg, spec, effInterp, sFrcLevel,
                    SystemClock.elapsedRealtime() * 1000L));
        }
        if (sDemoSplit) {
            format.setInteger("vendor.qti-ext-vpp-demo.process-percent", 50);
            format.setString("vendor.qti-ext-vpp-demo.process-side", "PROCESS_RIGHT");
            act.append("+DEMO50");
        }

        Log.i(LOG_TAG, "HIT|" + pkg + "|" + spec + "|" + act.toString() + "|" + codecName);
    }
}
