# Physical hardware results — 26 December 2026

These are observations from the development Kodeck, not upstream benchmark claims or a product guarantee.

| Component | Result |
| --- | --- |
| Linux kernel | Native Linux 7.2.4 NOMMU booted on the ESP32-S3; local login as uid 1000. |
| Display | Kernel framebuffer registered at 320×240 RGB565. Initial horizontal mirror corrected with a board-specific ILI9341 MADCTL patch; owner confirmed normal orientation. |
| Touch and buttons | FT6336U and GPIO inputs registered; owner confirmed touch and stick initialized. |
| Wi-Fi | STA association and DHCP, file transfer via local HTTP. No claim of Wi-Fi throughput benchmark. |
| Audio | Native IPC PCM → ESP-IDF I²S → MAX98357A. Test tone played and owner confirmed output. |
| Battery and USB ADC | Example on one board: estimated battery 4230 mV, USB 4850 mV, not precision-calibrated. |
| htop | Native htop 3.3.0 ran interactively; whole-system RAM total was about 7.64 MiB. Per-process VIRT/RES is misleading on this NOMMU kernel; do not treat it as accurate. |
| Workspace | Renderer self-test and local PTY interactive shell test passed. Four themes, keyboard, real shell and launcher built. Boot logs confirmed workspace running as uid 1000 with a separate root Wi-Fi scan service, no startup error. |
| GUI scan/htop | UI implementation is present; final on-display interactive scan and htop color rendering remain for physical user verification. |
| Nano-X | Server and original launcher ran after replacing unavailable epoll/timerfd with poll and adapting the framebuffer. Severe contiguous allocation failures made further work impractical. Experiment stopped; patch retained. |

## ADC observations

After physically repositioning the joystick, recorded X center 1908 and endpoints 469 / 3379, approximately symmetric. Later at apparent neutral it drifted down toward 286, while Y remained near 2041. Disabling the Linux STA interface changed sampled X only slightly (roughly 278–280); this was not enough to restore the prior neutral center. The sample did **not** isolate the analog hardware, supply, startup capture, or prove radio power-off. A reliable hardware diagnosis requires fixed stick position, repeated samples under controlled supply conditions and a scope at the rail/wiper. Do not infer a production defect from this single prototype.

## Memory limitation

While Nano-X was running, the allocator failed to provide a contiguous 64 KiB region despite about 2.3 MiB aggregate free memory. A later second GUI process requested ~319 KiB contiguous and failed. On NOMMU, total free bytes do not guarantee a sufficiently large continuous allocation. The final workspace uses only one framebuffer buffer and a tiny separate PTY child. We kept the lightweight version, rather than inventing another desktop environment.

The public combined factory image is an assembled factory package, not a live flash dump. The exact combined image was not flashed separately; the base partitions and userland binaries were tested in their original installation workflow.

