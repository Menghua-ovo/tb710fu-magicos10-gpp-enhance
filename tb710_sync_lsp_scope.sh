#!/system/bin/sh
# TB710FU MagicOS 10 LSPosed Auto-Enable & Scope Sync Helper (v1.1.3)
# Uses bin/tb710_lsp_scope (linked to system /system/lib64/libsqlite.so) so zero external sqlite3 needed.
# Strict guarantee: NEVER puts any game package into LSPosed scope!

MODDIR=${1:-/data/adb/modules/tb710_magicos10_gpp_enhance}
MODE=${2:-auto}
DB=/data/adb/lspd/config/modules_config.db
TOOL="$MODDIR/bin/tb710_lsp_scope"
PKG=com.tb710.gppbridge
CFG_DIR=/data/adb/tb710_gpp_enhance
VPP_WL_FILE="$CFG_DIR/vpp_whitelist.txt"
MOUNTED_APK=/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk

DEFAULT_VPP_PKGS="com.hihonor.hnvideoplayer
com.zui.gallery
com.hihonor.youku.video
tv.danmaku.bili
tv.danmaku.bilibilihd
com.example.piliplus
com.ss.android.ugc.aweme
dev.margbug.mydouyin
com.tencent.qqlive
com.qiyi.video
com.qiyi.video.pad
com.youku.phone
com.smile.gifmaker
com.google.android.youtube
com.twitter.android
xyz.nextalone.nagram
nu.gpu.nagram
nu.gpu.nagramx
org.telegram.messenger
org.telegram.messenger.web
org.thunderdog.challegram
com.pikcloud.pikpak
com.quark.browser
com.android.chrome
com.microsoft.emmx
com.UCMobile
mark.via
com.mxtech.videoplayer.ad
com.mxtech.videoplayer.pro
org.videolan.vlc
com.xingin.xhs"

[ -x "$TOOL" ] || exit 0
[ -f "$DB" ] || exit 0

APK_PATH=""
if [ "$MODE" = "--require-mounted" ]; then
    if [ -f "$MOUNTED_APK" ]; then
        APK_PATH="$MOUNTED_APK"
    else
        echo "apk_not_mounted"
        exit 0
    fi
elif [ "$MODE" = "--preinstall" ]; then
    if [ -f "$MODDIR/files/TB710GPPBridge.apk" ]; then
        APK_PATH="$MOUNTED_APK"
    fi
else
    if [ -f "$MOUNTED_APK" ]; then
        APK_PATH="$MOUNTED_APK"
    elif [ "$(getprop sys.boot_completed)" = "1" ]; then
        APK_PATH=$(pm path "$PKG" 2>/dev/null | head -n 1 | sed 's/^package://')
    fi
    if [ -z "$APK_PATH" ]; then
        APK_PATH=$(find /data/app -maxdepth 3 -path "*${PKG}*/base.apk" 2>/dev/null | head -n 1)
    fi
fi
[ -n "$APK_PATH" ] || { echo "apk_not_found"; exit 0; }

RAW_VPP="$DEFAULT_VPP_PKGS"
if [ -s "$VPP_WL_FILE" ]; then
    RAW_VPP=$(cat "$VPP_WL_FILE" 2>/dev/null)
fi

# Always include com.hihonor.gameassistant + clean video whitelist, strictly excluding game packages
SCOPES="com.hihonor.gameassistant"
for p in $(printf '%s\n' "$RAW_VPP" | tr ',; \t\r' '\n' | grep -E '^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z0-9_]+)+$' | sort -u); do
    case "$p" in
        *miHoYo*|*mihoyo*|*HoYoverse*|*kurogame*|*hypergryph*|*hottagames*|*papegames*|*tmgp.*|*netease.sky*|*netease.dwrg*|*netease.yysl*|com.hihonor.gameassistant|com.tencent.mm|com.tencent.mobileqq)
            continue
            ;;
    esac
    SCOPES="$SCOPES $p"
done

# shellcheck disable=SC2086
"$TOOL" "$DB" "$PKG" "$APK_PATH" $SCOPES
