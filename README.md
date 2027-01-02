<div align="center">

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/repo-hero-en-dark.svg" />
    <img src="assets/repo-hero-en-light.svg" width="100%" alt="TB710FU MagicOS 10 Qualcomm GPP/VPP &amp; HDR Enhancement" />
  </picture>
</p>

<p><b>English · <a href="README_CN.md">简体中文</a></b></p>


<p><b>Strictly for Lenovo Xiaoxin Pad Pro GT (<code>TB710FU</code>) running a MagicOS 10 Port (requires KernelSU + LSPosed).</b><br />Enables game-wide native Qualcomm upscaling, hardware frame interpolation, perceptual HDR, and video AI upscaling/FRC (including Bilibili, PiliPlus &amp; Honor Video) with built-in 50/50 live split-screen demo, <b>zero game process injection, zero system partition edits, and SELinux <code>Enforcing</code></b>.</p>

<p>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest"><img height="20" src="https://img.shields.io/github/v/release/Menghua-ovo/tb710fu-magicos10-gpp-enhance?style=flat-square&logo=github&label=Release&color=0969da&cacheSeconds=300" alt="Latest Release" /></a>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases"><img height="20" src="https://img.shields.io/github/downloads/Menghua-ovo/tb710fu-magicos10-gpp-enhance/total?style=flat-square&logo=github&label=Downloads&color=2ea44f&cacheSeconds=300" alt="Total Downloads" /></a>
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/stargazers"><img height="20" src="https://img.shields.io/github/stars/Menghua-ovo/tb710fu-magicos10-gpp-enhance?style=flat-square&logo=github&label=Stars&color=e3b341&cacheSeconds=300" alt="GitHub Stars" /></a>
  <img height="20" src="https://img.shields.io/badge/Only-TB710FU%20(MagicOS%2010%20Port)-e2231a?style=flat-square" alt="Device: Lenovo TB710FU MagicOS 10 Port" />
</p>

<p>
  <a href="https://qm.qq.com/q/8QIkbbEARG"><img height="20" src="https://img.shields.io/badge/Project%20MHT%20QQ%20Community-1139289736-12B7F5?style=flat-square&logo=qq&logoColor=white" alt="QQ Community: Project MHT (1139289736)" /></a>
  <a href="https://qm.qq.com/q/s65uJePlgA"><img height="20" src="https://img.shields.io/badge/MagicOS10%20Port%20QQ%20Group%20(TB710FU)-1070958649-12B7F5?style=flat-square&logo=qq&logoColor=white" alt="QQ Group: 1070958649" /></a>
</p>

<p>
  <a href="#hooked-game-assistant-ui--live-interpolation">In-Game UI &amp; 120fps</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="#key-features">Key Features</a> ·
  <a href="#perceptual-hdr--visual-engine">Perceptual HDR Engine</a> ·
  <a href="#runtime-properties--diagnostics">Diagnostics</a> ·
  <a href="#clean-uninstall">Clean Uninstall</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest">Download Latest</a>
</p>

</div>

---

## Hooked Game Assistant UI & Live Interpolation

<p align="center">
  <img src="assets/preview-ingame-sidebar.jpg" width="94%" alt="TB710FU live capture: hooked Honor Game Assistant Frame & Visual settings panel and active G-FRC 2x 120.0 fps frame interpolation" />
</p>
<p align="center"><sub><b>Hooked Game Assistant Settings UI &amp; Active Frame Interpolation</b>: Left sidebar shows the hooked native <b>Frame &amp; Visual</b> tab inside Honor Game Assistant (Qualcomm G-FRC <code>2×</code> interpolation, <code>3.2K</code> target resolution, <code>Sharp</code> SGSR upscaling, and <code>Vivid</code> perceptual HDR), with the live FPS overlay running steadily at <b><code>120.0 fps</code></b> and ~72% of the game viewport unobstructed.</sub></p>

<details>
<summary><b>📸 View KSU WebUI Sweet-Spot Presets, 10-Point Deep Health Check &amp; Control Center Tiles (3 Screenshots)</b></summary>

<br />

<p align="center">
  <img src="assets/preview-webui-home.jpg" width="48%" alt="KSU WebUI Home: one-click sweet-spot presets, live pipeline status, and global FRC master toggle" />
  <img src="assets/preview-webui-check.jpg" width="48%" alt="KSU WebUI 10-point deep health check & auto-repair (10/10 healthy, 0 games in LSPosed scope)" />
</p>
<p align="center"><sub><b>Left: KSU WebUI Sweet-Spot Presets &amp; Master Toggle</b> · <b>Right: 10-Point Deep Health Check (verifies 0 games inside LSPosed scope)</b></sub></p>

<p align="center">
  <img src="assets/preview-control-tiles.jpg" width="76%" alt="MagicOS 10 Control Center Quick Settings tiles: Global FRC, Video AIS, and Video FRC" />
</p>
<p align="center"><sub><b>Control Center Quick Tiles</b>: One-tap live toggling for <code>Global FRC</code>, <code>Video AIS</code>, and <code>Video FRC</code>.</sub></p>

</details>

## Quick Start

- **Target Environment**: Lenovo Xiaoxin Pad Pro GT (`TB710FU` / `SM8650Q` `pineapple`) running a **MagicOS 10 port** with **KernelSU** (native `ksud 3.x`, zero metamodule dependency) and **LSPosed** (scoped strictly to Honor Game Assistant and video apps—**never check any games**).
- **3-Step Setup**:
  1. Download `TB710FU_MagicOS10_GPP_Enhance_<version>.zip` from [**GitHub Releases**](https://github.com/Menghua-ovo/tb710fu-magicos10-gpp-enhance/releases/latest), flash in KernelSU Manager (built-in device & ROM guard), and **reboot**.
  2. Open the module's **KSU WebUI**, apply the recommended **Sweet-Spot Preset** (`2560×1600 + 2× 60→120fps + Sharp SGSR`) and add the **Quick Settings Tiles** (`Global FRC` / `Video AIS` / `Video FRC`) in one click.
  3. If anything isn't taking effect, run the WebUI's **10-Point Deep Health Check & Auto-Repair** (diagnoses 60 Hz locks, power-saving mode, sidebar override conflicts, mounts, and LSPosed scope automatically).
- **Enabling Any Game**: Qualcomm `gppservice` only applies to packages in `/system_ext/etc/gpp_app_list`. Over 30 popular 60 fps titles are preloaded; add any other game from the WebUI **Unified Game Manager** (or toggle it once in the Game Assistant sidebar and relaunch the game) for hot list syncing without rebooting.

---

## Key Features

1. **Zero Game Injection · Hardware Pipeline · Teardown Deadlock Watchdog**
   - **GPU Upscaling & Watchdog**: Custom 29 KB single-pass GLES 3.2 `libMotionEngine.so` (Qualcomm SGSR v1 12-tap `textureGather` + edge-adaptive sharpening + direct UBWC NV12 output) with built-in **`gpp_teardown_watchdog`** (1200 ms timeout & lock recovery against `libgppvppgfrcplussession.so` `flushsync`/`processFlush_l` exit deadlocks). Supports `Native 1:1 / 2240×1400 / 2560×1600 / 3200×2000`.
   - **HTP Hardware Frame Interpolation**: Pure in-memory `bind-mount` hot-patches awaken Hexagon HTP v75 native G-FRC (`libvppcommon.so` `soc_id=696→557` + 16 validation patches in `libgppvppgfrcplussession.so`) with live in-game `1× / 2× / 3× / 4×` switching.
   - **Hard Safety Guarantees**: Zero injection into any game process; zero system partition modification; zero `persist.*` writes; SELinux stays **`Enforcing`** with 0 AVC denials.

2. **Native "Frame & Visual" Tab Inside Honor Game Assistant**
   - Replaces the stock "Benefits" tab with a native **`Frame & Visual`** page between `Performance` and `Tools`, leaving **~72% of the game screen completely unobstructed** for live split-screen color tuning.
   - Styled identically to Honor's native dark slate (`#242426`), vibrant orange (`#FA782D`), and crisp white (`#FFFFFF`), backed by an update-resilient `DexLocator`.

3. **Native Qualcomm Video VPP AI Upscaling & Optical-Flow FRC (Java + NDK Dual Path)**
   - Registers stock `libqc2vppfilter.so` in `video_system_specs.json` and bridges hardware video decoding to **AIS 2× AI Super-Resolution**, **CVP FRC (2×/3×/4×)**, and **50/50 hardware split-screen DEMO**.
   - **Verified TB710FU Throughput** (`c2.qti.avc.decoder`, `1280×720@30fps` input):
     - AIS 2× only: `1280×720` → **`2560×1440`** (`60 → 59` frames);
     - FRC 2× only: `1280×720@30fps` → **`1280×720@60fps`** (`60 → 114` frames);
     - **AIS 2× + FRC 2× concurrent**: `1280×720@30fps` → **`2560×1440@60fps`** (`60 → 112` frames).
   - **Broad Player Coverage**: Java `MediaCodec` (Bilibili, Douyin, YouTube, Tencent/iQIYI, MX Player, browsers) + 16 KB self-contained ARM64 NDK `libtb710_vpp_ndk.so` (GOT/PLT hook on `libmediandk.so`, zero text-segment patching, Flutter-safe) unlocking **PiliPlus (`libmpv.so`)** and **Honor Video (`HnAVFoundation`)**.
   - **Dynamic 1.5× / 2.0× Playback Speed Bypass & Thermal Fuse**: B-frame-safe `maxPtsUs` rate tracking auto-bypasses FRC at high playback speeds (keeping AIS active without stream drop) and restores at 1.0×; 3 Quick Settings tiles (`Global FRC`, `Video AIS`, `Video FRC`) plus real battery temperature thermal cutoff.

4. **KSU WebUI & Zero-Metamodule Self-Mounting**
   - Sweet-spot presets, unified game manager, and 10-point deep health check with one-click self-repair.
   - `post-fs-data.sh` self-mounts `files/TB710GPPBridge.apk` via read-only in-memory `overlay` to `/system_ext/app/TB710GPPBridge/TB710GPPBridge.apk` (zero `pm install` popups, no `magic_mount_rs` required), and `bin/tb710_lsp_scope` automatically configures LSPosed scope (Game Assistant + video apps only, 0 games).

---

## Perceptual HDR & Visual Engine

<table>
  <thead>
    <tr>
      <th align="left">Comparison</th>
      <th align="left">In-Process Vulkan Hook (e.g. ChronoEngine)</th>
      <th align="left">This Module's Zero-Injection <code>libMotionEngine.so</code></th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td>Injection</td>
      <td>Injects <code>.so</code> into game Vulkan Swapchain</td>
      <td><strong>Zero game injection</strong>; runs inside system <code>gppservice</code> RGB→YUV pass</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>Color Space</td>
      <td>Overrides game <code>ANativeWindow</code> to 10-bit BT.2020 PQ</td>
      <td>Standard 8-bit <code>ITU-709</code> UBWC NV12 (anti-cheat safe)</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>Pipeline</td>
      <td>Hardware PQ trigger + tone mapping</td>
      <td><strong>Full <code>highp</code> (FP32) single-pass perceptual stack</strong>: UI-safe S-curve, true dark shadow lift, soft gamut roll-off, high-saturation skin protection, <code>1.0px</code> CAS micro-clarity, post-mapped SGSR detail recovery</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>Overhead</td>
      <td>Separate full-screen post-processing pass</td>
      <td>Fused into the existing RGB→YUV Fragment Shader pass (zero extra VRAM/bandwidth)</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td>Standalone Use</td>
      <td>Tied to game render pipeline</td>
      <td>Works independently even with <code>1×</code> FRC and <code>Native 1:1</code> resolution</td>
    </tr>
  </tbody>
</table>

- **Live 50/50 Split-Screen Verification**: Toggle inside the in-game `Frame & Visual` tab to compare raw SDR (left) against active preset/6-slider tuning (right) with an orange divider.

<details>
<summary><b>Expand: 7-Stage FP32 Single-Pass Shader & 6 Built-in Presets (v1.1.4)</b></summary>

1. Pre-extract SGSR v1 12-tap `deltaY` and re-apply after tone mapping with highlight overshoot guard (`src/sgsr/sgsr_motion_engine.c`).
2. `Shadow Lift` strictly confined to `y < 0.22` dark regions (zero washed-out grey UI).
3. UI-safe perceptual S-curve (`Contrast` + `hdrBoost`) smoothly exiting above `L > 0.66`.
4. Smooth highlight shoulder (`Highlight Soft`) + chroma-preserving soft gamut roll-off.
5. White-UI-protected cinema teal/orange & skin-safe `(1 - sat²)` vibrance + `1.0px` CAS halo-free clarity.

<table>
  <thead>
    <tr>
      <th align="center">ID</th>
      <th align="left">Preset</th>
      <th align="center"><code>vib</code></th>
      <th align="center"><code>shad</code></th>
      <th align="center"><code>cont</code></th>
      <th align="center"><code>temp</code></th>
      <th align="center"><code>hiso</code></th>
      <th align="center"><code>clar</code></th>
      <th align="left">Best For</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><code>0</code></td>
      <td><strong>Original (Bypass)</strong></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>0</code></td>
      <td>Pure bypass, zero extra overhead</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>1</code></td>
      <td><strong>Natural HDR</strong> (Rec.)</td>
      <td align="center"><code>+16</code></td>
      <td align="center"><code>12</code></td>
      <td align="center"><code>+14</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>16</code></td>
      <td align="center"><code>18</code></td>
      <td>Balanced daily play, zero clipped UI</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>2</code></td>
      <td><strong>Vivid Clear</strong></td>
      <td align="center"><code>+28</code></td>
      <td align="center"><code>10</code></td>
      <td align="center"><code>+18</code></td>
      <td align="center"><code>-4</code></td>
      <td align="center"><code>12</code></td>
      <td align="center"><code>26</code></td>
      <td>Anime / open-world titles</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>3</code></td>
      <td><strong>Dark Night-Vision FPS</strong></td>
      <td align="center"><code>+10</code></td>
      <td align="center"><code>48</code></td>
      <td align="center"><code>+10</code></td>
      <td align="center"><code>0</code></td>
      <td align="center"><code>18</code></td>
      <td align="center"><code>28</code></td>
      <td>Deep shadow visibility + crisp enemy edges</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>4</code></td>
      <td><strong>Cinema Teal-Orange HDR</strong></td>
      <td align="center"><code>+18</code></td>
      <td align="center"><code>8</code></td>
      <td align="center"><code>+20</code></td>
      <td align="center"><code>-10</code></td>
      <td align="center"><code>18</code></td>
      <td align="center"><code>16</code></td>
      <td>Stylized split-tone cinematic look</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>5</code></td>
      <td><strong>Warm Paper Eye-Care</strong></td>
      <td align="center"><code>-8</code></td>
      <td align="center"><code>6</code></td>
      <td align="center"><code>-6</code></td>
      <td align="center"><code>+24</code></td>
      <td align="center"><code>38</code></td>
      <td align="center"><code>0</code></td>
      <td>Low blue light for late-night sessions</td>
    </tr>
  </tbody>
  <tbody>
    <tr>
      <td align="center"><code>6</code></td>
      <td><strong>Custom</strong></td>
      <td align="center"><code>-50..100</code></td>
      <td align="center"><code>0..100</code></td>
      <td align="center"><code>-30..60</code></td>
      <td align="center"><code>-50..50</code></td>
      <td align="center"><code>0..100</code></td>
      <td align="center"><code>0..100</code></td>
      <td>Live 6-slider control in sidebar</td>
    </tr>
  </tbody>
</table>

</details>

---

## Runtime Properties & Diagnostics

Use the KSU WebUI **10-Point Deep Health Check** first. For manual debugging or issue reports:

<details>
<summary><b>Expand: Log Paths, Config Dir & Live Properties</b></summary>

- **Mount log**: `/mnt/tb710_gpp/status.log`
- **Daemon log**: `/mnt/tb710_gpp/guard.log`
- **Bridge config**: `/data/user/0/com.hihonor.gameassistant/files/tb710_gpp_bridge.conf`
- **Persistent config**: `/data/adb/tb710_gpp_enhance/` (`global.conf`, `per_app.conf`, `game_whitelist.txt`, `vpp_whitelist.txt`)
- **Live properties**: `vendor.gpp.sgsr.enable` (`0..4`), `vendor.gpp.hdr.enable` (`0..6`), `vendor.gpp.hdr.params`, `vendor.gpp.frc.interp.factor` (`0..3`), `vendor.gpp.deadlock_guard` (`1` default)

</details>

---

## Clean Uninstall

Uninstall in KernelSU Manager and reboot: `uninstall.sh` stops the daemon, resets all in-memory properties, cleans `/data/adb/tb710_gpp_enhance` and VPP `Settings.Global` keys, and the read-only `overlay`/tmpfs mounts vanish cleanly on reboot.

---

## Feedback & Community

- **Maintainer**: GitHub [**@Menghua-ovo**](https://github.com/Menghua-ovo) / Coolapk [**@使一颗心免于哀伤_**](https://www.coolapk.com/u/2890594)
- **Bug Reports**: Include your MagicOS 10 port build version, `/mnt/tb710_gpp/status.log`, `/mnt/tb710_gpp/guard.log`, and repro steps. Full history in [CHANGELOG.md](CHANGELOG.md).
- **Community**:
  - QQ Group [**Project MHT · Menghua Modding Community**](https://qm.qq.com/q/8QIkbbEARG) (`1139289736`) — multi-project open-source & Android modding group maintained by the author (with a dedicated `TB710FU` folder for Xiaoxin Pad Pro GT modules & resources)
  - QQ Group [**MagicOS 10 Port (TB710FU)**](https://qm.qq.com/q/s65uJePlgA) (`1070958649`) — Xiaoxin Pad Pro GT MagicOS 10 port discussion group

## Acknowledgements

- Special thanks to **Enki** (GitHub [**@NandaNg314**](https://github.com/NandaNg314) / Coolapk [**@Enki_Ng**](https://www.coolapk.com/u/3130833)) — his earlier OriginOS 7 module work provided valuable inspiration and reference for this project.

## License & Disclaimer

- **Original code & artifacts ([GNU GPL-2.0](./LICENSE))**: `src/`, `bin/`, `files/TB710GPPBridge.apk`, `webroot/`, `tools/`, `sepolicy.rule`, and module scripts are licensed under [GNU GPL-2.0](./LICENSE).
- **Derived stock policy (excluded from GPL-2.0)**: `files/gppservice.policy` derives from stock `/system_ext/etc/seccomp_policy/gppservice.policy` (retaining original AOSP Apache-2.0 / Qualcomm notices) with minimal Adreno 750 syscall additions.
- **Zero proprietary binaries redistributed**: `libvppcommon.so`, `libgppvppgfrcplussession.so`, and `libqc2vppfilter.so` are read directly from the user's device at runtime and are never stored in this repo.
- **Disclaimer**: Provided free **"AS-IS"** under GPL-2.0 without warranty. Never pay third parties for this module. Keep backups and recovery access ready; monitor device thermals under concurrent upscaling/FRC workloads.
