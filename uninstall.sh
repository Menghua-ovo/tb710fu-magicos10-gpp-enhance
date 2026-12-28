#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR Enhance (v1.0) - uninstall.sh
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
setprop vendor.gpp.maxw 0 2>/dev/null || true
setprop vendor.gpp.maxh 0 2>/dev/null || true
setprop vendor.gpp.dynamic.settings.enable 0 2>/dev/null || true
setprop debug.vpp.frc.game.ext.mbi 0 2>/dev/null || true

# 2. 清理持久化配置与荣耀游戏管家私有桥接配置文件（绝不碰游戏管家自身数据库）
rm -rf "$CFG_DIR" 2>/dev/null || true
rm -f /data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf \
      /data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf.tmp \
      /data/user/0/com.hihonor.gameassistant/files/tb710_hook_cache.conf \
      /data/user/0/com.hihonor.gameassistant/files/tb710_hook_cache.conf.tmp 2>/dev/null || true
am force-stop com.hihonor.gameassistant 2>/dev/null || true

# 3. 清理 LSPosed 模块配置并卸载无图标桥接 APK
if [ -x /system/bin/sqlite3 ] && [ -f /data/adb/lspd/config/modules_config.db ]; then
    /system/bin/sqlite3 /data/adb/lspd/config/modules_config.db <<'SQLEOF' >/dev/null 2>&1 || true
PRAGMA busy_timeout=2000;
BEGIN IMMEDIATE;
DELETE FROM scope WHERE mid IN (SELECT mid FROM modules WHERE module_pkg_name='com.tb710.gppbridge');
DELETE FROM modules WHERE module_pkg_name='com.tb710.gppbridge';
COMMIT;
SQLEOF
fi

pm uninstall "$PKG" >/dev/null 2>&1 || true
