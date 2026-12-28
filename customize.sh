#!/system/bin/sh
ui_print "=============================================="
ui_print " TB710FU MagicOS 10 高通原生超分/插帧/HDR/VPP"
ui_print " 版本: v1.1.0 (零改分区 · 零游戏注入)"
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
chmod 0755 "$MODPATH"/*.sh "$MODPATH/bin/tb710_lsp_scope" 2>/dev/null || true
chmod 0644 "$MODPATH/bin/libMotionEngine.so" "$MODPATH/files/gppservice.policy" 2>/dev/null || true

# 2. 初始化持久化用户配置目录（升级覆盖保留用户配置）
CFG_DIR=/data/adb/tb710_gpp_enhance
mkdir -p "$CFG_DIR" 2>/dev/null || true

if [ ! -f "$CFG_DIR/global.conf" ]; then
    cat > "$CFG_DIR/global.conf" <<'EOF'
# TB710FU GPP + SGSR + HDR 全局默认配置
# interp_mult: 对外直观倍率 1=1x(仅超分) 2=2x(推荐) 3=3x 4=4x
# base_fps: 游戏原生帧率 30 / 45 / 60 / 72
# sgsr_mode: 0=关闭(双线性) 1=均衡(1.6) 2=锐利(2.4 推荐默认)
# hdr_mode: 0=关闭 1=自然HDR 2=炫彩HDR 3=影院对比 4=分屏A/B
target_w=2560
target_h=1600
sgsr_mode=2
interp_mult=2
base_fps=60
maxfps=120
hdr_mode=0
EOF
    chmod 0644 "$CFG_DIR/global.conf"
    ui_print "- Initialized default global config (2560x1600, 2x 60->120fps, SGSR Sharp)."
else
    if ! grep -q '^hdr_mode=' "$CFG_DIR/global.conf" 2>/dev/null; then
        echo "hdr_mode=0" >> "$CFG_DIR/global.conf"
    fi
fi

if [ ! -f "$CFG_DIR/per_app.conf" ]; then
    cat > "$CFG_DIR/per_app.conf" <<'EOF'
# 单游戏独立精确覆盖配置（由 KSU WebUI 管理）
# 格式: <pkg>|<frc 0/1>|<sr 0/1>|<mult 0=继承/1/2/3/4>|<res 0=继承/native/2240x1400/2560x1600/3200x2000>|<sgsr -1=继承/0/1/2>|<hdr -1=继承/0/1/2/3/4>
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

if [ ! -f "$CFG_DIR/vpp_whitelist.txt" ]; then
    cat > "$CFG_DIR/vpp_whitelist.txt" <<'VWLEOF'
com.hihonor.hnvideoplayer
com.zui.gallery
com.hihonor.youku.video
tv.danmaku.bili
tv.danmaku.bilibilihd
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
com.xingin.xhs
VWLEOF
    chmod 0644 "$CFG_DIR/vpp_whitelist.txt"
    ui_print "- Initialized curated video VPP whitelist (30 media/browser apps, 0 games)."
fi

# 3. 静默安装无图标统一桥接 APK（零弹窗）+ 自动授权磁贴 + 自动启用并勾选 LSPosed 作用域
PKG=com.tb710.gppbridge
if [ "$(getprop sys.boot_completed)" = "1" ]; then
    if [ -f "$MODPATH/TB710FU_GPP_Bridge.apk" ]; then
        ui_print "- Installing headless GPP & VPP Bridge APK silently..."
        if pm install -r -g "$MODPATH/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1 \
            || pm install -r "$MODPATH/TB710FU_GPP_Bridge.apk" >/dev/null 2>&1; then
            ui_print "  Bridge APK v1.1.0 installed OK!"
            pm grant "$PKG" android.permission.WRITE_SECURE_SETTINGS >/dev/null 2>&1 || true
        else
            ui_print "  [Warn] APK install deferred; service.sh will retry on boot."
        fi
    fi

    ui_print "- Auto-enabling LSPosed module & syncing scope (GameAssistant + Video apps, 0 games)..."
    _res=$("$MODPATH/tb710_sync_lsp_scope.sh" "$MODPATH" 2>&1 || true)
    if [ -n "$_res" ]; then
        ui_print "  LSPosed sync: $_res"
    else
        ui_print "  [Info] LSPosed scope will finish syncing on next boot."
    fi
fi

ui_print "----------------------------------------------"
ui_print " [完成] 请重启平板激活 v1.1.0 全部功能："
ui_print " 1) 游戏内点击/长按荣耀游戏管家 HDR 图标（或长按超帧/画质）"
ui_print "    直接弹出暗黑磨砂三级热切浮窗（HDR/倍率/SGSR 1秒热切）"
ui_print " 2) 视频 VPP AIS 2x + FRC 已自动启用并勾选视频作用域"
ui_print " 3) KSU WebUI 新增视频 VPP 独立控制与实时解码命中日志"
ui_print "----------------------------------------------"
