#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR + HDR + VPP Enhance (v1.1.4) - uninstall.sh
# 纯净零残留卸载：绝不触碰主线模块 tb710_magicos10_aio 及任何系统分区文件。

PKG=com.tb710.gppbridge
CFG_DIR=/data/adb/tb710_gpp_enhance
TMP_ROOT=/mnt/tb710_gpp

# 1. 停止守护与 gppservice 并还原纯内存运行属性
if [ -f "$TMP_ROOT/guard.pid" ]; then
    _old=$(cat "$TMP_ROOT/guard.pid" 2>/dev/null)
    [ -n "$_old" ] && kill "$_old" 2>/dev/null || true
fi
pkill -f tb710_gpp_guard.sh 2>/dev/null || true
stop vendor.gppservice 2>/dev/null || true

setprop vendor.gpp.frc.enable 0x11 2>/dev/null || true
setprop vendor.gpp.create_frc_extension 0 2>/dev/null || true
setprop vendor.gpp.sgsr.enable 0 2>/dev/null || true
setprop vendor.gpp.hdr.enable 0 2>/dev/null || true
setprop vendor.gpp.hdr.params "" 2>/dev/null || true
setprop vendor.gpp.maxw 0 2>/dev/null || true
setprop vendor.gpp.maxh 0 2>/dev/null || true
setprop vendor.gpp.dynamic.settings.enable 0 2>/dev/null || true
setprop debug.vpp.frc.game.ext.mbi 0 2>/dev/null || true

# 2. 清理持久化配置、视频 VPP Settings 与游戏管家桥接文件（绝不碰游戏管家自身数据库）
rm -rf "$CFG_DIR" 2>/dev/null || true
rm -f /data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf \
      /data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf.tmp \
      /data/user/0/com.hihonor.gameassistant/files/tb710_hook_cache.conf \
      /data/user/0/com.hihonor.gameassistant/files/tb710_hook_cache.conf.tmp 2>/dev/null || true
am force-stop com.hihonor.gameassistant 2>/dev/null || true

for _k in tb710_global_frc_enable tb710_global_frc_prev_vpp \
          tb710_vpp_initialized tb710_vpp_ais_enable tb710_vpp_frc_enable \
          tb710_vpp_frc_interp tb710_vpp_frc_level tb710_vpp_allow_60_frc \
          tb710_vpp_demo_split tb710_vpp_scope_mode tb710_vpp_temp_limit \
          tb710_vpp_whitelist; do
    settings delete global "$_k" >/dev/null 2>&1 || true
done

# 3. 卸载无图标桥接 APK（LSPosed 在卸载时自动清理其模块记录）
pm uninstall "$PKG" >/dev/null 2>&1 || true
