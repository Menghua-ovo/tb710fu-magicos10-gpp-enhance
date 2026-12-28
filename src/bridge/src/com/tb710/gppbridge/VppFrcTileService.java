package com.tb710.gppbridge;

import android.provider.Settings;
import android.service.quicksettings.Tile;
import android.service.quicksettings.TileService;

public class VppFrcTileService extends TileService {
    @Override
    public void onStartListening() {
        super.onStartListening();
        syncTile();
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

    private void syncTile() {
        Tile tile = getQsTile();
        if (tile == null) return;
        boolean on = Settings.Global.getInt(getContentResolver(), VideoVppHook.KEY_FRC_ENABLE, 1) == 1;
        tile.setState(on ? Tile.STATE_ACTIVE : Tile.STATE_INACTIVE);
        tile.setLabel("视频插帧 FRC");
        tile.updateTile();
    }
}
