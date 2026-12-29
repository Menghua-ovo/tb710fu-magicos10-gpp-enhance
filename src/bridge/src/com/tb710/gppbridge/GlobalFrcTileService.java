package com.tb710.gppbridge;

import android.database.ContentObserver;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

/**
 * TB710FU Quick Settings master switch: "全局插帧" (v1.1.4).
 * - Writes Settings.Global (`tb710_global_frc_enable`) AND a 1-byte flag file
 *   (`/data/user/0/com.tb710.gppbridge/files/global_frc.flag`) watched by
 *   `tb710_gpp_guard.sh` (0.35s zero-CPU hot-switch for running games!).
 * - When turned OFF: pauses game G-FRC (1x, keeping SGSR + HDR intact) AND
 *   remembers & pauses video VPP FRC (and immediately syncs VppFrcTileService UI).
 * - When turned ON: restores game G-FRC per-game/global multiplier AND restores
 *   the remembered video VPP FRC state (and immediately syncs VppFrcTileService UI).
 */
public class GlobalFrcTileService extends TileService {
    public static final String KEY_GLOBAL_FRC = "tb710_global_frc_enable";
    public static final String KEY_PREV_VPP_FRC = "tb710_global_frc_prev_vpp";
    private static final String FLAG_NAME = "global_frc.flag";
    private static final Handler MAIN_HANDLER = new Handler(Looper.getMainLooper());
    private ContentObserver mObserver;

    @Override
    public void onStartListening() {
        super.onStartListening();
        registerObserver();
        boolean on = isGlobalFrcOn();
        writeFlagFile(on);
        syncTile(on);
    }

    @Override
    public void onStopListening() {
        unregisterObserver();
        super.onStopListening();
    }

    @Override
    public void onDestroy() {
        unregisterObserver();
        super.onDestroy();
    }

    @Override
    public void onClick() {
        super.onClick();
        boolean cur = isGlobalFrcOn();
        boolean next = !cur;
        try {
            if (!next) {
                int curVpp = Settings.Global.getInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, 1);
                Settings.Global.putInt(getContentResolver(), KEY_PREV_VPP_FRC, curVpp);
                Settings.Global.putInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, 0);
            } else {
                int prevVpp = Settings.Global.getInt(getContentResolver(), KEY_PREV_VPP_FRC, 1);
                Settings.Global.putInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, prevVpp != 0 ? 1 : 0);
            }
            Settings.Global.putInt(getContentResolver(), KEY_GLOBAL_FRC, next ? 1 : 0);
        } catch (Throwable ignored) {
        }
        writeFlagFile(next);
        syncTile(next);
        VppFrcTileService.notifyStateChanged(this);
    }

    private void registerObserver() {
        if (mObserver != null) return;
        try {
            mObserver = new ContentObserver(MAIN_HANDLER) {
                @Override
                public void onChange(boolean selfChange) {
                    boolean on = isGlobalFrcOn();
                    writeFlagFile(on);
                    syncTile(on);
                }
            };
            getContentResolver().registerContentObserver(
                    Settings.Global.getUriFor(KEY_GLOBAL_FRC),
                    false,
                    mObserver);
        } catch (Throwable ignored) {
            mObserver = null;
        }
    }

    private void unregisterObserver() {
        if (mObserver == null) return;
        try {
            getContentResolver().unregisterContentObserver(mObserver);
        } catch (Throwable ignored) {
        }
        mObserver = null;
    }

    private boolean isGlobalFrcOn() {
        return Settings.Global.getInt(getContentResolver(), KEY_GLOBAL_FRC, 1) != 0;
    }

    private void writeFlagFile(boolean on) {
        try {
            File dir = getFilesDir();
            if (dir != null && !dir.exists()) {
                dir.mkdirs();
            }
            if (dir == null) return;
            File tmp = new File(dir, FLAG_NAME + ".tmp");
            File dst = new File(dir, FLAG_NAME);
            FileOutputStream fos = new FileOutputStream(tmp);
            fos.write((on ? "1\n" : "0\n").getBytes(StandardCharsets.UTF_8));
            fos.flush();
            fos.close();
            tmp.setReadable(true, false);
            tmp.renameTo(dst);
            dst.setReadable(true, false);
        } catch (Throwable ignored) {
        }
    }

    private void syncTile(boolean on) {
        Tile tile = getQsTile();
        if (tile == null) return;
        tile.setState(on ? Tile.STATE_ACTIVE : Tile.STATE_INACTIVE);
        tile.setLabel("全局插帧");
        if (Build.VERSION.SDK_INT >= 29) {
            tile.setSubtitle(on ? "游戏+视频已开" : "已暂停");
        }
        tile.updateTile();
    }
}
