# TB710FU MagicOS 10 高通原生超分插帧与 HDR/VPP 增强模块 (`v1.1.3`)

专为 **联想拯救者 Y700 四代 / TB710FU（SM8650Q `pineapple`，移植 MagicOS 10）** 打造的纯内存系统级画质与帧率增强模块。

---

## 核心特性总览

1. **零游戏进程注入 · 纯硬件并发管线**
   - **GPU 超分**：自研 22 KB 单 Pass GLES 3.2 `libMotionEngine.so`（Qualcomm SGSR v1 12-tap `textureGather` + 边缘自适应锐化 + UBWC NV12 直出），支持 `原生 1:1 / 2240×1400 / 2560×1600 / 3200×2000`。
   - **HTP 硬件插帧**：通过纯内存 `bind-mount` 唤醒高通 Hexagon HTP v75 原生 G-FRC（`libvppcommon.so` `soc_id=696→557` + `libgppvppgfrcplussession.so` 16 处校验热补丁），支持 `1× / 2× / 3× / 4×` 游戏内实时热切。
   - **绝对安全底线**：永不向任何游戏进程注入代码/Hook/LSPosed 作用域；永不改动系统分区；永不写 `persist.*`；全程保持 SELinux **`Enforcing`**。

2. **荣耀游戏管家原生「帧画」独立页（零遮挡 · 原厂灰黑橙白视觉）**
   - 直接移除荣耀游戏管家原版「福利」页，在左侧栏 **`性能`** 与 **`工具`** 之间原生嵌入独立 **`帧画`** 页。
   - 保持荣耀侧边栏原生宽度，**右侧约 72% 游戏画面完全无遮挡、无黑幕压暗**，调色与分屏实时所见即所得。
   - 视觉配色 100% 对齐荣耀原厂侧边栏：**深灰黑卡片底（`#242426`）+ 荣耀活力橙高亮标签（`#FA782D`）+ 纯白文字（`#FFFFFF`）**。
   - 内置免升级失效的 `DexLocator` 自动扫描器，抗荣耀游戏管家版本更新。

3. **高通原生 VPP 视频 AI 超分与光流补帧（实机并发验真）**
   - 在 `video_system_specs.json` 注册本机原厂 `libqc2vppfilter.so`，通过作用域严格限定的 `MediaCodec` 桥接为硬解视频注入 **AIS 2× AI 超分** + **CVP FRC 光流补帧（2×/3×/4×）** + **50/50 硬件分屏 DEMO**。
   - **TB710FU 实机压测数据**（`c2.qti.avc.decoder` 输入 `1280×720@30fps`）：
     - 仅 AIS 2×：`1280×720` → **`2560×1440`**（`60 → 59` 帧）；
     - 仅 FRC 2×：`1280×720@30fps` → **`1280×720@60fps`**（`60 → 114` 帧）；
     - **AIS 2× + FRC 2× 并发**：`1280×720@30fps` → **`2560×1440@60fps`**（`60 → 112` 帧）。
   - 提示：标准 Android Java `MediaCodec + Surface` 播放器（如 B 站官方、抖音、YouTube、腾讯视频、爱奇艺、MX Player、Chrome/Edge 浏览器等）自动命中；基于 C NDK `AMediaCodec` / ByteBuffer 的播放器（如 `mpv` / `PiliPlus`、`HnAVFoundationPlayer`）将在后续版本评估原生 C++ 侧拦截适配。
   - 配备系统控制中心快捷磁贴（`视频 AI 超分` / `视频光流补帧`）、电池温控熔断保护与 KSU WebUI 实时命中日志。

4. **零 metamodule 依赖纯内存自挂载 + 零安装弹窗 + 自动启用并勾选 LSPosed 作用域**
   - 桥接 APK 存放于模块 `files/TB710GPPBridge.apk`，由 `post-fs-data.sh` 通过纯内存只读 `overlay` 自主挂载至 **`/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk`**（零 `pm install`、彻底告别荣耀「来自 PC 工具」弹窗、不依赖 `magic_mount_rs`、原生 `ksud 3.x` 开箱即用、且与主线模块 `/product/app` 等挂载完全零冲突）。
   - 内置基于系统 `/system/lib64/libsqlite.so` 的轻量二进制 `bin/tb710_lsp_scope`，开机严格校验 `/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk` 真实存在后再自动在 LSPosed 中启用模块并勾选作用域（严禁任何游戏入列）。

---

## 全游戏感知 HDR 与视效引擎详解（`Studio GameHDR v1.1.2`）

### 1. 架构定位：零注入单 Pass 感知色调映射 vs 进程内注入式 PQ HDR

| 对比维度 | 进程内 Vulkan Hook（如 ChronoEngine） | 本模块 `libMotionEngine.so` 零注入管线 |
| :--- | :--- | :--- |
| 注入方式 | 向游戏进程内部注入 `.so` 劫持 Vulkan Swapchain | **零游戏注入**，在系统 `gppservice` 独立的 RGB→YUV 硬件转码 Pass 中同 Pass 完成 |
| 硬件色彩空间 | 可强改游戏 `ANativeWindow` dataspace 为 10-bit BT.2020 PQ，直接拉升屏幕 800 nit 硬件峰值激发亮度 | 输出标准 8-bit `ITU-709` UBWC NV12（不触碰游戏进程 Surface，规避反作弊风险） |
| 视觉实现原理 | 硬件 HDR 激发 + 色调映射 | **线性光空间单 Pass 感知动态范围重构**：宽核去雾清晰度 + 非抵消暗部提亮 + 中高光能量舒展 + 软肩防爆白 + 电影分离色调 + 模拟 P3 广色域护肤增艳 |
| 额外性能开销 | 独立全屏后处理 Pass | 与 SGSR 超分、RGB→YUV 转换**完全融合在同一次 Fragment Shader 采样中**，零额外显存、零额外带宽 |
| 独立运行支持 | 依赖渲染管线 | 即使关闭插帧（`1×`）与超分（`原生 1:1`），仅开 HDR 也可独立生效 |

### 2. 六段式单 Pass 色彩科学管线

在 [libMotionEngine.so](bin/libMotionEngine.so) 的片元着色器 `applyStudioVisual()` 中，按严格线性光顺序执行 6 步处理（`15` 帧动态轮询 `vendor.gpp.hdr.enable` 与 `vendor.gpp.hdr.params`，守护 `tb710_gpp_guard.sh` `0.35s` 热推，拖动滑块即刻生效）：

1. **宽核去雾局部清晰度（`Clarity`, `r = 6.5px`）**：采用 `6.5px` 对角 4-tap 宽核估算局部环境亮度，以幂次比值提升局部微反差，去除画面灰雾感、增强材质立体感（`clar = 0` 时零额外纹理采样）。
2. **非抵消暗部提亮（`Shadow Lift`）**：在 `y < 0.35` 暗区应用平滑指数加权提亮，并自动豁免后续对比度曲线对暗区的回压，彻底避免「提亮又压黑」的抵消现象。
3. **动态对比 + 中高光 HDR 能量舒展（`Contrast` + `hdrBoost`）**：以 `0.22` 中灰为锚点拉开画面层次，并对 `0.15..0.72` 中高光区施加感知能量增益，让技能光效、金属反光与天空层次瞬间立体通透。
4. **高拐点软肩高光保护（`Highlight Soft`）**：仅对超过 `knee`（`0.54..0.90` 动态可调）的极高光执行平滑压缩与温和去饱和，保留纯白文字/UI 锐度、防止高光死白溢出；在暖纸护眼档额外施加柔和白点压暗防眩光。
5. **电影分离色调 & 白平衡色温（`Cinema Teal-Orange` + `Temperature`）**：
   - `电影青橙 HDR` 档在暗部叠加冷青色调、亮部叠加暖金橙色调，还原好莱坞电影级色彩氛围；
   - `色温` 参数在线性空间独立调节红蓝增益，暖色温可实降蓝光约 `20% ~ 28%`。
6. **模拟 P3 广色域护肤鲜艳度（`Vibrance`）**：在 sRGB 空间根据像素原始饱和度与精确人像肤色掩码动态加权增艳，优先唤醒低/中饱和景物与特效色彩，同时保护二次元/写实人物面部肤色不过曝泛红。

### 3. 六档内置视效预设参数表

| 编号 | 预设名称 | 鲜艳度 `vib` | 暗部提亮 `shad` | 动态对比 `cont` | 色温冷暖 `temp` | 高光柔化 `hiso` | 局部清晰 `clar` | 专属特性与适用场景 |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| `0` | **默认原画** | `0` | `0` | `0` | `0` | `0` | `0` | 完全旁路，零额外采样开销 |
| `1` | **自然 HDR**（推荐） | `+24` | `16` | `+16` | `0` | `14` | `28` | 去灰雾、明暗立体、自然护肤增艳，适合全天候游玩 |
| `2` | **鲜艳通透** | `+42` | `14` | `+20` | `0` | `8` | `44` | 广色域级色彩爆发 + 强通透质感，适合星铁/原神/终末地等二次元大世界 |
| `3` | **暗区夜视 FPS** | `+14` | `68` | `+18` | `0` | `22` | `55` | 指数级暗区强提亮 + 高边缘清晰度，阴影敌人与搜点一清二楚 |
| `4` | **电影青橙 HDR** | `+28` | `8` | `+26` | `-16` | `14` | `26` | 好莱坞冷青暗场 + 暖金高光分离色调 + 深邃影院反差 |
| `5` | **暖纸护眼** | `-10` | `10` | `-10` | `+34` | `48` | `0` | 显著降蓝光 + 柔化高光并微压白点，适合夜间长时间游玩 |
| `6` | **自定义微调** | `-50..100` | `0..100` | `-30..60` | `-50..50` | `0..100` | `0..100` | 由游戏内「帧画」页 6 滑块实时自定义驱动 |

### 4. 游戏内 50/50 实时分屏验真

- 在游戏内打开左侧栏 **「帧画」** 页，点击 **「开启左右 50/50 实时分屏对比」**：
  - **左半屏**：原始 SDR 游戏画面；
  - **右半屏**：实时生效的当前预设 / 6 滑块精调画面；
  - **中轴分隔线**：荣耀活力橙垂直细线，支持任意预设与滑块拖动下即时左右对比。

---

## 实时运行属性与诊断路径

- 挂载状态日志：`/mnt/tb710_gpp/status.log`
- 守护热切日志：`/mnt/tb710_gpp/guard.log`
- 游戏管家桥接配置：`/data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf`
- 持久化配置目录：`/data/adb/tb710_gpp_enhance/`（`global.conf` / `per_app.conf` / `game_whitelist.txt` / `vpp_whitelist.txt`）
- 动态热切属性：
  - `vendor.gpp.sgsr.enable`（`0..4`）
  - `vendor.gpp.hdr.enable`（`0..6`）
  - `vendor.gpp.hdr.params`（`"vib,shad,cont,temp,hiso,clar,split"`）
  - `vendor.gpp.frc.interp.factor`（`0=1×, 1=2×, 2=3×, 3=4×`）

## 纯净卸载

在 KernelSU 管理器卸载本模块并重启即可完全还原：
- `uninstall.sh` 会自动停止守护、重置所有内存属性、清理 `/data/adb/tb710_gpp_enhance` 及视频 VPP `Settings.Global` 键；
- `/system_ext/app/TB710GPPBridge` 的只读 `overlay` 与所有 tmpfs `bind-mount` 随重启彻底消失，零分区修改、零系统残留。
