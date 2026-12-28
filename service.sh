#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR + HDR + VPP Enhance (v1.1.0) - service.sh
# 首行 cd / 避免持有 /data 目录句柄影响关机卸载
cd /

MODDIR=${0%/*}
PKG=com.tb710.gppbridge
TMP_ROOT=/mnt/tb710_gpp
CFG_DIR=/data/adb/tb710_gpp_enhance
VPP_WL_FILE="$CFG_DIR/vpp_whitelist.txt"

_tries=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$_tries" -lt 90 ]; do
    sleep 2
    _tries=$((_tries + 1))
done
sleep 3

if [ "$(getprop ro.tb710.gpp.active)" != "1" ]; then
    exit 0
fi

# 1. 静默兜底安装/升级桥接 APK（versionCode < 110 自动覆盖）并授磁贴权限
_need_install=0
if ! pm path "$PKG" >/dev/null 2>&1; then
    _need_install=1
else
    _vc=$(dumpsys package "$PKG" 2>/dev/null | grep -m 1 "versionCode=" | sed 's/.*versionCode=\([0-9]*\).*/\1/')
    [ -z "$_vc" ] && _vc=0
    [ "$_vc" -lt 110 ] 2>/dev/null && _need_install=1
fi

if [ "$_need_install" = "1" ] && [ -f "$MODDIR/TB710FU_GPP_Bridge.apk" ]; then
    pm install -r -g "$MODDIR/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1 \
        || pm install -r "$MODDIR/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1 || true
    sleep 1
fi
pm grant "$PKG" android.permission.WRITE_SECURE_SETTINGS >/dev/null 2>&1 || true

# 2. 确保 LSPosed 模块启用并锁定精确作用域（GameAssistant + 视频应用，0 游戏）
if [ -x "$MODDIR/tb710_sync_lsp_scope.sh" ]; then
    "$MODDIR/tb710_sync_lsp_scope.sh" "$MODDIR" >/dev/null 2>&1 || true
fi

# 3. 首次冷装初始化视频 VPP 默认 Settings.Global（保留用户后续修改）
if [ "$(getprop ro.tb710.vpp_video_ready)" = "1" ]; then
    _inited=$(settings get global tb710_vpp_initialized 2>/dev/null)
    if [ "$_inited" != "1" ]; then
        _wl_csv="com.hihonor.hnvideoplayer,com.zui.gallery,com.hihonor.youku.video,tv.danmaku.bili,tv.danmaku.bilibilihd,com.ss.android.ugc.aweme,dev.margbug.mydouyin,com.tencent.qqlive,com.qiyi.video,com.qiyi.video.pad,com.youku.phone,com.smile.gifmaker,com.google.android.youtube,com.twitter.android,xyz.nextalone.nagram,nu.gpu.nagram,nu.gpu.nagramx,org.telegram.messenger,org.telegram.messenger.web,org.thunderdog.challegram,com.pikcloud.pikpak,com.quark.browser,com.android.chrome,com.microsoft.emmx,com.UCMobile,mark.via,com.mxtech.videoplayer.ad,com.mxtech.videoplayer.pro,org.videolan.vlc,com.xingin.xhs"
        if [ -s "$VPP_WL_FILE" ]; then
            _wl_csv=$(tr -d '\r' < "$VPP_WL_FILE" | grep -v '^[[:space:]]*#' | grep -E '^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z0-9_]+)+$' | tr '\n' ',' | sed 's/,$//')
        fi
        settings put global tb710_vpp_ais_enable 1 >/dev/null 2>&1 || true
        settings put global tb710_vpp_frc_enable 1 >/dev/null 2>&1 || true
        settings put global tb710_vpp_frc_interp 2X >/dev/null 2>&1 || true
        settings put global tb710_vpp_frc_level HIGH >/dev/null 2>&1 || true
        settings put global tb710_vpp_allow_60_frc 0 >/dev/null 2>&1 || true
        settings put global tb710_vpp_demo_split 0 >/dev/null 2>&1 || true
        settings put global tb710_vpp_scope_mode whitelist >/dev/null 2>&1 || true
        settings put global tb710_vpp_temp_limit 45 >/dev/null 2>&1 || true
        settings put global tb710_vpp_whitelist "$_wl_csv" >/dev/null 2>&1 || true
        settings put global tb710_vpp_initialized 1 >/dev/null 2>&1 || true
    fi
fi

# 4. 拷贝守护脚本至纯内存 tmpfs 后后台运行（不占用模块目录句柄）
if [ -f "$MODDIR/tb710_gpp_guard.sh" ] && [ -d "$TMP_ROOT" ]; then
    cp -f "$MODDIR/tb710_gpp_guard.sh" "$TMP_ROOT/tb710_gpp_guard.sh"
    chmod 0755 "$TMP_ROOT/tb710_gpp_guard.sh"
    nohup /system/bin/sh "$TMP_ROOT/tb710_gpp_guard.sh" >/dev/null 2>&1 &
fi
