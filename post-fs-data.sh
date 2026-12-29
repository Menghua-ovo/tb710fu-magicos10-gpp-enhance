#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR + HDR + VPP Enhance (v1.1.4) - post-fs-data.sh
# 严格零 sleep、单一纯内存 tmpfs (/mnt/tb710_gpp) 单文件 bind-mount、现场原厂字节严格校验热补丁、
# 绝不写 persist.*、绝不改动任何系统分区、绝不触碰主线模块 tb710_magicos10_aio。

MODDIR=${0%/*}
TMP_ROOT=/mnt/tb710_gpp
LOG_FILE="$TMP_ROOT/status.log"
CFG_DIR=/data/adb/tb710_gpp_enhance
WL_FILE="$CFG_DIR/game_whitelist.txt"

RP=""
for _cand in /data/adb/ksu/bin/resetprop /sbin/resetprop /system/bin/resetprop; do
    if [ -x "$_cand" ]; then
        RP="$_cand"
        break
    fi
done
[ -z "$RP" ] && RP=resetprop

mkdir -p "$TMP_ROOT" 2>/dev/null || true
if ! mountpoint -q "$TMP_ROOT" 2>/dev/null; then
    mount -t tmpfs -o size=24m,mode=0755 tmpfs "$TMP_ROOT" 2>/dev/null || exit 0
fi

: > "$LOG_FILE"
log() {
    echo "$1" >> "$LOG_FILE"
}
log "start=$(date +%s 2>/dev/null || echo 0)"

patch_4b() {
    _file="$1"
    _off="$2"
    _exp="$3"
    _new="$4"
    _oct="$5"
    _cur=$(dd if="$_file" bs=1 skip="$_off" count=4 2>/dev/null | od -An -tx1 | tr -d ' \n\r\t')
    if [ "$_cur" = "$_new" ]; then
        return 0
    fi
    if [ "$_cur" != "$_exp" ]; then
        log "patch_mismatch(off=$_off exp=$_exp got=$_cur)"
        return 1
    fi
    printf "$_oct" | dd of="$_file" bs=1 seek="$_off" conv=notrunc 2>/dev/null
    _chk=$(dd if="$_file" bs=1 skip="$_off" count=4 2>/dev/null | od -An -tx1 | tr -d ' \n\r\t')
    if [ "$_chk" != "$_new" ]; then
        log "patch_verify_fail(off=$_off exp=$_new got=$_chk)"
        return 1
    fi
    return 0
}

# ==================================================================
# 1. /vendor/lib64/libvppcommon.so (offset 0x9738: SM8650Q soc_id=696 -> 557)
# ==================================================================
OK_VPP_SO=0
SRC_VPP_SO=/vendor/lib64/libvppcommon.so
DST_VPP_SO="$TMP_ROOT/libvppcommon.so"
if [ -f "$SRC_VPP_SO" ]; then
    cp -f "$SRC_VPP_SO" "$DST_VPP_SO" 2>/dev/null
    if patch_4b "$DST_VPP_SO" 38712 f403002a b4458052 '\264\105\200\122'; then
        chmod 0644 "$DST_VPP_SO" 2>/dev/null || true
        chown 0:0 "$DST_VPP_SO" 2>/dev/null || true
        chcon u:object_r:vendor_file:s0 "$DST_VPP_SO" 2>/dev/null || true
        if mount --bind "$DST_VPP_SO" "$SRC_VPP_SO" 2>/dev/null; then
            OK_VPP_SO=1
            log "vpp_so=ok"
        else
            log "vpp_so=mount_fail"
        fi
    fi
else
    log "vpp_so=missing"
fi

# ==================================================================
# 2. /vendor/etc/configstore/vpp.configstore.xml
# ==================================================================
OK_VPP_XML=0
SRC_VPP_XML=/vendor/etc/configstore/vpp.configstore.xml
DST_VPP_XML="$TMP_ROOT/vpp.configstore.xml"
if [ -f "$SRC_VPP_XML" ]; then
    cat > "$DST_VPP_XML" <<'XMLEOF'
<?xml version="1.0" encoding="UTF-8"?>
<CapabilityStore version="1">
    <namespace name="vpp">
        <capability key="default_config" value="false"/>
        <capability key="disable_dynamic_hal" value="false"/>
        <capability key="enable" value="true"/>
        <capability key="enable_idle_timeout" value="false"/>
        <capability key="idle_timeout_ms" value="1000"/>
    </namespace>
</CapabilityStore>
XMLEOF
    chmod 0644 "$DST_VPP_XML" 2>/dev/null || true
    chown 0:0 "$DST_VPP_XML" 2>/dev/null || true
    chcon u:object_r:vendor_configs_file:s0 "$DST_VPP_XML" 2>/dev/null || true
    if mount --bind "$DST_VPP_XML" "$SRC_VPP_XML" 2>/dev/null; then
        OK_VPP_XML=1
        log "vpp_xml=ok"
    else
        log "vpp_xml=mount_fail"
    fi
else
    log "vpp_xml=missing"
fi

# ==================================================================
# 3. /vendor/etc/media_pineapple/video_system_specs.json (注册 libqc2vppfilter.so)
# ==================================================================
OK_VPP_JSON=0
SRC_JSON=/vendor/etc/media_pineapple/video_system_specs.json
DST_JSON="$TMP_ROOT/video_system_specs.json"
if [ -f "$SRC_JSON" ] && [ -f /vendor/lib64/libqc2vppfilter.so ]; then
    if grep -q '"libqc2vppfilter.so"' "$SRC_JSON" 2>/dev/null; then
        OK_VPP_JSON=1
        log "vpp_json=already_present"
    else
        awk '
        BEGIN { inserted = 0 }
        {
            if (!inserted && $0 ~ /"libqc2vsrfilter\.so"/) {
                if ($0 ~ /,[ \t]*$/) {
                    print $0
                    print "            \"libqc2vppfilter.so\","
                } else {
                    sub(/[ \t]*$/, ",")
                    print $0
                    print "            \"libqc2vppfilter.so\""
                }
                inserted = 1
            } else {
                print $0
            }
        }
        ' "$SRC_JSON" > "$DST_JSON" 2>/dev/null
        if [ -s "$DST_JSON" ] && grep -q '"libqc2vppfilter.so"' "$DST_JSON" 2>/dev/null; then
            chmod 0644 "$DST_JSON" 2>/dev/null || true
            chown 0:0 "$DST_JSON" 2>/dev/null || true
            chcon u:object_r:vendor_configs_file:s0 "$DST_JSON" 2>/dev/null || true
            if mount --bind "$DST_JSON" "$SRC_JSON" 2>/dev/null; then
                OK_VPP_JSON=1
                log "vpp_json=ok"
            else
                log "vpp_json=mount_fail"
            fi
        else
            log "vpp_json=patch_fail"
        fi
    fi
else
    log "vpp_json=skipped"
fi

# ==================================================================
# 4. /system_ext/lib64/libgppvppgfrcplussession.so (16 处 ARM64 校验热补丁)
# ==================================================================
OK_SESS=0
SRC_SESS=/system_ext/lib64/libgppvppgfrcplussession.so
DST_SESS="$TMP_ROOT/libgppvppgfrcplussession.so"
if [ -f "$SRC_SESS" ]; then
    cp -f "$SRC_SESS" "$DST_SESS" 2>/dev/null
    _p_ok=1
    patch_4b "$DST_SESS" 105568 01010054 1f2003d5 '\037\040\003\325' || _p_ok=0
    patch_4b "$DST_SESS" 126816 c8020034 1f2003d5 '\037\040\003\325' || _p_ok=0
    patch_4b "$DST_SESS" 126824 610f0054 680f0054 '\150\017\000\124' || _p_ok=0
    patch_4b "$DST_SESS" 130068 69000054 60000054 '\140\000\000\124' || _p_ok=0
    patch_4b "$DST_SESS" 130100 ec979f1a ec079f1a '\354\007\237\032' || _p_ok=0
    patch_4b "$DST_SESS" 135140 49030054 40030054 '\100\003\000\124' || _p_ok=0
    patch_4b "$DST_SESS" 135264 e8979f1a e8079f1a '\350\007\237\032' || _p_ok=0
    patch_4b "$DST_SESS" 138544 89020054 80020054 '\200\002\000\124' || _p_ok=0
    patch_4b "$DST_SESS" 138644 e8979f1a e8079f1a '\350\007\237\032' || _p_ok=0
    patch_4b "$DST_SESS" 188728 68d20139 7fd20139 '\177\322\001\071' || _p_ok=0
    patch_4b "$DST_SESS" 201056 49010054 0a000014 '\012\000\000\024' || _p_ok=0
    patch_4b "$DST_SESS" 201372 a9008052 49008052 '\111\000\200\122' || _p_ok=0
    patch_4b "$DST_SESS" 201524 49008052 09008052 '\011\000\200\122' || _p_ok=0
    patch_4b "$DST_SESS" 212828 09010054 00010054 '\000\001\000\124' || _p_ok=0
    patch_4b "$DST_SESS" 212880 ef979f1a ef079f1a '\357\007\237\032' || _p_ok=0
    patch_4b "$DST_SESS" 212888 c9feff54 c0feff54 '\300\376\377\124' || _p_ok=0

    if [ "$_p_ok" = "1" ]; then
        chmod 0644 "$DST_SESS" 2>/dev/null || true
        chown 0:0 "$DST_SESS" 2>/dev/null || true
        chcon u:object_r:system_lib_file:s0 "$DST_SESS" 2>/dev/null || true
        if mount --bind "$DST_SESS" "$SRC_SESS" 2>/dev/null; then
            OK_SESS=1
            log "sess_so=ok(16_patches)"
        else
            log "sess_so=mount_fail"
        fi
    else
        rm -f "$DST_SESS" 2>/dev/null || true
        log "sess_so=sig_mismatch_aborted"
    fi
else
    log "sess_so=missing"
fi

# ==================================================================
# 5. /system_ext/lib64/libMotionEngine.so (20 KB 单 Pass SGSR v1 + Game HDR 引擎)
# ==================================================================
OK_SGSR=0
SRC_ME=/system_ext/lib64/libMotionEngine.so
DST_ME="$TMP_ROOT/libMotionEngine.so"
if [ -f "$SRC_ME" ] && [ -f "$MODDIR/bin/libMotionEngine.so" ]; then
    cp -f "$MODDIR/bin/libMotionEngine.so" "$DST_ME" 2>/dev/null
    chmod 0644 "$DST_ME" 2>/dev/null || true
    chown 0:0 "$DST_ME" 2>/dev/null || true
    chcon u:object_r:system_lib_file:s0 "$DST_ME" 2>/dev/null || true
    if mount --bind "$DST_ME" "$SRC_ME" 2>/dev/null; then
        OK_SGSR=1
        log "sgsr_hdr_so=ok"
    else
        log "sgsr_hdr_so=mount_fail"
    fi
else
    log "sgsr_hdr_so=missing"
fi

# ==================================================================
# 6. /system_ext/etc/seccomp_policy/gppservice.policy
# ==================================================================
OK_POL=0
SRC_POL=/system_ext/etc/seccomp_policy/gppservice.policy
DST_POL="$TMP_ROOT/gppservice.policy"
if [ -f "$SRC_POL" ] && [ -f "$MODDIR/files/gppservice.policy" ]; then
    cp -f "$MODDIR/files/gppservice.policy" "$DST_POL" 2>/dev/null
    chmod 0644 "$DST_POL" 2>/dev/null || true
    chown 0:0 "$DST_POL" 2>/dev/null || true
    chcon u:object_r:system_file:s0 "$DST_POL" 2>/dev/null || true
    if mount --bind "$DST_POL" "$SRC_POL" 2>/dev/null; then
        OK_POL=1
        log "seccomp_pol=ok"
    else
        log "seccomp_pol=mount_fail"
    fi
else
    log "seccomp_pol=missing"
fi

# ==================================================================
# 7. /system_ext/etc/gpp_app_list (动态同步，原位覆写保 inode)
# ==================================================================
OK_LIST=0
SRC_LIST=/system_ext/etc/gpp_app_list
DST_LIST="$TMP_ROOT/gpp_app_list"
if [ -f "$SRC_LIST" ]; then
    if [ -s "$WL_FILE" ]; then
        tr -d '\r' < "$WL_FILE" 2>/dev/null | grep -v '^[[:space:]]*#' | grep -E '^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z0-9_]+)+$' | sort -u > "$DST_LIST"
    else
        cp -f "$SRC_LIST" "$DST_LIST" 2>/dev/null
    fi
    chmod 0644 "$DST_LIST" 2>/dev/null || true
    chown 0:0 "$DST_LIST" 2>/dev/null || true
    chcon u:object_r:system_file:s0 "$DST_LIST" 2>/dev/null || true
    if mount --bind "$DST_LIST" "$SRC_LIST" 2>/dev/null; then
        OK_LIST=1
        log "app_list=ok($(wc -l < "$DST_LIST" 2>/dev/null | tr -d ' '))"
    else
        log "app_list=mount_fail"
    fi
else
    log "app_list=missing"
fi

# ==================================================================
# 8. /system_ext/app/TB710GPPBridge (纯内存 ro overlay 自挂载，含 lib/arm64/libtb710_vpp_ndk.so，零 metamodule 依赖)
# ==================================================================
OK_BRIDGE=0
OV_SE_APP="$TMP_ROOT/ov_se_app"
if [ -f /system_ext/app/TB710GPPBridge/TB710GPPBridge.apk ]; then
    OK_BRIDGE=1
    log "bridge_apk=already_mounted(/system_ext/app)"
elif [ -d /system_ext/app ] && [ -f "$MODDIR/files/TB710GPPBridge.apk" ]; then
    mkdir -p "$OV_SE_APP/TB710GPPBridge/lib/arm64" 2>/dev/null || true
    cp -f "$MODDIR/files/TB710GPPBridge.apk" "$OV_SE_APP/TB710GPPBridge/TB710GPPBridge.apk" 2>/dev/null
    if [ -f "$MODDIR/bin/libtb710_vpp_ndk.so" ]; then
        cp -f "$MODDIR/bin/libtb710_vpp_ndk.so" "$OV_SE_APP/TB710GPPBridge/lib/arm64/libtb710_vpp_ndk.so" 2>/dev/null
        chmod 0644 "$OV_SE_APP/TB710GPPBridge/lib/arm64/libtb710_vpp_ndk.so" 2>/dev/null || true
    fi
    chmod 0755 "$OV_SE_APP" "$OV_SE_APP/TB710GPPBridge" "$OV_SE_APP/TB710GPPBridge/lib" "$OV_SE_APP/TB710GPPBridge/lib/arm64" 2>/dev/null || true
    chmod 0644 "$OV_SE_APP/TB710GPPBridge/TB710GPPBridge.apk" 2>/dev/null || true
    chown -R 0:0 "$OV_SE_APP" 2>/dev/null || true
    chcon -R u:object_r:system_file:s0 "$OV_SE_APP" 2>/dev/null || true
    if mount -t overlay overlay -o ro,lowerdir="$OV_SE_APP:/system_ext/app" /system_ext/app 2>/dev/null; then
        OK_BRIDGE=1
        log "bridge_apk=ok(/system_ext/app+ndk)"
    else
        log "bridge_apk=mount_fail"
    fi
else
    log "bridge_apk=missing"
fi

# ==================================================================
# 9. 开机早期同步 LSPosed 自动启用与作用域（零 sleep，严格校验实际挂载后再写库）
# ==================================================================
if [ -x "$MODDIR/tb710_sync_lsp_scope.sh" ]; then
    _lsp_out=$("$MODDIR/tb710_sync_lsp_scope.sh" "$MODDIR" --require-mounted 2>&1 || true)
    [ -n "$_lsp_out" ] && log "lsp_sync=$_lsp_out"
fi

GPP_ACTIVE=0
if [ "$OK_VPP_SO" = "1" ] && [ "$OK_VPP_XML" = "1" ] && [ "$OK_SESS" = "1" ] && [ "$OK_SGSR" = "1" ] && [ "$OK_POL" = "1" ] && [ "$OK_LIST" = "1" ]; then
    GPP_ACTIVE=1
fi
"$RP" -n ro.tb710.gpp.active "$GPP_ACTIVE" 2>/dev/null || true
"$RP" -n ro.tb710.vpp_video_ready "$OK_VPP_JSON" 2>/dev/null || true
log "gpp_active=$GPP_ACTIVE vpp_video_ready=$OK_VPP_JSON bridge_apk_ok=$OK_BRIDGE"
chmod 0644 "$LOG_FILE" 2>/dev/null || true
