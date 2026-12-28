#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR Enhance (v1.0) - service.sh
# 首行 cd / 避免持有 /data 目录句柄影响关机卸载
cd /

MODDIR=${0%/*}
PKG=com.tb710.gppbridge
TMP_ROOT=/mnt/tb710_gpp

_tries=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$_tries" -lt 90 ]; do
    sleep 2
    _tries=$((_tries + 1))
done
sleep 3

if [ "$(getprop ro.tb710.gpp.active)" != "1" ]; then
    exit 0
fi

# 兜底安装无图标桥接 APK（例如 Recovery 刷入场景）并确保 LSPosed 单包作用域
if ! pm path "$PKG" >/dev/null 2>&1 && [ -f "$MODDIR/TB710FU_GPP_Bridge.apk" ]; then
    if pm install -r "$MODDIR/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1; then
        sleep 2
        _apk_path=$(pm path "$PKG" 2>/dev/null | head -n 1 | sed 's/^package://')
        if [ -n "$_apk_path" ] && [ -x /system/bin/sqlite3 ] && [ -f /data/adb/lspd/config/modules_config.db ]; then
            /system/bin/sqlite3 /data/adb/lspd/config/modules_config.db <<SQLEOF >/dev/null 2>&1 || true
PRAGMA busy_timeout=2000;
BEGIN IMMEDIATE;
INSERT OR IGNORE INTO modules (module_pkg_name, apk_path, enabled, auto_include)
VALUES ('$PKG', '$_apk_path', 1, 0);
UPDATE modules SET enabled=1, apk_path='$_apk_path' WHERE module_pkg_name='$PKG';
DELETE FROM scope WHERE mid=(SELECT mid FROM modules WHERE module_pkg_name='$PKG')
  AND app_pkg_name != 'com.hihonor.gameassistant';
INSERT OR IGNORE INTO scope (mid, app_pkg_name, user_id)
SELECT mid, 'com.hihonor.gameassistant', 0 FROM modules WHERE module_pkg_name='$PKG';
COMMIT;
SQLEOF
        fi
    fi
fi

# 拷贝守护脚本至纯内存 tmpfs 后后台运行（不占用模块目录句柄）
if [ -f "$MODDIR/tb710_gpp_guard.sh" ] && [ -d "$TMP_ROOT" ]; then
    cp -f "$MODDIR/tb710_gpp_guard.sh" "$TMP_ROOT/tb710_gpp_guard.sh"
    chmod 0755 "$TMP_ROOT/tb710_gpp_guard.sh"
    nohup /system/bin/sh "$TMP_ROOT/tb710_gpp_guard.sh" >/dev/null 2>&1 &
fi
