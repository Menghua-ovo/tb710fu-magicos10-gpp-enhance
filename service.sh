#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR + HDR + VPP Enhance (v1.2.0) - service.sh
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

# 1. 为纯内存 overlay 挂载的桥接 APK (/system_ext/app/TB710GPPBridge) 授予磁贴权限（零 pm install、零弹窗）
pm grant "$PKG" android.permission.WRITE_SECURE_SETTINGS >/dev/null 2>&1 || true

# 2. 确保 LSPosed 模块启用并锁定精确作用域（仅在真实挂载时写入，GameAssistant + 视频应用，0 游戏）
if [ -x "$MODDIR/tb710_sync_lsp_scope.sh" ]; then
    "$MODDIR/tb710_sync_lsp_scope.sh" "$MODDIR" --require-mounted >/dev/null 2>&1 || true
fi

# 3. 初始化全局插帧总开关 & 首次冷装视频 VPP 默认 Settings.Global（保留用户后续修改）
_gfrc_init=$(settings get global tb710_global_frc_enable 2>/dev/null)
if [ "$_gfrc_init" != "0" ] && [ "$_gfrc_init" != "1" ]; then
    settings put global tb710_global_frc_enable 1 >/dev/null 2>&1 || true
fi
_spd_init=$(settings get global tb710_vpp_speed_bypass 2>/dev/null)
if [ "$_spd_init" != "0" ] && [ "$_spd_init" != "1" ]; then
    settings put global tb710_vpp_speed_bypass 1 >/dev/null 2>&1 || true
fi
if [ "$(getprop ro.tb710.vpp_video_ready)" = "1" ]; then
    _inited=$(settings get global tb710_vpp_initialized 2>/dev/null)
    if [ "$_inited" != "1" ]; then
        _wl_csv="com.hihonor.hnvideoplayer,com.zui.gallery,com.hihonor.youku.video,tv.danmaku.bili,tv.danmaku.bilibilihd,com.example.piliplus,com.ss.android.ugc.aweme,dev.margbug.mydouyin,com.tencent.qqlive,com.qiyi.video,com.qiyi.video.pad,com.youku.phone,com.smile.gifmaker,com.google.android.youtube,com.twitter.android,xyz.nextalone.nagram,nu.gpu.nagram,nu.gpu.nagramx,org.telegram.messenger,org.telegram.messenger.web,org.thunderdog.challegram,com.pikcloud.pikpak,com.quark.browser,com.android.chrome,com.microsoft.emmx,com.UCMobile,mark.via,mark.via.gp,com.mxtech.videoplayer.ad,com.mxtech.videoplayer.pro,org.videolan.vlc,com.xingin.xhs"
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

# 5. 冷重启防前排磁贴早绑定卡灰：待 CE 存储就绪且 SystemUI 完成初建后一次性重置桥接进程，确保首次下拉干净绑定
(
    _ce_t=0
    while [ "$(getprop sys.user.0.ce_available 2>/dev/null)" != "true" ] && [ "$_ce_t" -lt 120 ]; do
        sleep 1
        _ce_t=$((_ce_t + 1))
    done
    sleep 10
    am force-stop "$PKG" >/dev/null 2>&1 || true
) >/dev/null 2>&1 &
