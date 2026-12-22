# Onyx iOS 26 adaptation: POCO F7 / Redmi Turbo 4 Pro

English | [简体中文](README.zh-CN.md)

Boots Apple's open-source XNU kernel (xnu-12377.121.6, the kernel of iOS 26) on the T4P/F7 (codename onyx,
Snapdragon 8s gen 4) and runs the iOS 26 arm64e user space on top of it.

Built on [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel), with
arm64e, iOS 26 and onyx support added.

> Experimental. Requires an unlocked bootloader and can cost you your data or even brick the phone.
> Only try it if you are comfortable tinkering and can accept the risk.

## Status

| Part | Status |
| --- | --- |
| CPU | The current verified SM8735 Onyx boot uses one core. Donor Oryon/full-SMP/DVFS claims do not establish support on this target |
| Boot | EFI loader, started from Mu-Silicium UEFI; the iOS image lives in system storage |
| System | iOS 26 reaches the home screen; touch is partial, system-app registration and resprings remain under investigation; a 64 GiB writable data volume is mounted on flash |
| GPU | Adreno 825 not powered up. Metal should soon go through metal2vulkan (Metal → Vulkan), then Turnip, then our kernel driver, and runs on the Adreno |
| Liquid Glass | Core shaders dont translate correctly issues still need debugging |
| Audio | Speaker playback path (ADSP, AudioReach, CS35L43 amplifiers) ; system sounds and microphones are in progress |
| Battery | Fuel gauge not reported to iOS |
| Wi-Fi / Bluetooth | Bluetooth . Wi-Fi gets as far as WMI, but the firmware dies in most runs. Note: the Wi-Fi driver in the current kernel source is a temporary stand-in (not work)|
| HDR, camera, modem | Not started |

## Layout

| Directory | Contents | Licence |
| --- | --- | --- |
| `kernel/` | `xnu-12377.121.6-dada.patch`: every kernel change against Apple's xnu-12377.121.6; `apply.sh` makes the kernel tree | APSL 2.0 |
| `base/` | HakiOS kernel repository with our changes: EFI loader (`xnuloader/`), build and flashing tools (`tools/dada-*.sh`), device configs, docs | HakiOS's (APSL 2.0) |
| `userland/` | HakiOS user space with our changes: iOS 26 bring-up, injection, Metal plug-in, audio HAL plug-in | HakiOS's (APSL 2.0) |
| `uefi-dada/` | dada's UEFI: our patch to 7Night-kqx/uefi-dada (starts our XNU loader), `apply.sh`, build environment Dockerfile | BSD-2-Clause-Patent |
| `gpu2/` | GPU path: patches to metal2vulkan, UniXNU NativeMetal and Mesa Turnip, plus build scripts | Each patch keeps the licence of the project it changes (see NOTICE.md) |
| `tools/` | `export-from-work.sh` re-exports this repository from the working trees; `check-publishable.sh` looks for anything that must not be published before a commit | MIT |

## Not included

This repository contains no binaries or firmware from Apple, Qualcomm, Xiaomi or anyone else.

## Acknowledgements

- [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel): the foundation of this project
- [UniXNU](https://github.com/UniXNU/UniXNU): NativeAdreno / NativeMetal, Ath12kWifi, Snapdragon platform reference
- [Data A Live](https://github.com/ShueiTsuki/data-a-live): reference for GPU, audio and CPU clocks of iOS on Snapdragon
- [metal2vulkan](https://github.com/steelbrain/metal2vulkan): the Metal-to-Vulkan translation layer
- [Mesa](https://mesa3d.org/) (Turnip / freedreno)
- [Project Silicium / Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium)
- [uefi-dada](https://github.com/7Night-kqx/uefi-dada): the Mu-Silicium port to the Xiaomi 15
- Linux's msm, ath12k and qcom drivers: reference for register layouts and bring-up order

The drivers are written from Linux's public descriptions. See NOTICE.md for details.

Apple, iOS and Metal are trademarks of Apple Inc. This project is not affiliated with Apple, Qualcomm or Xiaomi.

## Onyx system-image repair

See [the image audit and rebuild procedure](tools/onyx-image/README.md). This fork still contains Dada-specific hardware code; its presence does not establish Onyx hardware support. Do not enable Dada GPU/clock/touch settings on SM8735.

The Onyx iOS 26 source drop and build notes are in [onyx26](onyx26/README.md).
