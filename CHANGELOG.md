# Changelog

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