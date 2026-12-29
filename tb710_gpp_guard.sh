#!/system/bin/sh
# TB710FU MagicOS 10 GPP + SGSR + Pro GameVisual/HDR Safe Sync Guard (v1.1.4)
# - External user-facing multiplier: 1=1x(OFF), 2=2x, 3=3x, 4=4x
# - Internal Qualcomm enum mapping:  0=1x(OFF), 1=2x, 2=3x, 3=4x
# - Supports 0.35s fast hot-switch for G-FRC, SGSR sharpness (0..4), HDR presets (0..6),
#   and 6-slider + 50/50 split-screen overrides (vendor.gpp.hdr.params)!
# - Supports standalone HDR (even when FRC=0 and SR=0) via lightweight 1x+native+SGSR=0 passthrough!
# - Always locks debug.vpp.frc.game.ext.mbi=0 & vendor.gpp.frc.upscale.ratio=0

cd /
TMP_ROOT="/mnt/tb710_gpp"
CFG_DIR="/data/adb/tb710_gpp_enhance"
GLOBAL_CONF="$CFG_DIR/global.conf"
PER_APP_CONF="$CFG_DIR/per_app.conf"
WL_FILE="$CFG_DIR/game_whitelist.txt"
BRIDGE_CONF="/data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf"
GLOBAL_FRC_FLAG="/data/user/0/com.tb710.gppbridge/files/global_frc.flag"
TRACKED_CACHE="$TMP_ROOT/tracked_pkgs.cache"
APP_LIST="$TMP_ROOT/gpp_app_list"
LOG="$TMP_ROOT/guard.log"
PIDFILE="$TMP_ROOT/guard.pid"

if [ -f "$PIDFILE" ]; then
    OLD=$(cat "$PIDFILE" 2>/dev/null || true)
    [ -n "$OLD" ] && [ "$OLD" != "$$" ] && kill "$OLD" 2>/dev/null || true
fi
echo $$ > "$PIDFILE"

log() {
    echo "$(date '+%H:%M:%S') [GUARD] $*" >> "$LOG"
    _lines=$(wc -l < "$LOG" 2>/dev/null || echo 0)
    if [ "$_lines" -gt 320 ]; then
        tail -n 200 "$LOG" > "$LOG.tmp" 2>/dev/null && mv -f "$LOG.tmp" "$LOG"
    fi
}

get_kv() {
    val=$(grep "^${2}=" "$1" 2>/dev/null | tail -n 1 | cut -d= -f2- | tr -d '\r')
    if [ -n "$val" ]; then echo "$val"; else echo "$3"; fi
}

mult_to_qcom_factor() {
    case "$1" in
        1) echo "0" ;;
        2) echo "1" ;;
        3) echo "2" ;;
        4) echo "3" ;;
        *) echo "1" ;;
    esac
}

get_per_app_line() {
    [ -f "$PER_APP_CONF" ] || return 1
    grep "^${1}|" "$PER_APP_CONF" 2>/dev/null | tail -n 1 | tr -d '\r'
}

# Resolve effective settings for a given pkg:
# Outputs: EFF_FRC EFF_SR EFF_MULT EFF_W EFF_H EFF_SGSR EFF_HDR EFF_HDR_PARAMS
resolve_pkg_settings() {
    _pkg="$1"
    _gw=$(get_kv "$GLOBAL_CONF" "target_w" "2560")
    _gh=$(get_kv "$GLOBAL_CONF" "target_h" "1600")
    _gsgsr=$(get_kv "$GLOBAL_CONF" "sgsr_mode" "2")
    _gmult=$(get_kv "$GLOBAL_CONF" "interp_mult" "2")
    _ghdr=$(get_kv "$GLOBAL_CONF" "hdr_mode" "0")

    EFF_FRC="1"
    EFF_SR="1"
    EFF_MULT="$_gmult"
    EFF_W="$_gw"
    EFF_H="$_gh"
    EFF_SGSR="$_gsgsr"
    EFF_HDR="$_ghdr"
    EFF_HDR_PARAMS=""

    # Layer 1: per_app.conf overrides (WebUI exact per-game tuning)
    _line=$(get_per_app_line "$_pkg" || true)
    if [ -n "$_line" ]; then
        _p_frc=$(echo "$_line" | cut -d'|' -f2)
        _p_sr=$(echo "$_line" | cut -d'|' -f3)
        _p_mult=$(echo "$_line" | cut -d'|' -f4)
        _p_res=$(echo "$_line" | cut -d'|' -f5)
        _p_sgsr=$(echo "$_line" | cut -d'|' -f6)
        _p_hdr=$(echo "$_line" | cut -d'|' -f7)
        [ "$_p_frc" = "0" ] || [ "$_p_frc" = "1" ] && EFF_FRC="$_p_frc"
        [ "$_p_sr" = "0" ] || [ "$_p_sr" = "1" ] && EFF_SR="$_p_sr"
        case "$_p_mult" in
            1|2|3|4) EFF_MULT="$_p_mult" ;;
        esac
        case "$_p_res" in
            native) EFF_W="0"; EFF_H="0" ;;
            2240x1400) EFF_W="2240"; EFF_H="1400" ;;
            2560x1600) EFF_W="2560"; EFF_H="1600" ;;
            3200x2000) EFF_W="3200"; EFF_H="2000" ;;
        esac
        case "$_p_sgsr" in
            0|1|2|3|4) EFF_SGSR="$_p_sgsr" ;;
        esac
        case "$_p_hdr" in
            0|1|2|3|4|5|6) EFF_HDR="$_p_hdr" ;;
        esac
    fi

    # Layer 2: Honor GameAssistant native "帧画" tab & sidebar switches (highest live priority)
    if [ -f "$BRIDGE_CONF" ]; then
        _b_frc=$(get_kv "$BRIDGE_CONF" "frc.$_pkg" "")
        _b_sr=$(get_kv "$BRIDGE_CONF" "sr.$_pkg" "")
        _b_mult=$(get_kv "$BRIDGE_CONF" "mult.$_pkg" "")
        _b_sgsr=$(get_kv "$BRIDGE_CONF" "sgsr.$_pkg" "")
        _b_res=$(get_kv "$BRIDGE_CONF" "res.$_pkg" "")
        _b_hdr=$(get_kv "$BRIDGE_CONF" "hdr.$_pkg" "")
        _b_hdrp=$(get_kv "$BRIDGE_CONF" "hdr_params.$_pkg" "")

        [ "$_b_frc" = "0" ] || [ "$_b_frc" = "1" ] && EFF_FRC="$_b_frc"
        [ "$_b_sr" = "0" ] || [ "$_b_sr" = "1" ] && EFF_SR="$_b_sr"
        case "$_b_mult" in
            1|2|3|4) EFF_MULT="$_b_mult" ;;
        esac
        case "$_b_sgsr" in
            0|1|2|3|4) EFF_SGSR="$_b_sgsr" ;;
        esac
        case "$_b_res" in
            native) EFF_W="0"; EFF_H="0" ;;
            2240x1400) EFF_W="2240"; EFF_H="1400" ;;
            2560x1600) EFF_W="2560"; EFF_H="1600" ;;
            3200x2000) EFF_W="3200"; EFF_H="2000" ;;
        esac
        case "$_b_hdr" in
            0|1|2|3|4|5|6) EFF_HDR="$_b_hdr" ;;
        esac
        if [ -n "$_b_hdrp" ]; then
            echo "$_b_hdrp" | grep -qE '^-?[0-9]+,[0-9]+,-?[0-9]+,-?[0-9]+,[0-9]+,[0-9]+,[01]$' && EFF_HDR_PARAMS="$_b_hdrp"
        fi
    fi
}

collect_all_tracked_pkgs() {
    {
        [ -f "$APP_LIST" ] && cat "$APP_LIST" 2>/dev/null
        [ -f "$WL_FILE" ] && grep -v '^[[:space:]]*#' "$WL_FILE" 2>/dev/null
        [ -f "$PER_APP_CONF" ] && grep -v '^[[:space:]]*#' "$PER_APP_CONF" 2>/dev/null | cut -d'|' -f1
        [ -f "$BRIDGE_CONF" ] && grep -E "^(frc|sr|hdr|hdr_params|mult|sgsr|res)\." "$BRIDGE_CONF" 2>/dev/null \
            | sed 's/^[a-z_]*\.//; s/=.*//'
    } | tr -d '\r' | grep -E '^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z0-9_]+)+$' | sort -u
}

refresh_tracked_cache() {
    collect_all_tracked_pkgs > "$TRACKED_CACHE.tmp" 2>/dev/null
    mv -f "$TRACKED_CACHE.tmp" "$TRACKED_CACHE" 2>/dev/null || true
}

find_running_tracked_game() {
    [ -s "$TRACKED_CACHE" ] || refresh_tracked_cache
    [ -s "$TRACKED_CACHE" ] || return 1
    _hit=$(ps -A -o ARGS= 2>/dev/null | cut -d' ' -f1 | grep -Fxf "$TRACKED_CACHE" | head -n 1)
    if [ -n "$_hit" ]; then
        echo "$_hit"
        return 0
    fi
    return 1
}

# Single boot-time read as fallback when tile flag file has not been created yet
BOOT_GLOBAL_FRC=$(settings get global tb710_global_frc_enable 2>/dev/null | tr -d '\r\n')
[ "$BOOT_GLOBAL_FRC" = "0" ] || BOOT_GLOBAL_FRC="1"

is_global_frc_enabled() {
    if [ -f "$GLOBAL_FRC_FLAG" ]; then
        _gf=$(head -n 1 "$GLOBAL_FRC_FLAG" 2>/dev/null | tr -d ' \r\n')
        [ "$_gf" = "0" ] && echo "0" || echo "1"
    else
        echo "$BOOT_GLOBAL_FRC"
    fi
}

calc_struct_sig() {
    {
        cat "$GLOBAL_CONF" 2>/dev/null
        echo "---1---"
        cat "$PER_APP_CONF" 2>/dev/null
        echo "---2---"
        cat "$WL_FILE" 2>/dev/null
        echo "---3---"
        grep -E "^(frc|sr|hdr|hdr_params|mult|sgsr|res)\.|^last_pkg=" "$BRIDGE_CONF" 2>/dev/null | sort
        echo "---4---"
        is_global_frc_enabled
    } | md5sum | cut -d' ' -f1
}

apply_live_hot_switches() {
    _rpkg="$1"
    resolve_pkg_settings "$_rpkg"

    # (a) Hot-switch SGSR sharpness (next 15 frames)
    if [ "$EFF_SR" = "1" ]; then
        _want_sgsr="$EFF_SGSR"
    else
        _want_sgsr="0"
    fi
    if [ "$(getprop vendor.gpp.sgsr.enable)" != "$_want_sgsr" ]; then
        setprop vendor.gpp.sgsr.enable "$_want_sgsr"
        log "Hot-switched SGSR -> $_want_sgsr for running $_rpkg"
    fi

    # (b) Hot-switch Studio Game Visual/HDR preset & 6-slider params (next 15 frames, ZERO restart!)
    _want_hdr="$EFF_HDR"
    [ -z "$_want_hdr" ] && _want_hdr="0"
    if [ "$(getprop vendor.gpp.hdr.enable)" != "$_want_hdr" ]; then
        setprop vendor.gpp.hdr.enable "$_want_hdr"
        log "Hot-switched HDR -> $_want_hdr for running $_rpkg"
    fi

    _want_hdrp="$EFF_HDR_PARAMS"
    if [ "$(getprop vendor.gpp.hdr.params)" != "$_want_hdrp" ]; then
        setprop vendor.gpp.hdr.params "$_want_hdrp"
        log "Hot-switched HDR params -> ${_want_hdrp:-<preset>} for running $_rpkg"
    fi

    # (c) Hot-switch G-FRC interp.factor via dynamic.settings (next 10 frames, ZERO restart!)
    _gfrc=$(is_global_frc_enabled)
    if [ "$_gfrc" = "0" ]; then
        _want_qfac="0"
        _disp="1x(GLOBAL-PAUSED)"
    elif [ "$EFF_FRC" = "1" ]; then
        _want_qfac=$(mult_to_qcom_factor "$EFF_MULT")
        _disp="${EFF_MULT}x"
    else
        _want_qfac="0"
        _disp="1x(OFF)"
    fi
    if [ "$(getprop vendor.gpp.frc.interp.factor)" != "$_want_qfac" ]; then
        setprop debug.vpp.frc.game.ext.mbi 0
        setprop vendor.gpp.frc.upscale.ratio 0
        setprop vendor.gpp.frc.interp.factor "$_want_qfac"
        log "Hot-switched FRC -> $_disp (qcom_factor=$_want_qfac) for running $_rpkg"
    fi
}

LAST_RAW_SIG=""
APPLIED_STRUCT_SIG=""
LAST_RUN_PKG=""
PENDING=1
IDLE_STREAK=0

refresh_tracked_cache
log "Guard v1.1.4 started (pid=$$, global_frc=$(is_global_frc_enabled))"

while true; do
    sleep 0.35

    RAW_SIG=$(md5sum "$GLOBAL_CONF" "$PER_APP_CONF" "$WL_FILE" "$BRIDGE_CONF" "$GLOBAL_FRC_FLAG" 2>/dev/null | tr '\n' ' ')
    if [ "$RAW_SIG" != "$LAST_RAW_SIG" ]; then
        refresh_tracked_cache
    fi
    RUN_PKG=$(find_running_tracked_game || true)

    if [ "$RAW_SIG" != "$LAST_RAW_SIG" ]; then
        LAST_RAW_SIG="$RAW_SIG"
        if [ -n "$RUN_PKG" ]; then
            apply_live_hot_switches "$RUN_PKG"
        else
            # Fast-path idle sync when user toggles the QS "全局插帧" tile on home screen
            _gfrc_fast=$(is_global_frc_enabled)
            if [ "$_gfrc_fast" = "0" ] && [ "$(getprop vendor.gpp.frc.interp.factor)" != "0" ]; then
                setprop vendor.gpp.frc.interp.factor 0
                log "Fast-paused FRC -> 1x(GLOBAL-PAUSED) via QS tile"
            elif [ "$_gfrc_fast" = "1" ] && [ "$(getprop vendor.gpp.frc.interp.factor)" = "0" ]; then
                _fl_pkg=$(get_kv "$BRIDGE_CONF" "last_pkg" "")
                if [ -n "$_fl_pkg" ]; then
                    resolve_pkg_settings "$_fl_pkg"
                else
                    resolve_pkg_settings "__global__"
                fi
                if [ "$EFF_FRC" = "1" ]; then
                    _fq=$(mult_to_qcom_factor "$EFF_MULT")
                    setprop vendor.gpp.frc.interp.factor "$_fq"
                    log "Fast-resumed FRC -> ${EFF_MULT}x (qcom_factor=$_fq) via QS tile"
                fi
            fi
        fi
        CUR_STRUCT_SIG=$(calc_struct_sig)
        if [ "$CUR_STRUCT_SIG" != "$APPLIED_STRUCT_SIG" ]; then
            PENDING=1
            IDLE_STREAK=0
        fi
    elif [ -n "$RUN_PKG" ] && [ "$RUN_PKG" != "$LAST_RUN_PKG" ]; then
        apply_live_hot_switches "$RUN_PKG"
    fi
    LAST_RUN_PKG="$RUN_PKG"

    if [ "$PENDING" = "1" ]; then
        if [ -n "$RUN_PKG" ]; then
            IDLE_STREAK=0
            continue
        fi

        IDLE_STREAK=$((IDLE_STREAK + 1))
        if [ "$IDLE_STREAK" -lt 5 ]; then
            continue
        fi

        # Active if FRC=1 OR SR=1 OR HDR!=0 (standalone HDR supported!)
        NEW_LIST="$TMP_ROOT/gpp_app_list.new"
        : > "$NEW_LIST"
        ACTIVE_CNT=0
        for p in $(collect_all_tracked_pkgs); do
            resolve_pkg_settings "$p"
            if [ "$EFF_FRC" = "1" ] || [ "$EFF_SR" = "1" ] || [ "$EFF_HDR" != "0" ]; then
                echo "$p" >> "$NEW_LIST"
                ACTIVE_CNT=$((ACTIVE_CNT + 1))
            fi
        done

        OLD_LIST_MD5=$(md5sum "$APP_LIST" 2>/dev/null | cut -d' ' -f1)
        NEW_LIST_MD5=$(md5sum "$NEW_LIST" 2>/dev/null | cut -d' ' -f1)
        LIST_CHANGED=0
        if [ "$OLD_LIST_MD5" != "$NEW_LIST_MD5" ]; then
            cat "$NEW_LIST" > "$APP_LIST"
            LIST_CHANGED=1
        fi
        rm -f "$NEW_LIST"

        L_PKG=$(get_kv "$BRIDGE_CONF" "last_pkg" "")
        if [ -n "$L_PKG" ]; then
            resolve_pkg_settings "$L_PKG"
        else
            resolve_pkg_settings "__global__"
        fi
        MFPS=$(get_kv "$GLOBAL_CONF" "maxfps" "120")
        [ -z "$MFPS" ] && MFPS="120"
        [ "$MFPS" -lt 60 ] 2>/dev/null && MFPS="120"

        if [ -n "$(find_running_tracked_game || true)" ]; then
            IDLE_STREAK=0
            continue
        fi

        setprop debug.vpp.frc.game.ext.mbi 0
        setprop vendor.gpp.frc.upscale.ratio 0

        if [ "$ACTIVE_CNT" -eq 0 ]; then
            stop vendor.gppservice 2>/dev/null || true
            setprop vendor.gpp.frc.enable 0x11
            setprop vendor.gpp.create_frc_extension 0
            setprop vendor.gpp.sgsr.enable 0
            setprop vendor.gpp.hdr.enable 0
            setprop vendor.gpp.hdr.params ""
            log "Applied SAFE-IDLE (0 active games), gppservice stopped"
        else
            setprop vendor.gpp.usecase 0
            setprop vendor.gpp.maxfps "$MFPS"
            setprop vendor.gpp.frc.enable 0x22
            setprop vendor.gpp.create_frc_extension 1
            setprop vendor.gpp.dynamic.settings.enable 1

            if [ "$EFF_SR" = "1" ]; then
                setprop vendor.gpp.maxw "$EFF_W"
                setprop vendor.gpp.maxh "$EFF_H"
                setprop vendor.gpp.sgsr.enable "$EFF_SGSR"
            else
                setprop vendor.gpp.maxw 0
                setprop vendor.gpp.maxh 0
                setprop vendor.gpp.sgsr.enable 0
            fi

            setprop vendor.gpp.hdr.enable "${EFF_HDR:-0}"
            setprop vendor.gpp.hdr.params "${EFF_HDR_PARAMS:-}"

            _gfrc_now=$(is_global_frc_enabled)
            if [ "$_gfrc_now" = "0" ]; then
                QCOM_FAC="0"
                EFF_DISP="1x(GLOBAL-PAUSED)"
            elif [ "$EFF_FRC" = "1" ]; then
                QCOM_FAC=$(mult_to_qcom_factor "$EFF_MULT")
                EFF_DISP="${EFF_MULT}x"
            else
                QCOM_FAC="0"
                EFF_DISP="1x"
            fi
            setprop vendor.gpp.frc.interp.factor "$QCOM_FAC"

            if [ "$LIST_CHANGED" = "1" ] || ! pidof gppservice >/dev/null 2>&1; then
                stop vendor.gppservice 2>/dev/null || true
                sleep 1
                start vendor.gppservice
                RTAG="restarted"
            else
                RTAG="hot-props"
            fi

            log "Applied ACTIVE (${ACTIVE_CNT} games, ${RTAG}, res=${EFF_W}x${EFF_H}, display=${EFF_DISP}, qfac=${QCOM_FAC}, sgsr=${EFF_SGSR}, hdr=${EFF_HDR:-0}, hdrp=${EFF_HDR_PARAMS:-preset}, maxfps=${MFPS})"
        fi

        APPLIED_STRUCT_SIG=$(calc_struct_sig)
        PENDING=0
        IDLE_STREAK=0
    fi
done
