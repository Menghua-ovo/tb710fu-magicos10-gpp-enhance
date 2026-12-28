# Changelog

## v1.0.0 (2026-12-28)
- 首个 TB710FU (SM8650Q) 移植 MagicOS 10 高通原生超分插帧增强模块发布。
- 纯内存 `tmpfs` (`/mnt/tb710_gpp`) 单文件 `bind-mount`，零改系统分区、零 `persist.*`、全程 SELinux `Enforcing`、零游戏进程注入。
- 现场原字节校验热补丁 `/vendor/lib64/libvppcommon.so` (`soc_id 696 -> 557`) 与 `/system_ext/lib64/libgppvppgfrcplussession.so` (16 处校验)，唤醒 Hexagon HTP v75 G-FRC 硬件插帧。
- 自研单 Pass GLES 3.2 `libMotionEngine.so` (Qualcomm SGSR v1 12-tap `textureGather` + RGB→UBWC NV12 直出)。
- 接入荣耀游戏管家侧边栏桥接 APK (`DexLocator` 抗升级)、KSU WebUI 控制面板与 `tb710_gpp_guard.sh` 动态热切守护。
- 底层预注册 `libqc2vppfilter.so` 于 `video_system_specs.json`，为视频 VPP 做好准备。