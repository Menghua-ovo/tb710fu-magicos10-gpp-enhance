<div align="center">

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/repo-hero-zh-dark.svg" />
    <img src="assets/repo-hero-zh-light.svg" width="100%" alt="TB710FU MagicOS 10 高通原生超分插帧与 HDR/VPP 增强" />
  </picture>
</p>

<p><b><a href="README.md">English</a> · 简体中文</b></p>


<p><b>仅面向联想小新平板 Pro GT（<code>TB710FU</code>）刷入 MagicOS 10 移植版使用（需 KernelSU + LSPosed）。</b><br />支持全游戏高通原生超分、硬件光流插帧、感知 HDR 视效与视频（B 站 / PiliPlus / 荣耀视频）AI 超分补帧；内置 50/50 实时分屏对比，<b>零游戏进程注入、零改系统分区、SELinux <code>Enforcing</code></b>。</p>

<!-- 核心徽章与交流群 -->
<p>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest"><img height="20" src="https://img.shields.io/github/v/release/Menghua-ovo/tb710fu-magicos10-gpp-enhance?style=flat-square&logo=github&label=Release&color=0969da&cacheSeconds=300" alt="Latest Release" /></a>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases"><img height="20" src="https://img.shields.io/github/downloads/Menghua-ovo/tb710fu-magicos10-gpp-enhance/total?style=flat-square&logo=github&label=Downloads&color=2ea44f&cacheSeconds=300" alt="Total Downloads" /></a>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/stargazers"><img height="20" src="https://img.shields.io/github/stars/Menghua-ovo/tb710fu-magicos10-gpp-enhance?style=flat-square&logo=github&label=Stars&color=e3b341&cacheSeconds=300" alt="GitHub Stars" /></a>
  <img height="20" src="https://img.shields.io/badge/Only-TB710FU%20(MagicOS%2010%20Port)-e2231a?style=flat-square" alt="Device: Lenovo TB710FU MagicOS 10 Port" />
</p>

<p>
  <a href="https://qm.qq.com/q/8QIkbbEARG"><img height="20" src="https://img.shields.io/badge/%E6%A2%A6%E5%8D%8E%E8%90%A4%E5%BE%8B%C2%B7%E7%8E%A9%E6%9C%BA%E4%BA%A4%E6%B5%81%E7%BE%A4-1139289736-12B7F5?style=flat-square&logo=qq&logoColor=white" alt="QQ 群：梦华萤律 · 玩机开源交流群（1139289736）" /></a>
  <a href="https://qm.qq.com/q/s65uJePlgA"><img height="20" src="https://img.shields.io/badge/MagicOS10%20%E7%A7%BB%E6%A4%8D%E4%BA%A4%E6%B5%81%E7%BE%A4%20%28%E5%B0%8F%E6%96%B0%20Pro%20GT%29-1070958649-12B7F5?style=flat-square&logo=qq&logoColor=white" alt="MagicOS10 移植交流群-联想小新progt：1070958649" /></a>
</p>

<!-- 页内快速导航 -->
<p>
  <a href="#游戏管家-hook-界面与实机插帧效果">实机界面与插帧</a> ·
  <a href="#快速上手">快速上手</a> ·
  <a href="#核心特性总览">核心特性</a> ·
  <a href="#全游戏感知-hdr-与视效引擎详解">感知 HDR 引擎</a> ·
  <a href="#实时运行属性与诊断">运行属性与诊断</a> ·
  <a href="#纯净卸载">纯净卸载</a> ·
  <a href="CHANGELOG.md">更新日志</a> ·
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest">下载最新版本</a>
</p>

</div>

---

## 游戏管家 Hook 界面与实机插帧效果

<p align="center">
  <img src="assets/preview-ingame-sidebar.jpg" width="94%" alt="TB710FU 实机截图：Hook 荣耀游戏管家嵌入原生「帧画」设置面板与 G-FRC 2x 120.0fps 实机插帧效果" />
</p>
<p align="center"><sub><b>Hook 游戏管家设置界面与实际插帧运行效果</b>：左侧为 Hook 荣耀游戏管家原生嵌入的「<b>帧画</b>」设置页（当前开启高通 G-FRC <code>2×</code> 插帧、<code>3.2K</code> 目标分辨率、SGSR <code>锐利</code> 超分与 <code>鲜艳通透</code> 视效），画面中央帧率浮球实测稳定跑满 <b><code>120.0 fps</code></b>，右侧约 72% 游戏视野零黑幕遮挡（左下角个人 UID 已脱敏）。</sub></p>

<details>
<summary><b>📸 展开查看 KSU WebUI 甜点面板、10 项全链路深度体检与控制中心快捷磁贴（3 张）</b></summary>

<br />

<p align="center">
  <img src="assets/preview-webui-home.jpg" width="48%" alt="KSU WebUI 首页：甜点预设一键套用、运行状态总览与全局插帧总开关" />
  <img src="assets/preview-webui-check.jpg" width="48%" alt="KSU WebUI 10 项一键深度体检与自愈修复（10/10 全部健康，误入游戏作用域=0）" />
</p>
<p align="center"><sub><b>左：KSU WebUI 甜点预设与全局总开关</b> · <b>右：10 项全链路深度体检与自愈修复（自证 LSPosed 误入游戏作用域 = 0）</b></sub></p>

<p align="center">
  <img src="assets/preview-control-tiles.jpg" width="76%" alt="MagicOS 10 控制中心三枚原生快捷磁贴：全局插帧、视频超分 AIS、视频插帧 FRC" />
</p>
<p align="center"><sub><b>控制中心快捷磁贴</b>：<code>全局插帧</code>、<code>视频超分 AIS</code>、<code>视频插帧 FRC</code> 三枚原生磁贴随时一键热切（Wi-Fi 名称已脱敏）。</sub></p>

</details>

## 快速上手

- **适用环境**：联想小新平板 Pro GT（TB710FU / SM8650Q `pineapple`）移植 **MagicOS 10**，已安装 **KernelSU**（原生 `ksud 3.x` 开箱即用，零 metamodule 依赖）与 **LSPosed**（仅作用于荣耀游戏管家与视频应用，**绝不勾选任何游戏**）。
- **3 步激活**：
  1. 前往 [**GitHub Releases 最新版本**](https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest) 下载 `TB710FU_MagicOS10_GPP_Enhance_<版本>.zip`，在 KernelSU 管理器刷入（内置机型与底包双门禁防误刷）并**重启平板**；
  2. 打开本模块的 **KSU WebUI**，顶部可直接点击 **「甜点预设一键套用」**（推荐：`2560×1600 + 2× 60→120fps + SGSR 锐利`）与 **「一键添加控制中心磁贴」**（`全局插帧` / `视频超分 AIS` / `视频插帧 FRC`）；
  3. 若发现未生效，点击 WebUI 的 **「一键深度体检」**（10 项全链路检测 + 一键自愈修复，自动排查系统锁 60Hz、省电模式、侧边栏覆盖冲突、LSPosed 作用域等问题）。
- **任意游戏如何启用？**
  - 高通 `gppservice` 仅对 `/system_ext/etc/gpp_app_list` 内的包名生效。本模块已内置 30+ 热门 60 帧二游/开放世界游戏名单；
  - 若想为其他任意游戏开启超分/插帧/HDR，只需在 WebUI **「统一游戏管理」** 中将其加入名单（或在荣耀游戏管家侧边栏开启一次后重启该游戏），模块会自动热同步名单，无需刷机重启。

---

## 核心特性总览

1. **零游戏进程注入 · 纯硬件并发管线 · 防退出死锁护航**
   - **GPU 超分 & 死锁护航**：自研 29 KB 单 Pass GLES 3.2 `libMotionEngine.so`（Qualcomm SGSR v1 12-tap `textureGather` + 边缘自适应锐化 + UBWC NV12 直出），内置 **`gpp_teardown_watchdog`**（针对高负载切后台/退出游戏时 `libgppvppgfrcplussession.so` 无超时 `flushsync`/`processFlush_l` 竞态死锁提供 1200ms 超时与让锁脱困），支持 `原生 1:1 / 2240×1400 / 2560×1600 / 3200×2000`。
   - **HTP 硬件插帧**：通过纯内存 `bind-mount` 唤醒高通 Hexagon HTP v75 原生 G-FRC（`libvppcommon.so` `soc_id=696→557` + `libgppvppgfrcplussession.so` 16 处校验热补丁），支持 `1× / 2× / 3× / 4×` 游戏内实时热切。
   - **绝对安全底线**：永不向任何游戏进程注入代码/Hook/LSPosed 作用域；永不改动系统分区；永不写 `persist.*`；全程保持 SELinux **`Enforcing`**（本模块 0 条 SELinux AVC）。

2. **荣耀游戏管家原生「帧画」独立页（零遮挡 · 原厂灰黑橙白视觉）**
   - 直接移除荣耀游戏管家原版「福利」页，在左侧栏 **`性能`** 与 **`工具`** 之间原生嵌入独立 **`帧画`** 页。
   - 保持荣耀侧边栏原生宽度，**右侧约 72% 游戏画面完全无遮挡、无黑幕压暗**，调色与分屏实时所见即所得。
   - 视觉配色 100% 对齐荣耀原厂侧边栏：**深灰黑卡片底（`#242426`）+ 荣耀活力橙高亮标签（`#FA782D`）+ 纯白文字（`#FFFFFF`）**。
   - 内置免升级失效的 `DexLocator` 自动扫描器，抗荣耀游戏管家版本更新。

3. **高通原生 VPP 视频 AI 超分与光流补帧（Java + NDK 双链路全覆盖）**
   - 在 `video_system_specs.json` 注册本机原厂 `libqc2vppfilter.so`，通过作用域严格限定的桥接为硬解视频注入 **AIS 2× AI 超分** + **CVP FRC 光流补帧（2×/3×/4×）** + **50/50 硬件分屏 DEMO**。
   - **TB710FU 实机压测数据**（`c2.qti.avc.decoder` 输入 `1280×720@30fps`）：
     - 仅 AIS 2×：`1280×720` → **`2560×1440`**（`60 → 59` 帧）；
     - 仅 FRC 2×：`1280×720@30fps` → **`1280×720@60fps`**（`60 → 114` 帧）；
     - **AIS 2× + FRC 2× 并发**：`1280×720@30fps` → **`2560×1440@60fps`**（`60 → 112` 帧）。
   - **主流播放器全打通**：
     - **Java `MediaCodec` 链路**：B 站官方、抖音、YouTube、腾讯视频、爱奇艺、MX Player、Via/Chrome/Edge 等自动命中；
     - **原生 C ARM64 NDK 链路**：新增 16 KB 自包含 `libtb710_vpp_ndk.so`（真 4KB 页对齐内置 APK，零代码段篡改 ELF GOT/PLT Hook `libmediandk.so`，通过 `Surface`/`Activity.onResume` 零副作用补扫 + C 层轻量守望线程接管，不碰 `loadLibrary` 彻底规避 Flutter 冲突），打通 **PiliPlus (`libmpv.so`)** 与 **荣耀视频 (`HnAVFoundation` `libalita*.so`)** 原生硬解直通高通 VPP；
     - **1.5× / 2.0× 倍速动态自动防掉帧**：Java（含 Android 11+ BlockModel `QueueRequest` 与 `dequeueOutputBuffer`）与 NDK 双端采用 B 帧安全 `maxPtsUs` 滑动窗口实时监测播放速率，切倍速自动热切 `FRC_MODE_OFF`（保留 AIS 超分不断流），降回 1.0× 自动秒恢插帧；
     - **三枚控制中心快捷磁贴 + 真实电池温控熔断**：内置 **`全局插帧`**（游戏 + 视频联动总闸，关闭时游戏切 1× 保留超分与 HDR）、`视频超分 AIS`、`视频插帧 FRC` 实时联动，且通过免权限系统广播读取真实电池温度执行高温自动熔断。

4. **全新 KSU WebUI（甜点置顶 · 合并游戏管理 · 10 项一键深度体检自愈）**
   - 首屏置顶 **TB710FU 实测甜点预设** 与 **控制中心磁贴一键添加**；
   - 合并游戏名单与单游戏覆盖为 **统一游戏管理面板**，清晰展示 `侧边栏覆盖中` 标记并支持一键重置；
   - 内置 **10 项一键深度体检与自愈修复**，针对常见设置误区（锁 60Hz、省电模式、全局插帧暂停、侧边栏冲突、挂载/权限/LSPosed 作用域异常）直接给出原因与一键修复按钮。

5. **零 metamodule 依赖纯内存自挂载 + 零安装弹窗 + 自动启用 LSPosed 作用域**
   - 桥接 APK 存放于模块 `files/TB710GPPBridge.apk`，由 `post-fs-data.sh` 通过纯内存只读 `overlay` 自主挂载至 **`/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk`**（零 `pm install`、彻底告别荣耀「来自 PC 工具」弹窗、不依赖 `magic_mount_rs`、与主线模块 `/product/app` 零冲突）。
   - 内置基于系统 `/system/lib64/libsqlite.so` 的轻量二进制 `bin/tb710_lsp_scope`，开机严格校验桥接 APK 真实挂载后再自动启用并锁定 LSPosed 作用域（仅荣耀游戏管家 + 视频应用，0 游戏）。

---

## 全游戏感知 HDR 与视效引擎详解

### 架构定位：零注入单 Pass 感知色调映射 vs 进程内注入式 PQ HDR

<table>
  <thead>
    <tr>
      <th align="left">对比维度</th>
      <th align="left">进程内 Vulkan Hook（如 ChronoEngine）</th>
      <th align="left">本模块 <code>libMotionEngine.so</code> 零注入管线</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td>注入方式</td>
      <td>向游戏进程内部注入 <code>.so</code> 劫持 Vulkan Swapchain</td>
      <td><strong>零游戏注入</strong>，在系统 <code>gppservice</code> 独立的 RGB→YUV 硬件转码 Pass 中同 Pass 完成</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>硬件色彩空间</td>
      <td>可强改游戏 <code>ANativeWindow</code> dataspace 为 10-bit BT.2020 PQ，直接拉升屏幕 800 nit 硬件峰值激发亮度</td>
      <td>输出标准 8-bit <code>ITU-709</code> UBWC NV12（不触碰游戏进程 Surface，规避反作弊风险）</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>视觉实现原理</td>
      <td>硬件 HDR 激发 + 色调映射</td>
      <td><strong>全链路 <code>highp</code> (FP32) 单 Pass 感知视效重构</strong>：UI 防爆白感知 S 曲线 + 真暗部提亮 + 色域软滚降 + 高饱和保护润色 + <code>1.0px</code> CAS 无光晕微锐化 + SGSR 边缘细节后置无损叠加</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>额外性能开销</td>
      <td>独立全屏后处理 Pass</td>
      <td>与 SGSR 超分、RGB→YUV 转换<strong>完全融合在同一次 Fragment Shader 采样中</strong>，零额外显存、零额外带宽</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>独立运行支持</td>
      <td>依赖渲染管线</td>
      <td>即使关闭插帧（<code>1×</code>）与超分（<code>原生 1:1</code>），仅开 HDR 也可独立生效</td>
    </tr>
  </tbody>
</table>

### 游戏内 50/50 实时分屏验真

- 在游戏内打开左侧栏 **「帧画」** 页，点击 **「开启左右 50/50 实时分屏对比」**：
  - **左半屏**：原始 SDR 游戏画面；
  - **右半屏**：实时生效的当前预设 / 6 滑块精调画面；
  - **中轴分隔线**：荣耀活力橙垂直细线，支持任意预设与滑块拖动下即时左右对比。

<details>
<summary><b>点击展开：全链路 highp (FP32) 七段式单 Pass 着色管线详解（Pro GameVisual/HDR v1.1.4）</b></summary>

在 `libMotionEngine.so`（源码：[sgsr_motion_engine.c](src/sgsr/sgsr_motion_engine.c)）的片元着色器中，全面升级为 FP32 `highp float` 并严格执行**先调色、后叠加 SGSR 边缘高频增量**（`15` 帧动态轮询属性，守护 `0.35s` 热推）：

1. **SGSR 高频边缘细节预提取（`computeSGSRDeltaY`）**：独立计算 SGSR v1 12-tap `textureGather` 的纯净亮度增量 `deltaY`，待视效映射完成后再带高光防过冲保护叠回，**开 HDR 后锐度 100% 不掉**。
2. **真暗部精准提亮（`Shadow Lift`）**：严格收敛于 `y < 0.22` 真暗区，暗角细节与敌人清晰可见，对浅灰文字与白底 UI 零冲淡。
3. **UI 防爆白感知 S 曲线与克制 HDR 立体感（`Contrast` + `hdrBoost`）**：在感知亮度空间锚定黑/白点并对 `L > 0.66` 平滑退出，彻底避免浅灰 UI 卡片爆白漂白，同时保持与原画基准一致以大幅降低偶发 Bypass 时的闪烁落差。
4. **平滑高光肩部（`Highlight Soft`）**：保留亮灰与纯白之间的清晰梯度，护眼模式下柔和降低白点刺眼度。
5. **保色比映射 + 色域软滚降**：防止单通道触顶硬裁导致色相偏移。
6. **白底防染色电影青橙/色温 + 高饱和保护护肤增艳（`(1 - sat²)`）**：优先润泽低/中饱和景物与材质，杜绝亮黄标签荧光溢出与白底文字偏色。
7. **`1.0px` CAS 风格无光晕微清晰度（`Clarity`）**：彻底取代旧版 `6.5px` 宽核，带局部反差防过冲与白底保护，增强材质通透感且零起雾。

</details>

<details>
<summary><b>点击展开：六档内置视效预设参数表（v1.1.4 标定）</b></summary>

<table>
  <thead>
    <tr>
      <th align="center">编号</th>
      <th align="left">预设名称</th>
      <th align="center">鲜艳度 <code>vib</code></th>
      <th align="center">暗部提亮 <code>shad</code></th>
      <th align="center">动态对比 <code>cont</code></th>
      <th align="center">色温冷暖 <code>temp</code></th>
      <th align="center">高光柔化 <code>hiso</code></th>
      <th align="center">局部清晰 <code>clar</code></th>
      <th align="left">专属特性与适用场景</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><code>0</code></td>
      <td><strong>默认原画</strong></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td>完全旁路，零额外采样开销</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>1</code></td>
      <td><strong>自然 HDR</strong>（推荐）</td>
      <td align="center"><code>+16</code></td>
      <td align="center"><code>12</code></td>
      <td align="center"><code>+14</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>16</code></td>
      <td align="center"><code>18</code></td>
      <td>UI 零爆白、立体通透、护肤自然增艳，适合全天候游玩</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>2</code></td>
      <td><strong>鲜艳通透</strong></td>
      <td align="center"><code>+28</code></td>
      <td align="center"><code>10</code></td>
      <td align="center"><code>+18</code></td>
      <td align="center"><code>-4</code></td>
      <td align="center"><code>12</code></td>
      <td align="center"><code>26</code></td>
      <td>色彩鲜活清透且严控亮黄不溢出，适合二次元大世界</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>3</code></td>
      <td><strong>暗区夜视 FPS</strong></td>
      <td align="center"><code>+10</code></td>
      <td align="center"><code>48</code></td>
      <td align="center"><code>+10</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>18</code></td>
      <td align="center"><code>28</code></td>
      <td>仅精准提亮 <code>y &lt; 0.22</code> 真暗部 + <code>1.0px</code> 清晰辨敌，不发灰</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>4</code></td>
      <td><strong>电影青橙 HDR</strong></td>
      <td align="center"><code>+18</code></td>
      <td align="center"><code>8</code></td>
      <td align="center"><code>+20</code></td>
      <td align="center"><code>-10</code></td>
      <td align="center"><code>18</code></td>
      <td align="center"><code>16</code></td>
      <td>克制冷青暗场 + 暖金中亮分离色调 + 白底 UI 防染色</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>5</code></td>
      <td><strong>暖纸护眼</strong></td>
      <td align="center"><code>-8</code></td>
      <td align="center"><code>6</code></td>
      <td align="center"><code>-6</code></td>
      <td align="center"><code>+24</code></td>
      <td align="center"><code>38</code></td>
      <td align="center"><code>0</code></td>
      <td>柔和降蓝光 + 平滑压白点防眩光，夜间长时间护眼</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>6</code></td>
      <td><strong>自定义微调</strong></td>
      <td align="center"><code>-50..100</code></td>
      <td align="center"><code>0..100</code></td>
      <td align="center"><code>-30..60</code></td>
      <td align="center"><code>-50..50</code></td>
      <td align="center"><code>0..100</code></td>
      <td align="center"><code>0..100</code></td>
      <td>由游戏内「帧画」页 6 滑块实时自定义驱动</td>
    </tr>
  </tbody>
</table>

</details>

---

## 实时运行属性与诊断

常规排查优先使用 KSU WebUI 内的 **「一键深度体检」**；如需手动排障或提 Issue 附日志，请展开下方完整路径与属性表。

<details>
<summary><b>点击展开：日志路径、配置目录与实时运行属性</b></summary>

- **挂载状态日志**：`/mnt/tb710_gpp/status.log`
- **守护热切日志**：`/mnt/tb710_gpp/guard.log`
- **游戏管家桥接配置**：`/data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf`
- **持久化配置目录**：`/data/adb/tb710_gpp_enhance/`（`global.conf` / `per_app.conf` / `game_whitelist.txt` / `vpp_whitelist.txt`）
- **动态热切属性**：
  - `vendor.gpp.sgsr.enable`（`0..4`）
  - `vendor.gpp.hdr.enable`（`0..6`）
  - `vendor.gpp.hdr.params`（`"vib,shad,cont,temp,hiso,clar,split"`）
  - `vendor.gpp.frc.interp.factor`（`0=1×, 1=2×, 2=3×, 3=4×`）
  - `vendor.gpp.deadlock_guard`（`1=开启 teardown 死锁护航，默认开启`）

</details>

---

## 纯净卸载

在 KernelSU 管理器卸载本模块并重启即可完全还原：
- `uninstall.sh` 会自动停止守护、重置所有内存属性、清理 `/data/adb/tb710_gpp_enhance` 及视频 VPP `Settings.Global` 键；
- `/system_ext/app/TB710GPPBridge` 的只读 `overlay` 与所有 tmpfs `bind-mount` 随重启彻底消失，零分区修改、零系统残留。

---

## 特别致谢

- 特别感谢 **Enki**（GitHub [**@NandaNg314**](https://github.com/NandaNg314) / 酷安 [**@Enki_Ng**](https://www.coolapk.com/u/3130833)），其先前开发的橘子 7 相关模块为本项目的早期探索与实现提供了宝贵的参考与启发。

## 开发与维护

由 **酷安 [@使一颗心免于哀伤_](https://www.coolapk.com/u/2890594) / GitHub [@Menghua-ovo](https://github.com/Menghua-ovo)** 开发与维护。

## 反馈与交流

- **提 Issue**：请附带当前系统版本（MagicOS 10 移植底包版本）、`/mnt/tb710_gpp/status.log`、`/mnt/tb710_gpp/guard.log` 以及问题复现步骤；完整版本演进请见 [CHANGELOG.md](CHANGELOG.md)。
- **交流群**：
  - [**梦华萤律 · 玩机开源交流群（Project MHT）**](https://qm.qq.com/q/8QIkbbEARG)（QQ 群号 `1139289736`）：作者维护的多项目综合玩机群，群文件内已单独开辟 `TB710FU` 分区归档小新平板 Pro GT 相关模块与工具；
  - [**MagicOS10 移植交流群-联想小新progt**](https://qm.qq.com/q/s65uJePlgA)（QQ 群号 `1070958649`）：交流联想小新平板 Pro GT 移植 MagicOS 10 与本模块使用经验。

## 更多项目

欢迎访问作者 GitHub 主页 [**@Menghua-ovo**](https://github.com/Menghua-ovo)（主页同时维护一加 Ace 5 Pro 系列模块/工具箱与本平板项目）。

## 开源协议与免责声明

### 开源协议与组件边界

- **自研源码与产物（[GNU GPL-2.0](./LICENSE)）**：本仓库内的自研源码及对应构建产物（`src/`、`bin/`、`files/TB710GPPBridge.apk`、`webroot/`、`tools/`、`sepolicy.rule` 与根目录模块脚本）均基于 [GNU GPL-2.0](./LICENSE) 开源。
- **系统原厂策略衍生文件（不适用本仓 GPL-2.0）**：`files/gppservice.policy` 源自设备原厂 `/system_ext/etc/seccomp_policy/gppservice.policy`，仅在尾部追加了 TB710FU Adreno 750 运行所需 syscall 白名单；文件头保留原始 AOSP（Apache-2.0）与 Qualcomm 版权声明，不纳入本仓库 GPL-2.0 授权范围。如相关权利方认为不宜随仓存放，请联系删除。
- **运行时原厂闭源组件声明**：模块启动时以纯内存热补丁或配置挂载方式调用的 `/vendor/lib64/libvppcommon.so`、`/system_ext/lib64/libgppvppgfrcplussession.so`、`/vendor/lib64/libqc2vppfilter.so` 均直接取自用户本机原厂系统分区，**本仓库不存储、亦不分发任何高通/荣耀闭源二进制文件**。
- **技术参考与生态致谢**：片元着色器与桥接实现参考了 Qualcomm 公开 SGSR v1 采样思路、AMD FidelityFX CAS 风格微锐化思路，以及 KernelSU / LSPosed（Xposed API）开源生态。

### 免责声明

- 本项目完全免费并基于 [GNU GPL-2.0](./LICENSE) 协议按「原样（AS-IS）」开源，不附带任何明示或暗示担保；请勿在任何第三方渠道付费购买谨防受骗，亦请勿将本模块用于任何违法违规用途。
- 尽管本模块严格遵循零游戏进程注入、零修改系统分区、零写入 `persist.*` 与 SELinux `Enforcing` 设计原则，任何 Root 与系统级底层修改仍可能因系统底包升级、环境差异或第三方模块冲突导致异常；刷入前请做好重要数据备份，并确认具备 Fastboot / Recovery / KernelSU 安全模式救砖条件。
- 长时间开启高分辨率超分、硬件光流插帧或视频 VPP 并发会增加 SoC 负载与机身发热，请结合散热条件合理使用，切勿随意绕过温控保护；使用本模块产生的一切风险与后果均由使用者自行承担。
