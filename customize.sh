#!/system/bin/sh
ui_print "=============================================="
ui_print " TB710FU MagicOS 10 高通原生超分插帧增强 (v1.0)"
ui_print " GPU SGSR v1 超分 + HTP v75 G-FRC 硬件插帧并发"
ui_print " 游戏内 1 秒双向热切 · 抗升级零注入侧边栏桥接"
ui_print "=============================================="

# 1. 严格机型与底层二进制防误刷门禁
_dev=$(getprop ro.product.device 2>/dev/null)
_vdev=$(getprop ro.product.vendor.device 2>/dev/null)
if [ "$_dev" != "TB710FU" ] && [ "$_vdev" != "TB710FU" ]; then
    abort "! 仅支持联想 TB710FU（当前机型: ${_dev:-unknown}/${_vdev:-unknown}），已中止防误刷。"
fi

if [ ! -f /vendor/lib64/libvppcommon.so ] \
    || [ ! -f /system_ext/lib64/libgppvppgfrcplussession.so ] \
    || [ ! -f /system_ext/bin/gppservice ]; then
    abort "! 未检测到 MagicOS 10 高通 VPP/GPP 原生组件，请确认系统底包匹配。"
fi

ui_print "- Setting script & binary permissions..."
chmod 0755 "$MODPATH"/*.sh 2>/dev/null || true
chmod 0644 "$MODPATH/bin/libMotionEngine.so" "$MODPATH/files/gppservice.policy" 2>/dev/null || true

# 2. 初始化持久化用户配置目录（升级覆盖保留用户配置）
CFG_DIR=/data/adb/tb710_gpp_enhance
mkdir -p "$CFG_DIR" 2>/dev/null || true

if [ ! -f "$CFG_DIR/global.conf" ]; then
    cat > "$CFG_DIR/global.conf" <<'EOF'
# TB710FU GPP + SGSR 全局默认配置
# interp_mult: 对外直观倍率 1=1x(仅超分) 2=2x(推荐) 3=3x 4=4x
# base_fps: 游戏原生帧率 30 / 45 / 60 / 72
# sgsr_mode: 0=关闭(双线性) 1=均衡(1.6) 2=锐利(2.4 推荐默认)
target_w=2560
target_h=1600
sgsr_mode=2
interp_mult=2
base_fps=60
maxfps=120
EOF
    chmod 0644 "$CFG_DIR/global.conf"
    ui_print "- Initialized default global config (2560x1600, 2x 60->120fps, SGSR Sharp)."
fi

if [ ! -f "$CFG_DIR/per_app.conf" ]; then
    cat > "$CFG_DIR/per_app.conf" <<'EOF'
# 单游戏独立精确覆盖配置（由 KSU WebUI 管理，空值表示继承全局）
# 格式: <pkg>|<frc 0/1>|<sr 0/1>|<mult 0=继承/1/2/3/4>|<res 0=继承/native/2240x1400/2560x1600/3200x2000>|<sgsr -1=继承/0/1/2>|<hdr 0/1>
EOF
    chmod 0644 "$CFG_DIR/per_app.conf"
fi

if [ ! -f "$CFG_DIR/game_whitelist.txt" ]; then
    cat > "$CFG_DIR/game_whitelist.txt" <<'WLEOF'
# TB710FU MagicOS 10 精选 60 帧二游/开放世界名单（与荣耀游戏管家侧边栏动态双向联动）
# 每行一个包名，绝不向任何游戏进程注入代码
com.hypergryph.endfield
com.hypergryph.endfield.bilibili
com.gryphline.endfield.gp
com.miHoYo.Yuanshen
com.miHoYo.ys.bilibili
com.miHoYo.GenshinImpact
com.miHoYo.hkrpg
com.miHoYo.hkrpg.bilibili
com.HoYoverse.hkrpgoversea
com.hottagames.yh
com.hottagames.yh.laohu
com.hottagames.yh.bilibili
com.hottagames.yh.tap
com.miHoYo.Nap
com.miHoYo.Nap.bilibili
com.HoYoverse.Nap
com.kurogame.mingchao
com.kurogame.mingchao.bilibili
com.kurogame.wutheringwaves.global
com.netease.yyslscn
com.netease.yysls
com.papegames.infinitynikki
com.papegames.lysk.cn
com.netease.sky
com.netease.dwrg
com.hypergryph.arknights
com.miHoYo.enterprise.NGHSoD
com.kurogame.haru.hero
com.shenlan.m.reverse1999
com.hero.dna.gf
com.dragonli.projectsnow.lhm
com.Sunborn.SnqxExilium
WLEOF
    chmod 0644 "$CFG_DIR/game_whitelist.txt"
    ui_print "- Initialized curated 60fps game whitelist."
fi

# 3. 安装无桌面图标、永久抗游戏助手升级的桥接 APK，并单事务锁定 LSPosed 作用域仅限 com.hihonor.gameassistant
PKG=com.tb710.gppbridge
_apk_ok=0
if [ "$(getprop sys.boot_completed)" = "1" ]; then
    if [ -f "$MODPATH/TB710FU_GPP_Bridge.apk" ]; then
        ui_print "- Installing headless GameAssistant bridge APK (no launcher icon)..."
        if pm install -r "$MODPATH/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1; then
            _apk_ok=1
            ui_print "  Bridge APK installed OK!"
        else
            ui_print "  [Warn] APK install deferred; service.sh will retry on boot."
        fi
    fi

    if [ -x /system/bin/sqlite3 ] && [ -f /data/adb/lspd/config/modules_config.db ]; then
        [ "$_apk_ok" = "1" ] && sleep 2
        _apk_path=$(pm path "$PKG" 2>/dev/null | head -n 1 | sed 's/^package://')
        if [ -n "$_apk_path" ]; then
            ui_print "- Configuring LSPosed scope (com.hihonor.gameassistant ONLY, 0 game injection)..."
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
            ui_print "  LSPosed single-package scope locked OK!"
        fi
    fi
fi

ui_print "----------------------------------------------"
ui_print " [完成] 请重启平板激活全部功能："
ui_print " 1) 游戏内侧滑荣耀游戏管家：超帧/画质增强均支持"
ui_print "    1 秒无感热切，HDR 预留位与幻影稳帧已就绪"
ui_print " 2) KernelSU WebUI：双组倍率联动、分辨率预设、"
ui_print "    单游戏精确覆盖与实时状态遥测"
ui_print "----------------------------------------------"
