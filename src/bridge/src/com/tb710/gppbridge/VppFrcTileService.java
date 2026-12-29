package com.tb710.gppbridge;

import android.content.ComponentName;
import android.content.Context;
import android.database.ContentObserver;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

public class VppFrcTileService extends TileService {
    private static final Handler MAIN_HANDLER = new Handler(Looper.getMainLooper());
    private static volatile VppFrcTileService sListeningInstance;
    private ContentObserver mObserver;

    @Override
    public void onStartListening() {
        super.onStartListening();
        sListeningInstance = this;
        registerObserver();
        syncTile();
    }

    @Override
    public void onStopListening() {
        unregisterObserver();
        if (sListeningInstance == this) {
            sListeningInstance = null;
        }
        super.onStopListening();
    }

    @Override
    public void onDestroy() {
        unregisterObserver();
        if (sListeningInstance == this) {
            sListeningInstance = null;
        }
        super.onDestroy();
    }

    @Override
    public void onClick() {
        super.onClick();
        boolean cur = Settings.Global.getInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, 1) == 1;
        try {
            Settings.Global.putInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, cur ? 0 : 1);
        } catch (Throwable ignored) {
        }
        syncTile();
    }

    public static void notifyStateChanged(Context ctx) {
        final VppFrcTileService inst = sListeningInstance;
        if (inst != null) {
            if (Looper.myLooper() == Looper.getMainLooper()) {
                inst.syncTile();
            } else {
                MAIN_HANDLER.post(new Runnable() {
                    @Override
                    public void run() {
                        inst.syncTile();
                    }
                });
            }
        }
        if (ctx != null) {
            try {
                Context appCtx = ctx.getApplicationContext();
                TileService.requestListeningState(appCtx, new ComponentName(appCtx, VppFrcTileService.class));
            } catch (Throwable ignored) {
            }
        }
    }

    private void registerObserver() {
        if (mObserver != null) return;
        try {
            mObserver = new ContentObserver(MAIN_HANDLER) {
                @Override
                public void onChange(boolean selfChange) {
                    syncTile();
                }
            };
            getContentResolver().registerContentObserver(
                    Settings.Global.getUriFor(VideoVppHook.KEY_FRC_ENABLE),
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

    private void syncTile() {
        Tile tile = getQsTile();
        if (tile == null) return;
        boolean on = Settings.Global.getInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, 1) == 1;
        tile.setState(on ? Tile.STATE_ACTIVE : Tile.STATE_INACTIVE);
        tile.setLabel("视频插帧 FRC");
        tile.updateTile();
    }
}
