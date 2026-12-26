# Kodeck Linux — native Linux on an ESP32-S3 handheld

An experimental port of [Waiti Linux](https://github.com/paulneja/Waiti-Linux) to the Kodeck v0.5 handheld, based on the upstream 0.9.1 release. This is native Linux on Xtensa, not an emulator, not an Android container, and not a new Linux distribution.

**This is an experimental engineering project, not supported production firmware.** The console demonstrably booted Linux 7.2.4 NOMMU and ran applications on physical hardware. The separate clean combined factory image is assembled from the verified base build and the individually tested application binaries; the exact combined image has not yet been flashed as a unit.

[Build instructions](BUILD.md) · [Hardware results and limitations](RESULTS.md) · [Factory manifest](factory-manifest.json) · [Kodeck project](https://kodeck.tech/)

![Framebuffer renderer preview: four themes](workspace-themes.png)

*Software-rendered previews, not photographs of the device.*

## What worked on the console

- ESP32-S3-WROOM-1 N16R8: 16 MiB flash, 8 MiB PSRAM; Linux core plus ESP-IDF companion core.
- 320×240 ILI9341-family RGB565 SPI framebuffer, corrected panel orientation.
- FT6336U touch, analog stick, buttons, ADC readings, battery and USB voltage monitoring.
- Wi-Fi STA association and DHCP; firmware-side sound via MAX98357A / PCM playback.
- Native htop 3.3.0; local USB login, Bash/Dash and real PTY; on-screen QWERTY.
- Lightweight framebuffer desktop: four color themes, file preview, system status, application launcher, boot splash and unprivileged auto-start. The scanner service was confirmed running; final interactive Wi-Fi scan and htop rendering are not independently confirmed.

## Downloads

| File | Purpose |
| --- | --- |
| [Kodeck-Linux-factory.zip](Kodeck-Linux-factory.zip) | 16 MiB factory image with workspace and htop, checksum, manifest and flashing notes. Exact combined image is untested as a unit. |
| [Kodeck-Linux-v0.5-base.zip](Kodeck-Linux-v0.5-base.zip) | Clean base image; hardware tested with its v0.5 kernel/rootfs/etc components. First boot is not the final desktop. |
| [Kodeck-Linux-source.tar.gz](Kodeck-Linux-source.tar.gz) | Source snapshot of the modified upstream repo, excluding upstream prebuilt images. |
| [Kodeck-Linux-patches.mbox](Kodeck-Linux-patches.mbox) | Kodeck changes as an ordered Git patch series against upstream commit `032a36b`. |
| [workspace-overlay.tar.gz](workspace-overlay.tar.gz) | Final workspace, PTY helper, scanner, init script, htop and install notes. |
| [htop-3.3.0.tar.xz](htop-3.3.0.tar.xz) | Pristine upstream htop source; [NOMMU patch](htop-nommu.patch) and [build recipe](build-htop.sh). |
| [nanox-kodeck.patch](nanox-kodeck.patch) | Experimental Nano-X adapter patch against pinned upstream; not the final GUI. |

## Flashing

Read [BUILD.md](BUILD.md) first. Full factory flashing erases all 16 MiB including existing user files and Wi-Fi settings. Make your own backup before proceeding, verify the hardware target and download checksum. Do not flash to ESP32-C3 or another ESP32-S3 board with different wiring.

Default factory console accounts are local demonstration accounts only. Change their passwords before enabling any network service. SSH/Telnet are disabled by default; SSH authentication is set to key-only when enabled. No personal Wi-Fi profile, device dump, private SSH key, or unit-specific joystick calibration is included.

## What did not work well

The original Nano-X window server and launcher were ported and ran as separate processes. The tiny display and severe contiguous-memory allocation failures under NOMMU made the multi-process desktop impractical. We intentionally stopped that direction and retained the simpler framebuffer workspace. This project is presented as an experiment, not a fully general desktop environment.

## Credits and licensing

Huge credit to **Paul Neja and the Waiti Linux contributors** for the native ESP32-S3 Linux port; to [Max Filippov](https://github.com/jcmvbkbc) for the Xtensa and ESP32 Linux work; and to Linux, Buildroot, Espressif, htop and Microwindows contributors. The Kodeck board integration and experimental userspace were developed with AI assistance, tested on a physical Kodeck and iterated from real serial logs and hardware feedback.

Original [LICENSE](LICENSE) and [NOTICE](NOTICE) are retained. The Linux kernel and its patches retain GPL-2.0 terms; other components retain their original licenses. Kodeck-specific C utilities carry the licensing notices in source. Nano-X remains an upstream-derived experiment, not a Kodeck invention.

## Demo video and article

A hands-on video and the engineering article will be added after recording. No video or benchmark result is claimed that has not been measured.

