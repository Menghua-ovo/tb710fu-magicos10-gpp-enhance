package com.tb710.gppbridge;

import android.content.Context;
import android.content.res.Resources;
import android.graphics.Bitmap;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.lang.ref.WeakReference;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.XposedHelpers;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

/**
 * TB710FU MagicOS 10 Honor GameAssistant Sidebar Zero-Game-Injection Bridge (v1.1.4).
 * - Replaces Honor GameAssistant's native "福利" (Welfare) tab & page with our native "帧画" page!
 * - Reorders left rail to: 性能 | 帧画 | 工具 (zero center popup, zero screen dimming!).
 * - Clicking HDR on 性能 tab jumps natively straight to the 帧画 tab (fixed for Kotlin coroutines).
 * - Compatible with Honor GameAssistant 18.0.31+ & 18.0.36+ via DexLocator.
 */
public class GameAssistantHook implements IXposedHookLoadPackage {
    private static final String TARGET_PKG = "com.hihonor.gameassistant";
    private static final String TAG = "[TB710-GPP-Bridge] ";
    private static final String CONF_NAME = "tb710_gpp_bridge.conf";
    private static final Object FILE_LOCK = new Object();

    private static volatile Context sAppContext = null;
    private static volatile String sCurrentGamePkg = "";
    private static volatile long sLastManualClickMs = 0L;
    private static volatile boolean sInAutoCleanup = false;

    private static volatile int sLeftBarId = View.NO_ID;
    private static volatile int sTabPerfId = View.NO_ID;
    private static volatile int sTabToolId = View.NO_ID;
    private static volatile int sTabWelfareId = View.NO_ID;
    private static volatile int sTabWelfareTvId = View.NO_ID;
    private static volatile int sTabWelfareLavId = View.NO_ID;
    private static volatile WeakReference<View> sTabFrameRef = new WeakReference<>(null);
    private static volatile WeakReference<View> sFramePageRef = new WeakReference<>(null);

    private final FrameVisualPageBuilder.BridgeHost mHost = new FrameVisualPageBuilder.BridgeHost() {
        @Override
        public String getActiveGamePkg(Context ctx) {
            return resolveCurrentGamePkg(ctx);
        }

        @Override
        public String read(Context ctx, String key, String defVal) {
            return readBridgeValue(ctx, key, defVal);
        }

        @Override
        public void write(Context ctx, String key, String value, String pkgName) {
            updateBridgeConfig(ctx, key, value, pkgName);
        }

        @Override
        public void toast(Context ctx, String msg) {
            showToast(ctx, msg);
        }
    };

    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) throws Throwable {
        if (!TARGET_PKG.equals(lpparam.packageName)) {
            return;
        }
        final ClassLoader cl = lpparam.classLoader;
        String apkPath = (lpparam.appInfo != null) ? lpparam.appInfo.sourceDir : null;
        File cacheDir = new File("/data/user/0/" + TARGET_PKG + "/files");
        DexLocator loc = DexLocator.resolve(apkPath, cacheDir);
        XposedBridge.log(TAG + "v1.2.0 loaded into " + lpparam.processName + " | " + loc);

        hookApplicationContext(cl);
        hookUserClickTracker(cl);
        hookLeftRailWelfareToFrameTab();
        hookWelfareViewToFramePage(cl);
        hookNeverDisableOurSwitches(cl);
        hookGUEServiceUtil(cl, loc);
        hookDisplayServiceHdr(cl, loc);
        hookGetPerformanceResp(cl);
    }

    private void hookApplicationContext(ClassLoader cl) {
        try {
            XposedHelpers.findAndHookMethod(
                    "android.app.Application", cl, "onCreate",
                    new XC_MethodHook() {
                        @Override
                        protected void afterHookedMethod(MethodHookParam param) {
                            if (param.thisObject instanceof Context) {
                                sAppContext = ((Context) param.thisObject).getApplicationContext();
                                initSidebarResIds(sAppContext);
                            }
                        }
                    });
        } catch (Throwable t) {
            XposedBridge.log(TAG + "hookApplicationContext err: " + t);
        }
    }

    private void initSidebarResIds(Context ctx) {
        if (ctx == null || sLeftBarId != View.NO_ID) return;
        try {
            Resources res = ctx.getResources();
            sLeftBarId       = res.getIdentifier("left_bar_layout", "id", TARGET_PKG);
            sTabPerfId       = res.getIdentifier("tab_performance_cl", "id", TARGET_PKG);
            sTabToolId       = res.getIdentifier("tab_tool_cl", "id", TARGET_PKG);
            sTabWelfareId    = res.getIdentifier("tab_welfare_cl", "id", TARGET_PKG);
            sTabWelfareTvId  = res.getIdentifier("tab_welfare_tv", "id", TARGET_PKG);
            sTabWelfareLavId = res.getIdentifier("tab_welfare_lav", "id", TARGET_PKG);
            XposedBridge.log(TAG + "Sidebar IDs resolved: leftBar=" + sLeftBarId
                    + " perf=" + sTabPerfId + " tool=" + sTabToolId + " welfare=" + sTabWelfareId);
        } catch (Throwable t) {
            XposedBridge.log(TAG + "initSidebarResIds err: " + t);
        }
    }

    /**
     * Transforms Honor GameAssistant's native left rail:
     *   [性能] [工具] [福利]  --->  [性能] [帧画] [工具]
     * Replaces icon & label cleanly, hides welfare red dots, and preserves native click -> ViewPager2(2).
     */
    private void hookLeftRailWelfareToFrameTab() {
        try {
            XposedHelpers.findAndHookMethod(View.class, "onAttachedToWindow", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    View v = (View) param.thisObject;
                    if (v == null) return;
                    int id = v.getId();
                    if (id == View.NO_ID) return;
                    if (sLeftBarId == View.NO_ID) {
                        initSidebarResIds(v.getContext());
                    }
                    if (id == sLeftBarId && v instanceof LinearLayout) {
                        final LinearLayout leftBar = (LinearLayout) v;
                        leftBar.post(new Runnable() {
                            @Override
                            public void run() {
                                patchLeftRail(leftBar);
                            }
                        });
                    }
                }
            });

            // Keep our "帧画" label & custom sparkle icon intact even when Honor switches tab selection state
            XposedHelpers.findAndHookMethod(TextView.class, "setText",
                    CharSequence.class, TextView.BufferType.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            TextView tv = (TextView) param.thisObject;
                            if (sTabWelfareTvId != View.NO_ID && tv.getId() == sTabWelfareTvId) {
                                param.args[0] = "帧画";
                            }
                        }
                    });

            XposedHelpers.findAndHookMethod(View.class, "setSelected", boolean.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    View v = (View) param.thisObject;
                    if (sTabWelfareId != View.NO_ID && v.getId() == sTabWelfareId) {
                        boolean sel = Boolean.TRUE.equals(param.args[0]);
                        updateFrameTabIcon(v, sel);
                    }
                }
            });
            XposedBridge.log(TAG + "Left rail [性能 | 帧画 | 工具] hooks installed");
        } catch (Throwable t) {
            XposedBridge.log(TAG + "hookLeftRail err: " + t);
        }
    }

    private void patchLeftRail(LinearLayout leftBar) {
        try {
            View tabPerf = (sTabPerfId != View.NO_ID) ? leftBar.findViewById(sTabPerfId) : null;
            View tabWelfare = (sTabWelfareId != View.NO_ID) ? leftBar.findViewById(sTabWelfareId) : null;
            if (tabWelfare == null) return;

            sTabFrameRef = new WeakReference<>(tabWelfare);

            // 1. Rename label "福利" -> "帧画"
            View tvObj = (sTabWelfareTvId != View.NO_ID) ? tabWelfare.findViewById(sTabWelfareTvId) : null;
            if (tvObj instanceof TextView) {
                ((TextView) tvObj).setText("帧画");
            }

            // 2. Replace gift Lottie with crisp sparkle icon & hide red dots
            updateFrameTabIcon(tabWelfare, tabWelfare.isSelected());
            if (tabWelfare instanceof ViewGroup) {
                ViewGroup vg = (ViewGroup) tabWelfare;
                for (int i = 0; i < vg.getChildCount(); i++) {
                    View ch = vg.getChildAt(i);
                    int cid = ch.getId();
                    if (cid != sTabWelfareTvId && cid != sTabWelfareLavId) {
                        ch.setVisibility(View.GONE);
                    }
                }
            }

            // 3. Move tab_welfare_cl right BETWEEN 性能 and 工具!
            if (tabPerf != null) {
                int perfIdx = leftBar.indexOfChild(tabPerf);
                int welIdx = leftBar.indexOfChild(tabWelfare);
                int desiredIdx = perfIdx + 1;
                if (perfIdx >= 0 && welIdx >= 0 && welIdx != desiredIdx) {
                    ViewGroup.LayoutParams lp = tabWelfare.getLayoutParams();
                    leftBar.removeView(tabWelfare);
                    leftBar.addView(tabWelfare, Math.min(desiredIdx, leftBar.getChildCount()), lp);
                    XposedBridge.log(TAG + "Reordered sidebar rail -> [性能 | 帧画 | 工具]");
                }
            }
        } catch (Throwable t) {
            XposedBridge.log(TAG + "patchLeftRail err: " + t);
        }
    }

    private static boolean sLottieBlocked = false;

    private void updateFrameTabIcon(final View tabWelfare, final boolean selected) {
        try {
            final View lav = (sTabWelfareLavId != View.NO_ID) ? tabWelfare.findViewById(sTabWelfareLavId) : null;
            if (!(lav instanceof ImageView)) return;
            if (!sLottieBlocked) {
                sLottieBlocked = true;
                try {
                    Class<?> lavCls = lav.getClass();
                    XposedBridge.hookAllMethods(lavCls, "playAnimation", new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            View v = (View) param.thisObject;
                            if (sTabWelfareLavId != View.NO_ID && v.getId() == sTabWelfareLavId) {
                                param.setResult(null);
                            }
                        }
                    });
                    XposedBridge.hookAllMethods(lavCls, "setAnimation", new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            View v = (View) param.thisObject;
                            if (sTabWelfareLavId != View.NO_ID && v.getId() == sTabWelfareLavId) {
                                param.setResult(null);
                            }
                        }
                    });
                } catch (Throwable ignored) {}
            }
            // Cancel any Lottie animation so Honor never draws the gift box over our icon
            try { XposedHelpers.callMethod(lav, "cancelAnimation"); } catch (Throwable ignored) {}
            try { XposedHelpers.callMethod(lav, "clearAnimation"); } catch (Throwable ignored) {}
            final Bitmap bmp = FrameVisualPageBuilder.createFrameTabIcon(lav.getContext(), selected);
            ((ImageView) lav).setImageBitmap(bmp);
            lav.post(new Runnable() {
                @Override
                public void run() {
                    try { XposedHelpers.callMethod(lav, "cancelAnimation"); } catch (Throwable ignored) {}
                    ((ImageView) lav).setImageBitmap(bmp);
                }
            });
        } catch (Throwable ignored) {
        }
    }

    /**
     * Replaces WelfareView completely with our native scrollable "帧画与视效" page inside ViewPager2.
     */
    private void hookWelfareViewToFramePage(ClassLoader cl) {
        final Class<?> wvCls = XposedHelpers.findClassIfExists(
                "com.hihonor.gameassistant.buoywindow.view.WelfareView", cl);
        if (wvCls == null) {
            XposedBridge.log(TAG + "WelfareView class not found!");
            return;
        }
        try {
            XposedBridge.hookAllConstructors(wvCls, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    if (param.thisObject instanceof ViewGroup) {
                        final ViewGroup vg = (ViewGroup) param.thisObject;
                        vg.post(new Runnable() {
                            @Override
                            public void run() {
                                mountFramePage(vg);
                            }
                        });
                    }
                }
            });

            XposedHelpers.findAndHookMethod(View.class, "onAttachedToWindow", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    if (wvCls.isInstance(param.thisObject) && param.thisObject instanceof ViewGroup) {
                        final ViewGroup vg = (ViewGroup) param.thisObject;
                        vg.post(new Runnable() {
                            @Override
                            public void run() {
                                mountFramePage(vg);
                            }
                        });
                    }
                }
            });

            // Block Honor's WelfareView from inflating/re-adding ad/coupon children
            XposedHelpers.findAndHookMethod(ViewGroup.class, "addView",
                    View.class, int.class, ViewGroup.LayoutParams.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            if (!wvCls.isInstance(param.thisObject)) return;
                            View child = (View) param.args[0];
                            if (child == null || !FrameVisualPageBuilder.ROOT_TAG.equals(child.getTag())) {
                                param.setResult(null);
                            }
                        }
                    });

            XposedBridge.log(TAG + "WelfareView -> Native 帧画 page hook installed");
        } catch (Throwable t) {
            XposedBridge.log(TAG + "hookWelfareViewToFramePage err: " + t);
        }
    }

    private void mountFramePage(ViewGroup welfareView) {
        try {
            View existing = welfareView.findViewWithTag(FrameVisualPageBuilder.ROOT_TAG);
            if (existing != null) {
                FrameVisualPageBuilder.refreshIfBuilt(existing);
                sFramePageRef = new WeakReference<>(existing);
                return;
            }
            welfareView.removeAllViews();
            View page = FrameVisualPageBuilder.build(welfareView.getContext(), mHost);
            welfareView.addView(page, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            sFramePageRef = new WeakReference<>(page);
            XposedBridge.log(TAG + "Mounted native 帧画 page inside WelfareView");
        } catch (Throwable t) {
            XposedBridge.log(TAG + "mountFramePage err: " + t);
        }
    }

    private void switchToFrameTab() {
        new Handler(Looper.getMainLooper()).post(new Runnable() {
            @Override
            public void run() {
                View tab = sTabFrameRef.get();
                if (tab != null) {
                    tab.performClick();
                    View page = sFramePageRef.get();
                    if (page != null) {
                        FrameVisualPageBuilder.refreshIfBuilt(page);
                    }
                }
            }
        });
    }

    private Context resolveContext(ClassLoader cl, Context candidate) {
        if (candidate != null) {
            sAppContext = candidate.getApplicationContext();
            return sAppContext;
        }
        if (sAppContext != null) return sAppContext;
        try {
            Class<?> baseApp = XposedHelpers.findClassIfExists(
                    "com.hihonor.gameassistant.router.base.BaseApp", cl);
            if (baseApp != null) {
                Method m = baseApp.getDeclaredMethod("getInstance");
                Object ctx = m.invoke(null);
                if (ctx instanceof Context) {
                    sAppContext = ((Context) ctx).getApplicationContext();
                    return sAppContext;
                }
            }
        } catch (Throwable ignored) {
        }
        return null;
    }

    private void trackGamePkg(String pkg) {
        if (pkg != null && !pkg.isEmpty() && !TARGET_PKG.equals(pkg)) {
            sCurrentGamePkg = pkg;
        }
    }

    private String resolveCurrentGamePkg(Context ctx) {
        if (sCurrentGamePkg != null && !sCurrentGamePkg.isEmpty()) {
            return sCurrentGamePkg;
        }
        return readBridgeValue(ctx, "last_pkg", "");
    }

    private void showToast(final Context ctx, final String msg) {
        if (ctx == null) return;
        try {
            new Handler(Looper.getMainLooper()).post(new Runnable() {
                @Override
                public void run() {
                    try { Toast.makeText(ctx, msg, Toast.LENGTH_SHORT).show(); } catch (Throwable ignored) {}
                }
            });
        } catch (Throwable ignored) {
        }
    }

    private boolean isRecentManualClick() {
        if (sInAutoCleanup) return false;
        return (System.currentTimeMillis() - sLastManualClickMs) < 2500L;
    }

    private void hookUserClickTracker(final ClassLoader cl) {
        int hookedCount = 0;
        try {
            Class<?> utilCls = XposedHelpers.findClassIfExists(
                    "com.hihonor.gameassistant.buoywindow.util.FrameRateAndGraphicsUtil", cl);
            if (utilCls != null) {
                for (Method m : utilCls.getDeclaredMethods()) {
                    if (m.getReturnType() != void.class) continue;
                    Class<?>[] pts = m.getParameterTypes();
                    boolean hasFrameData = false;
                    for (Class<?> pt : pts) {
                        if (pt.getName().endsWith(".FrameData")) {
                            hasFrameData = true;
                            break;
                        }
                    }
                    if (!hasFrameData) continue;
                    Object[] args = new Object[pts.length + 1];
                    System.arraycopy(pts, 0, args, 0, pts.length);
                    args[pts.length] = new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            sLastManualClickMs = System.currentTimeMillis();
                        }
                    };
                    try {
                        XposedHelpers.findAndHookMethod(utilCls, m.getName(), args);
                        hookedCount++;
                    } catch (Throwable ignored) {
                    }
                }
            }

            Class<?> pdmCls = XposedHelpers.findClassIfExists(
                    "com.hihonor.gameassistant.buoywindow.manager.PerformanceDataManager", cl);
            if (pdmCls != null) {
                for (String cleanupName : new String[] { "F", "L" }) {
                    try {
                        Method cm = pdmCls.getDeclaredMethod(cleanupName);
                        if (cm.getReturnType() == void.class) {
                            XposedHelpers.findAndHookMethod(pdmCls, cleanupName, new XC_MethodHook() {
                                @Override protected void beforeHookedMethod(MethodHookParam param) { sInAutoCleanup = true; }
                                @Override protected void afterHookedMethod(MethodHookParam param) { sInAutoCleanup = false; }
                            });
                        }
                    } catch (Throwable ignored) {
                    }
                }
            }
            XposedBridge.log(TAG + "hookUserClickTracker installed (" + hookedCount + " click handlers)");
        } catch (Throwable t) {
            XposedBridge.log(TAG + "hookUserClickTracker err: " + t);
        }
    }

    private void hookNeverDisableOurSwitches(final ClassLoader cl) {
        String[] beanClasses = new String[] {
                "com.hihonor.gameassistant.buoywindow.bean.FrameData",
                "com.hihonor.gameassistant.basewindow.bean.FrameData",
                "com.hihonor.gameassistant.db.entity.FrameEntity"
        };
        for (String cn : beanClasses) {
            try {
                Class<?> cls = XposedHelpers.findClassIfExists(cn, cl);
                if (cls == null) continue;
                XposedHelpers.findAndHookMethod(cls, "setDisable", boolean.class, new XC_MethodHook() {
                    @Override
                    protected void beforeHookedMethod(MethodHookParam param) {
                        try {
                            Object ft = XposedHelpers.callMethod(param.thisObject, "getFrameType");
                            if ("FrameRateEnhance".equals(ft) || "ImageEnhance".equals(ft)
                                    || "HDR".equals(ft) || "PhantomStabilization".equals(ft)) {
                                param.args[0] = Boolean.FALSE;
                            }
                        } catch (Throwable ignored) {}
                    }
                });
                XposedHelpers.findAndHookMethod(cls, "isDisable", new XC_MethodHook() {
                    @Override
                    protected void afterHookedMethod(MethodHookParam param) {
                        try {
                            Object ft = XposedHelpers.callMethod(param.thisObject, "getFrameType");
                            if ("FrameRateEnhance".equals(ft) || "ImageEnhance".equals(ft)
                                    || "HDR".equals(ft) || "PhantomStabilization".equals(ft)) {
                                param.setResult(Boolean.FALSE);
                            }
                        } catch (Throwable ignored) {}
                    }
                });
            } catch (Throwable ignored) {}
        }
    }

    private String readBridgeValue(Context ctx, String key, String defVal) {
        synchronized (FILE_LOCK) {
            try {
                File dir = (ctx != null) ? ctx.getFilesDir()
                        : new File("/data/user/0/" + TARGET_PKG + "/files");
                File conf = new File(dir, CONF_NAME);
                if (!conf.exists()) return defVal;
                BufferedReader br = new BufferedReader(
                        new InputStreamReader(new FileInputStream(conf), StandardCharsets.UTF_8));
                String line;
                String prefix = key + "=";
                while ((line = br.readLine()) != null) {
                    if (line.startsWith(prefix)) {
                        br.close();
                        return line.substring(prefix.length()).trim();
                    }
                }
                br.close();
            } catch (Throwable ignored) {}
            return defVal;
        }
    }

    private void updateBridgeConfig(Context ctx, String key, String value, String pkgName) {
        synchronized (FILE_LOCK) {
            try {
                File dir = (ctx != null) ? ctx.getFilesDir()
                        : new File("/data/user/0/" + TARGET_PKG + "/files");
                if (!dir.exists()) dir.mkdirs();
                File conf = new File(dir, CONF_NAME);
                Map<String, String> map = new TreeMap<>();
                if (conf.exists()) {
                    BufferedReader br = new BufferedReader(
                            new InputStreamReader(new FileInputStream(conf), StandardCharsets.UTF_8));
                    String line;
                    while ((line = br.readLine()) != null) {
                        line = line.trim();
                        if (line.isEmpty() || line.startsWith("#")) continue;
                        int eq = line.indexOf('=');
                        if (eq > 0) map.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
                    }
                    br.close();
                }
                map.put(key, value);
                if (pkgName != null && !pkgName.isEmpty() && !"__global__".equals(pkgName)) {
                    map.put("last_pkg", pkgName);
                }
                map.put("updated_ms", String.valueOf(System.currentTimeMillis()));

                File tmp = new File(dir, CONF_NAME + ".tmp");
                OutputStreamWriter w = new OutputStreamWriter(
                        new FileOutputStream(tmp), StandardCharsets.UTF_8);
                w.write("# TB710 GPP/SGSR/HDR Bridge Config (auto-synced)\n");
                for (Map.Entry<String, String> e : map.entrySet()) {
                    w.write(e.getKey() + "=" + e.getValue() + "\n");
                }
                w.flush();
                w.close();
                tmp.renameTo(conf);
                XposedBridge.log(TAG + "Saved " + key + "=" + value);
            } catch (Throwable t) {
                XposedBridge.log(TAG + "updateBridgeConfig err: " + t);
            }
        }
    }

    private void invokeTwoArgCallback(Object cb) {
        if (cb == null) return;
        try {
            XposedHelpers.callMethod(cb, "invoke", Boolean.TRUE, Integer.valueOf(0));
            return;
        } catch (Throwable ignored) {}
        try {
            for (Method m : cb.getClass().getMethods()) {
                if (m.getParameterTypes().length == 2
                        && !Modifier.isStatic(m.getModifiers())
                        && m.getDeclaringClass() != Object.class) {
                    m.setAccessible(true);
                    m.invoke(cb, Boolean.TRUE, Integer.valueOf(0));
                    return;
                }
            }
        } catch (Throwable ignored) {}
    }

    private void hookGUEServiceUtil(final ClassLoader cl, final DexLocator loc) {
        Class<?> gueCls = null;
        if (loc != null && !loc.gueCls.isEmpty()) gueCls = XposedHelpers.findClassIfExists(loc.gueCls, cl);
        if (gueCls == null) gueCls = XposedHelpers.findClassIfExists("com.hihonor.gameassistant.server.util.GUEServiceUtil", cl);
        if (gueCls == null) gueCls = XposedHelpers.findClassIfExists("vr0", cl);
        if (gueCls == null) return;

        final Class<?> targetCls = gueCls;
        for (Method m : targetCls.getDeclaredMethods()) {
            final String name = m.getName();
            final Class<?>[] pts = m.getParameterTypes();
            final Class<?> ret = m.getReturnType();

            if (pts.length == 0 && ret == boolean.class) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, new XC_MethodHook() {
                        @Override protected void beforeHookedMethod(MethodHookParam p) { p.setResult(Boolean.TRUE); }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
            if (pts.length == 2 && pts[0] == Context.class && pts[1] == String.class
                    && ret.getName().endsWith(".FrameFeatures")) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, Context.class, String.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            resolveContext(cl, (Context) param.args[0]);
                            trackGamePkg((String) param.args[1]);
                            try {
                                Object ff = XposedHelpers.newInstance(ret);
                                XposedHelpers.callMethod(ff, "setSupportFrameRate", Boolean.TRUE);
                                XposedHelpers.callMethod(ff, "setSupportGraphics", Boolean.TRUE);
                                XposedHelpers.callMethod(ff, "setSupportFrameRateLinkGame", Boolean.FALSE);
                                param.setResult(ff);
                            } catch (Throwable ignored) {}
                        }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
            if (pts.length == 1 && pts[0] == String.class
                    && ret.getName().endsWith(".FrameRateAndGraphicSupportV2Bean")) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, String.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            trackGamePkg((String) param.args[0]);
                            try {
                                Object bean = XposedHelpers.newInstance(ret);
                                XposedHelpers.callMethod(bean, "setSupport", Integer.valueOf(0));
                                param.setResult(bean);
                            } catch (Throwable ignored) {}
                        }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
            if (pts.length == 2 && pts[0] == Context.class && pts[1] == String.class && ret == void.class) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, Context.class, String.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            resolveContext(cl, (Context) param.args[0]);
                            trackGamePkg((String) param.args[1]);
                            try {
                                for (Field f : targetCls.getDeclaredFields()) {
                                    if (f.getType().getName().endsWith("IFeaturesMutExclusiveService")) {
                                        f.setAccessible(true);
                                        Object mutSvc = f.get(null);
                                        if (mutSvc != null) {
                                            for (Method mm : mutSvc.getClass().getMethods()) {
                                                Class<?>[] mpts = mm.getParameterTypes();
                                                if (mpts.length == 1 && (mpts[0] == boolean.class || mpts[0] == Boolean.class)
                                                        && mm.getReturnType() == void.class) {
                                                    mm.invoke(mutSvc, Boolean.FALSE);
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                }
                            } catch (Throwable ignored) {}
                            param.setResult(null);
                        }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
            if (pts.length == 3 && pts[0] == String.class && pts[1] == Integer.class && ret == void.class) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, String.class, Integer.class, pts[2], new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            String pkg = (String) param.args[0];
                            Object cb = param.args[2];
                            Context ctx = resolveContext(cl, null);
                            trackGamePkg(pkg);
                            if (isRecentManualClick()) {
                                updateBridgeConfig(ctx, "frc." + pkg, "1", pkg);
                                showToast(ctx, "已开启高通硬件超帧（可在左侧「帧画」页调倍率）");
                            }
                            invokeTwoArgCallback(cb);
                            param.setResult(null);
                        }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
            if (pts.length == 2 && pts[0] == String.class && pts[1] == Boolean.class && ret == boolean.class) {
                try {
                    XposedHelpers.findAndHookMethod(targetCls, name, String.class, Boolean.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            String pkg = (String) param.args[0];
                            Context ctx = resolveContext(cl, null);
                            trackGamePkg(pkg);
                            if (isRecentManualClick()) {
                                updateBridgeConfig(ctx, "frc." + pkg, "0", pkg);
                                showToast(ctx, "已关闭高通硬件超帧");
                            }
                            param.setResult(Boolean.TRUE);
                        }
                    });
                } catch (Throwable ignored) {}
                continue;
            }
        }

        String openSrName = (loc != null && !loc.gueOpenSr.isEmpty()) ? loc.gueOpenSr
                : (targetCls.getName().contains(".") ? "p" : "s");
        String closeSrName = (loc != null && !loc.gueCloseSr.isEmpty()) ? loc.gueCloseSr
                : (targetCls.getName().contains(".") ? "e" : "g");
        try {
            XposedHelpers.findAndHookMethod(targetCls, openSrName, String.class, new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam param) {
                    String pkg = (String) param.args[0];
                    Context ctx = resolveContext(cl, null);
                    trackGamePkg(pkg);
                    if (isRecentManualClick()) {
                        updateBridgeConfig(ctx, "sr." + pkg, "1", pkg);
                        showToast(ctx, "已开启 SGSR 超分（可在左侧「帧画」页调锐化）");
                    }
                    param.setResult(Boolean.TRUE);
                }
            });
            XposedHelpers.findAndHookMethod(targetCls, closeSrName, String.class, new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam param) {
                    String pkg = (String) param.args[0];
                    Context ctx = resolveContext(cl, null);
                    trackGamePkg(pkg);
                    if (isRecentManualClick()) {
                        updateBridgeConfig(ctx, "sr." + pkg, "0", pkg);
                        showToast(ctx, "已关闭 SGSR 超分");
                    }
                    param.setResult(Boolean.TRUE);
                }
            });
        } catch (Throwable ignored) {}
    }

    private void hookDisplayServiceHdr(final ClassLoader cl, final DexLocator loc) {
        final Class<?> dsCls = XposedHelpers.findClassIfExists(
                "com.hihonor.gameassistant.server.service.DisplayService", cl);
        if (dsCls == null) return;

        ArrayList<String> hdrSupportNames = new ArrayList<>();
        if (loc != null && !loc.dsIsHdr.isEmpty()) hdrSupportNames.add(loc.dsIsHdr);
        if (!hdrSupportNames.contains("i5")) hdrSupportNames.add("i5");
        if (!hdrSupportNames.contains("E6")) hdrSupportNames.add("E6");
        for (String mName : hdrSupportNames) {
            try {
                Method m = dsCls.getDeclaredMethod(mName, String.class);
                if (m.getReturnType() == boolean.class) {
                    XposedHelpers.findAndHookMethod(dsCls, mName, String.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            trackGamePkg((String) param.args[0]);
                            param.setResult(Boolean.TRUE);
                        }
                    });
                    break;
                }
            } catch (Throwable ignored) {}
        }

        for (Method m : dsCls.getDeclaredMethods()) {
            Class<?>[] pts = m.getParameterTypes();
            if (pts.length == 2 && pts[0] == Context.class && pts[1] == String.class
                    && m.getReturnType() == boolean[].class) {
                try {
                    XposedHelpers.findAndHookMethod(dsCls, m.getName(), Context.class, String.class, new XC_MethodHook() {
                        @Override
                        protected void afterHookedMethod(MethodHookParam param) {
                            Context ctx = resolveContext(cl, (Context) param.args[0]);
                            String pkg = (String) param.args[1];
                            trackGamePkg(pkg);
                            Object res = param.getResult();
                            boolean[] arr = (res instanceof boolean[] && ((boolean[]) res).length >= 2)
                                    ? (boolean[]) res : new boolean[] { false, false };
                            String curHdr = readBridgeValue(ctx, "hdr." + pkg, "0");
                            arr[1] = !("0".equals(curHdr) || curHdr.isEmpty());
                            param.setResult(arr);
                        }
                    });
                } catch (Throwable ignored) {}
            }
        }

        ArrayList<String> hdrSetNames = new ArrayList<>();
        if (loc != null && !loc.dsSetHdr.isEmpty()) hdrSetNames.add(loc.dsSetHdr);
        if (!hdrSetNames.contains("A6")) hdrSetNames.add("A6");
        if (!hdrSetNames.contains("R7")) hdrSetNames.add("R7");
        for (String mName : hdrSetNames) {
            try {
                Method m = dsCls.getDeclaredMethod(mName, Context.class, String.class, boolean.class);
                if (m.getReturnType() == void.class) {
                    XposedHelpers.findAndHookMethod(dsCls, mName, Context.class, String.class, boolean.class, new XC_MethodHook() {
                        @Override
                        protected void beforeHookedMethod(MethodHookParam param) {
                            resolveContext(cl, (Context) param.args[0]);
                            trackGamePkg((String) param.args[1]);
                            boolean open = Boolean.TRUE.equals(param.args[2]);
                            boolean isMain = (Looper.myLooper() == Looper.getMainLooper());
                            // Works reliably across Kotlin coroutine threads for BOTH open=true and open=false!
                            if (!sInAutoCleanup && (isRecentManualClick() || open || isMain)) {
                                switchToFrameTab();
                            }
                            param.setResult(null);
                        }
                    });
                    break;
                }
            } catch (Throwable ignored) {}
        }
    }

    @SuppressWarnings("unchecked")
    private void hookGetPerformanceResp(final ClassLoader cl) {
        final Class<?> respCls = XposedHelpers.findClassIfExists(
                "com.hihonor.gameassistant.net.resp.GetPerformanceResp", cl);
        if (respCls == null) return;
        try {
            XposedHelpers.findAndHookMethod(respCls, "getFunctionalSupport", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    Object res = param.getResult();
                    ArrayList<String> list = new ArrayList<>();
                    if (res instanceof List) {
                        for (Object item : (List<?>) res) {
                            if (item instanceof String) list.add((String) item);
                        }
                    }
                    if (!list.contains("FrameRateEnhance")) list.add("FrameRateEnhance");
                    if (!list.contains("ImageEnhance")) list.add("ImageEnhance");
                    if (!list.contains("HDR")) list.add("HDR");
                    if (!list.contains("PhantomStabilization")) list.add("PhantomStabilization");
                    param.setResult(list);
                }
            });
            XposedHelpers.findAndHookMethod(respCls, "getInCompatibleV2", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    Object res = param.getResult();
                    if (!(res instanceof List)) return;
                    ArrayList<Object> filtered = new ArrayList<>();
                    for (Object item : (List<?>) res) {
                        try {
                            Object fs = XposedHelpers.callMethod(item, "getFunctionalSupport");
                            if ("FrameRateEnhance".equals(fs) || "ImageEnhance".equals(fs)
                                    || "SmartFrameInterpolation".equals(fs) || "HDR".equals(fs)
                                    || "PhantomStabilization".equals(fs)) continue;
                        } catch (Throwable ignored) {}
                        filtered.add(item);
                    }
                    param.setResult(filtered);
                }
            });
        } catch (Throwable ignored) {}
    }
}
