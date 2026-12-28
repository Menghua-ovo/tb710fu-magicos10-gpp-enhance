#!/system/bin/sh
# TB710FU ZUXOS / MagicOS 10 -> GPP / SGSR / HDR / Video VPP 全量只读采集脚本 (v2)
OUT="/sdcard/tb710_zuxos_probe_v2.txt"
{
  echo "=== 0. TIME & ID & ROOT ENV ==="
  date; id; getenforce 2>/dev/null
  for b in /data/adb/ksud /data/adb/ksu/bin/resetprop /sbin/resetprop /system/bin/sqlite3; do
    [ -e "$b" ] && ls -la "$b" || echo "NO: $b"
  done
  /data/adb/ksud -V 2>/dev/null || magisk -v 2>/dev/null || true
  ls -la /data/adb/metamodule 2>/dev/null || echo "NO_METAMODULE"
  ls -la /data/adb/lspd/config/modules_config.db 2>/dev/null || echo "NO_LSPOSED_DB"
  ls -la /system/lib64/libsqlite.so 2>/dev/null || echo "NO_LIBSQLITE"
  (sleep 0.2 2>/dev/null && echo "float_sleep=ok") || echo "float_sleep=no"

  echo "=== 1. SYSTEM & SOC ==="
  for p in ro.product.model ro.product.device ro.product.vendor.device ro.build.display.id ro.build.version.release ro.build.version.sdk ro.soc.model ro.board.platform ro.boot.product.vendor.sku ro.vendor.qti.soc_name ro.vendor.qti.soc_id; do
    echo "$p=$(getprop "$p")"
  done
  echo "sys_soc_id=$(cat /sys/devices/soc0/soc_id 2>/dev/null)"

  echo "=== 2. LIBGUI GPP HOOK CHECK ==="
  strings /system/lib64/libgui.so 2>/dev/null \
    | grep -iE 'gpp|libgpp|libgppclient|gppservice|frc_extension|createFrcExtension|QtiSurfaceExtension' \
    | sort -u | head -n 50

  echo "=== 3. GPP / VPP / MOTIONENGINE / QNN / ZUX GAME LIBS ==="
  find /system /system_ext /product /vendor /odm -maxdepth 4 2>/dev/null \
    | grep -iE 'gpp|vpp|MotionEngine|QnnHtp|QnnSystem|qc2vpp|qc2vsr|afme|memc|sgsr|vsr|superres|gfrc|hcpfrc|avenhance|zui.*game|zux.*game|legion.*game|game.*enhance' \
    | sort -u | head -n 220

  echo "=== 4. QNN / VPP / GPP BINARY FINGERPRINTS ==="
  strings /vendor/lib64/libQnnHtp.so /vendor/lib64/libQnnSystem.so 2>/dev/null \
    | grep -E '(^|[^0-9])2\.[0-9]{1,2}\.[0-9]+(\.[0-9]+)?' | sort -u | head -n 15
  for f in /vendor/lib64/libvppcommon.so /vendor/bin/vppservice /vendor/lib64/libqc2vppfilter.so /vendor/lib64/libvpplibrary.so \
           /system_ext/bin/gppservice /system_ext/lib64/libgppvppgfrcplussession.so /system_ext/lib64/libMotionEngine.so \
           /system_ext/etc/seccomp_policy/gppservice.policy; do
    if [ -f "$f" ]; then
      ls -lh "$f"
      sha256sum "$f" 2>/dev/null
    else
      echo "MISSING: $f"
    fi
  done
  echo -n "libvppcommon@0x9738: "
  dd if=/vendor/lib64/libvppcommon.so bs=1 skip=38712 count=4 2>/dev/null | od -An -tx1
  echo "--- vpp.configstore.xml ---"
  cat /vendor/etc/configstore/vpp.configstore.xml 2>/dev/null
  echo "--- vppservice AIDL hash ---"
  strings /vendor/bin/vppservice 2>/dev/null | grep -E '^[0-9a-f]{40}$' | sort -u
  echo "--- video_system_specs.json (QC2 plugins context) ---"
  grep -n -C 3 -iE 'vpp|vsr|filter|QC2CodecPlugins' /vendor/etc/media_pineapple/video_system_specs.json 2>/dev/null | head -n 40

  echo "=== 5. GPP / VPP CONFIG, SERVICES, HWCODEC MAPS & PROPS ==="
  cat /system_ext/etc/gpp_app_list 2>/dev/null
  cat /system_ext/etc/init/gppservice.rc 2>/dev/null
  cat /vendor/etc/init/vppservice.rc 2>/dev/null
  service list 2>/dev/null | grep -iE 'vpp|gpp|game|frc|sr'
  ps -ef 2>/dev/null | grep -iE 'gpp|vpp|game|hwcodec|media\.c2' | grep -v grep | head -n 30
  C2PID=$(pidof media.hwcodec 2>/dev/null || pgrep -f 'qti\.media\.c2' | head -n 1)
  echo "media.hwcodec pid=${C2PID:-NONE}"
  [ -n "$C2PID" ] && grep -iE 'qc2|vpp|vsr|filter' "/proc/$C2PID/maps" 2>/dev/null | awk '{print $6}' | sort -u
  getprop | grep -iE 'gpp|vpp|frc|memc|vsr|sgsr|superres|legion.*game|zui.*game' | head -n 50

  echo "=== 6. APP PARTITION MOUNTS & ZUXOS PACKAGES ==="
  mount | grep -E ' /product/app| /system_ext/app| /system_ext/priv-app| /system/app| /vendor/etc/media_'
  ls -laZ /system_ext/app 2>/dev/null | head -n 20
  pm list packages 2>/dev/null | grep -iE 'zui\.game|zux|legion|game|gallery|video|player|bili|pili' | sort
  for pkg in com.zui.game.service com.zui.gallery; do
    if pm path "$pkg" >/dev/null 2>&1; then
      echo "--- $pkg ---"
      pm path "$pkg"
      dumpsys package "$pkg" 2>/dev/null | grep -m 3 -E 'versionCode|versionName'
    fi
  done

  echo "=== 7. DSP / DMA-HEAP / DISPLAY / GPU ==="
  ls -lZ /dev/adsprpc* /dev/fastrpc* /dev/dma_heap/* 2>/dev/null
  dumpsys SurfaceFlinger 2>/dev/null | grep -iE 'GLES:|Vulkan|activeFrameRateMode|peak-refresh-rate' | head -n 15
  dumpsys display 2>/dev/null | grep -iE 'mActiveSfDisplayMode|supportedRefreshRates|mActiveRenderFrameRate' | head -n 10
} > "$OUT" 2>&1
echo "DONE -> $OUT ($(wc -l < "$OUT") lines)"