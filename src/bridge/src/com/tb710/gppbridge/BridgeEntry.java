package com.tb710.gppbridge;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

/**
 * TB710FU MagicOS 10 Unified Bridge Entry (v1.1.3).
 * - com.hihonor.gameassistant -> GameAssistantHook (native "帧画" sidebar tab, zero-game-injection bridge)
 * - Scoped video player apps  -> VideoVppHook (Qualcomm native VPP AIS 2x + CVP FRC MediaCodec injection)
 * - ZERO game process injection (games are never added to LSPosed scope and are hard-blocked).
 */
public class BridgeEntry implements IXposedHookLoadPackage {
    private static final String PKG_GAME_ASSISTANT = "com.hihonor.gameassistant";

    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) throws Throwable {
        if (lpparam == null || lpparam.packageName == null) {
            return;
        }
        if (PKG_GAME_ASSISTANT.equals(lpparam.packageName)) {
            new GameAssistantHook().handleLoadPackage(lpparam);
        } else {
            new VideoVppHook().handleLoadPackage(lpparam);
        }
    }
}
