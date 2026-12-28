# Changelog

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