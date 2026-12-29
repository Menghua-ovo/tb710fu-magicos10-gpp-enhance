# Changelog

## v1.2.0 (2026-12-29)
- **原生 C ARM64 拦截 `AMediaCodec`（打通 PiliPlus `libmpv.so` 与荣耀视频 `HnAVFoundation`）**：
  - 新增 16 KB 自包含 freestanding ARM64 原生库 `bin/libtb710_vpp_ndk.so`（随 APK 内真 4KB 页对齐 `ZIP_STORED` 打包并同步 overlay 挂载），仅在受 LSPosed 作用域保护的 NDK 视频播放器进程内按需加载（严禁游戏加载）；
  - 采用零代码段篡改的 ELF GOT/PLT Hook（安全兼容 CFI/PAC/BTI/W^X）拦截 `AMediaCodec_configure`、`AMediaCodec_queueInputBuffer`、`AMediaCodec_flush`、`AMediaCodec_delete`，通过 `Surface` / `Activity.onResume` 零副作用补扫 + C 层轻量守望线程（命中后自动退出）动态接管 `libmpv.so` / `libalita*.so`，绝不 Hook `System.loadLibrary`/`Runtime.nativeLoad` 避免破坏 Flutter `JNI_OnLoad` 的 `ClassLoader` 解析。
- **视频 1.5× / 2.0× 倍速播放运行时动态自动旁路 FRC 防掉帧**：
  - Java `VideoVppHook` 与 NDK `libtb710_vpp_ndk.so` 双端同步监测 `operating-rate` 与 B 帧安全 `maxPtsUs` 滑动送帧速率 `Δpts/Δwall`（8 帧 / 300ms 窗口，起播 1.0s / seek 0.4s 缓冲防误触 + 2 窗口防抖，并覆盖 Android 11+ BlockModel `MediaCodec$QueueRequest` 与 `dequeueOutputBuffer`）；
  - 检测到 1.5× / 2.0× 倍速自动通过 `setParameters` 动态下发 `FRC_MODE_OFF` 避免管线过载掉帧（保留 AIS 超分），降回 1.0× 自动热切恢复 `FRC_MODE_SMOOTH_MOTION`。
- **根治 `gppservice` / `vppservice` 高负载 `DestroySurfaceKHR → disconnect` teardown 竞态死锁（零游戏注入）**：
  - 在运行于 `gppservice` 进程内的 `bin/libMotionEngine.so` 新增 `gpp_teardown_watchdog`（通过 GOT 拦截 `libgppvppgfrcplussession.so` 且按返回地址 `LR` 精准限定目标函数，提供 `vendor.gpp.deadlock_guard` 开关）：
    1. 将 `VppComponent::processFlush_l` / `processReconfig_l` / `processDrainDone_l` 三处无超时 `condition_variable::wait` 升级为 `1200ms` 硬超时 `pthread_cond_timedwait`（正常 5–30ms 零延迟返回，死锁时自动置位完成标志安全逃生并打 `ALOGW` 日志）；
    2. 为 `VppComponent::flushsync()` 中持有互斥锁忙等 OBD 队列清空的无限自旋循环加入 `1ms` 锁礼让防饥饿 + `800ms` 死锁安全脱困。
- **KSU WebUI 全面重构与 ChronoEngine 同款「一键深度体检」**：
  - 「TB710FU 实测甜点一键套用」提至首屏最顶部，并新增控制中心快捷磁贴一键添加按钮（`cmd statusbar add-tile`，不打乱已有排序）；
  - 彻底合并原割裂的「默认游戏名单」与「单游戏独立控制」为统一游戏管理面板，明确标示 `侧边栏覆盖中` 并提供一键「重置覆盖」按钮（高级纯文本编辑折叠收纳）；
  - 新增 **10 项一键深度体检与自愈修复**（覆盖底层挂载、桥接权限、LSPosed 作用域、核心进程、系统刷新率锁 60Hz 检测、省电模式、全局插帧暂停提醒、侧边栏覆盖冲突、VPP/NDK 双链路、SELinux 与死锁护航状态）。

## v1.1.4 (2026-12-29)
- **彻底修复游戏开 HDR「变糊 / 白底 UI 爆白可读性差 / 颜色偏脏」**：重写 `src/sgsr/sgsr_motion_engine.c` 为全链路 `highp float` (FP32) `Pro GameVisual/HDR` 管线：
  - 反转管线执行顺序：先完成 `highp` 色彩与动态范围映射，最后叠加 SGSR 12-tap 纯净边缘高频细节 `sgsrDeltaY`（带高光防过冲保护），**开 HDR 锐度 100% 不掉**；
  - 废除冲散 SGSR 边缘的 `6.5px` 宽核光晕，替换为 **`1.0px` CAS 风格无光晕微清晰度**（带局部反差防过冲 + 白底 UI 保护）；
  - 废除无上限乘性 `hdrBst` 与暴力线性幂次拉伸，改用 **UI 防爆白感知 S 曲线**（浅灰卡片与浅灰字零漂白）+ **真暗部收敛提亮 (`y < 0.22`)** + **色域软滚降** + **高饱和保护 `(1 - sat²)`**（杜绝荧光黄与偏色）；
  - 同步更新 `FrameVisualPageBuilder.java` 与 KSU WebUI 的 6 档默认标定预设参数表。
- **大幅压降开插帧 + HDR 闪烁感知 & 消除站桩休眠闪屏**：
  - `post-fs-data.sh` 将 `vpp.configstore.xml` 的 `enable_idle_timeout` 设为 `false`，消除静止 1 秒触发 CVP 休眠→唤醒导致的偶发闪烁；
  - 新版 HDR 亮度锚点与原画基准对齐，即使高通 G-FRC 遇场景切换偶发 Bypass 几帧，明暗跳变落差缩小 80% 以上。
- **新增控制中心「全局插帧」快捷磁贴（`GlobalFrcTileService`）与三磁贴实时同步**：
  - 在控制中心提供「全局插帧」总闸门磁贴（与 `视频超分 AIS` / 可选独立 `视频插帧 FRC` 实时联动，跨服务直刷 + `ContentObserver` 监听 + `requestListeningState` 兜底）；
  - 通过 `Settings.Global` + 零开销 1 字节旗标文件联动 `tb710_gpp_guard.sh`（名单缓存 + 单次 `ps | grep -Fxf` 扫描 38ms，0.35s 零额外 CPU 实时热切）：关闭时热停运行中游戏插帧（切回 1×，保留 SGSR 超分与 HDR）并自动记忆暂停视频 VPP FRC；开启时一键无缝恢复，并与 KSU WebUI 顶部总开关双向同步；
  - `service.sh` 补齐冷重启 CE 就绪后一次性重置桥接进程逻辑，根治 MagicOS 10 前排自定义磁贴冷启动早绑定卡 `UNAVAILABLE` 问题。
- **视频 VPP 边界缺陷修复与稳健性加固**：
  - 修复 `VideoVppHook.readBatteryTempC()` 在普通非 root 视频应用内读取 `/sys/class/power_supply/battery/temp` 触发 SELinux 拒绝而固定兜底 `30.0°C` 的问题，改为优先读取免权限粘性广播 `Intent.ACTION_BATTERY_CHANGED` (`BatteryManager.EXTRA_TEMPERATURE / 10f`)，实机恢复真实电池温控熔断；
  - `post-fs-data.sh` 第 8 步 `/system_ext/app` overlay 挂载增加 `[ -f /system_ext/app/TB710GPPBridge/TB710GPPBridge.apk ]` 软重启幂等判重；
  - 对齐 `GameAssistantHook` 加载日志版本号为 `v1.1.4`，并在 WebUI / README 补充倍速观看建议临时关闭「全局插帧」的防掉帧提示。

## v1.1.3 (2026-12-29)
- **彻底摆脱 metamodule 依赖 + 与主线 `/product/app` 零竞态**：删除模块内 `system/` 目录，桥接 APK 迁至 `files/TB710GPPBridge.apk`，由 `post-fs-data.sh` 第 8 步以纯内存只读 `overlay` 自主挂载至 `/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk`；原生 `ksud 3.3.1`（无 `magic_mount_rs`）与有 metamodule 设备 100% 通用，零弹窗、0 条 SELinux AVC。
- **消除假阳性 `lsp_sync=OK`**：`tb710_sync_lsp_scope.sh` 新增 `--require-mounted` 真实挂载校验与 `--preinstall` 预注册模式。
- **高通原生视频 VPP 实机硬件并发验真**：TB710FU 实机 `c2.qti.avc.decoder` + `libqc2vppfilter.so` 压测证实 `1280x720@30fps -> 2560x1440@60fps`（AIS 2× AI 超分 + CVP FRC 2× 光流补帧并发，`60 -> 112` 帧）。
- **遥测与文档完善**：WebUI 遥测新增 `pidof media.hwcodec`、默认视频白名单补充 `com.example.piliplus`、统一所有脚本与 `BridgeEntry` 版本号为 `v1.1.3`，并归档完整 C/Java 源码与 ZUXOS v2 只读采集脚本。
## v1.1.2 (2026-12-28)
- **视觉统一（荣耀原厂灰黑橙白风）**：提取荣耀游戏管家原厂色板，将「帧画」页重构为深灰黑卡片底 (`#242426`) + 荣耀活力橙实心标签 (`#FA782D`) + 纯白文字 (`#FFFFFF`)，同步为 6 滑块进度条与 50/50 分屏中线统一橙色。
- **强化单 Pass HDR 着色器算法**：重写 `libMotionEngine.so` 的 `applyStudioVisual()`，彻底去除高光与暗部/对比度互相抵消、将宽核去雾清晰度采样半径扩至 `6.5px`、大幅解放 6 档风格区分度与 6 滑块手感（实机 HDR 验收通过）。
- **新增完整 `README.md`**：详述零注入单 Pass 感知 HDR 与进程内 Vulkan PQ HDR 的架构差异、6 段式着色管线、6 档预设参数表与 50/50 分屏验真方法。
## v1.1.1 (2026-12-28)
- **荣耀游戏管家原生「帧画」独立页**：基于实机 `uiautomator` 布局移除原版「福利」页，在「性能」与「工具」之间原生嵌入「帧画」页（`性能 | 帧画 | 工具`），右侧 72% 游戏画面完全无遮挡、无压暗，废弃旧版居中弹窗。
- **6 档视效预设 + 6 滑块实时精调 + 全局 50/50 分屏**：集成 `默认原画 / 自然 HDR / 鲜艳通透 / 暗区夜视 FPS / 电影青橙 HDR / 暖纸护眼` 与 6 滑块（鲜艳度/暗部提亮/动态对比/色温冷暖/高光柔化/局部清晰）0.35s 实机热切。
- **彻底告别荣耀「来自 PC 工具」安装弹窗**：逆向 `services.jar` 查明 `HwAdbManager` 拦截机制，移除 `customize.sh` / `service.sh` 的 `pm install`，改为 Systemless 挂载桥接 APK。
- **修复荣耀协程线程触发点不开二级菜单的问题**。
## v1.1.0 (2026-12-28)
- **全游戏感知 HDR 引擎**：在单 Pass `libMotionEngine.so` 着色器内融合感知 SDR→HDR 色调映射（4 档预设 + 50/50 分屏对比，支持仅开 HDR 独立运行，零游戏注入）。
- **高通原生视频 VPP 上层接入**：新增 `VideoVppHook` (`MediaCodec.configure` 注入 AIS 2× AI 超分 + CVP FRC 光流补帧 + 50/50 硬件分屏 DEMO)、系统控制中心快捷磁贴 (`视频 AI 超分` / `视频插帧 FRC`) 与 KSU WebUI 独立「视频 VPP 补帧」Tab。
- **原生 libsqlite 自动启用并勾选 LSPosed 作用域**：编译 8.7 KB ARM64 PIE `bin/tb710_lsp_scope`（直接链接系统 `/system/lib64/libsqlite.so`，解决 MagicOS 10 缺失 `sqlite3` 问题），自动启用模块并锁定「荣耀游戏管家 + 30 个视频/浏览器应用」，严禁游戏入列。
## v1.0.0 (2026-12-28)
- 首个 TB710FU (SM8650Q) 移植 MagicOS 10 高通原生超分插帧增强模块发布。
- 纯内存 `tmpfs` (`/mnt/tb710_gpp`) 单文件 `bind-mount`，零改系统分区、零 `persist.*`、全程 SELinux `Enforcing`、零游戏进程注入。
- 现场原字节校验热补丁 `/vendor/lib64/libvppcommon.so` (`soc_id 696 -> 557`) 与 `/system_ext/lib64/libgppvppgfrcplussession.so` (16 处校验)，唤醒 Hexagon HTP v75 G-FRC 硬件插帧。
- 自研单 Pass GLES 3.2 `libMotionEngine.so` (Qualcomm SGSR v1 12-tap `textureGather` + RGB→UBWC NV12 直出)。
- 接入荣耀游戏管家侧边栏桥接 APK (`DexLocator` 抗升级)、KSU WebUI 控制面板与 `tb710_gpp_guard.sh` 动态热切守护。
- 底层预注册 `libqc2vppfilter.so` 于 `video_system_specs.json`，为视频 VPP 做好准备。
