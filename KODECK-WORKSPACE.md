# Kodeck Workspace (experimental Linux framebuffer shell)
Tested on Kodeck ESP32-S3 Linux 7.2.4 NOMMU, non-root user kodeck. This application does not modify the kernel, flash partitions, network settings or joystick calibration. Native binary installed in /home/kodeck/kodeck-workspace. Start from the local console with ~/kodeck-workspace.
- Terminal launches real Bash through a local Unix PTY. htop launches the installed native htop. System info runs kodeck-fetch.
- Touch or calibrated joystick + A selects. X toggles QWERTY keyboard, B closes the current terminal and returns to applications, Y sends Escape, L backspace and R Enter. On-screen keyboard provides shift, symbols, Ctrl and arrows.
- Files supports read-only navigation and text previews; system, Wi-Fi status, controls and audio test remain accessible.
- Simple ANSI renderer supports cursor position, erase, basic colors and alternate screen, not full xterm; htop visual and touch validation pending on actual display.
- Test: --selftest (renderer/input), --pty-test (actual interactive shell), --preview PATH PAGE (host PPM).

## Video edition
- Four themes: Midnight, Ice, Terminal green, Amber. Home Y or bottom bar cycles; Menu > Themes selects and saves in ~/.workspace-theme.
- Terminal foreground, background, inverse attributes use the selected palette; ANSI colors get a minimum readability correction. The framebuffer buffer is single-copy, and the separate /home/kodeck/.kodeck-pty helper avoids allocating a second GUI image when spawning Bash.
- S99kodeck-workspace launches the GUI as uid/gid kodeck and a fixed-function root scan service. The service is installed at /etc/kodeck-wifiscan, accepts exactly one scan request on a local Unix socket restricted to UID 1000, and returns nearby SSIDs and signal/security. It never accepts a path, command, credential or arbitrary shell input. When the interface was down before scanning, it restores the down state afterward. It does not modify saved Wi-Fi configuration.
- Stop with root `/etc/init.d/S99kodeck-workspace stop`; disable boot by renaming that specific init file. No kernel/flash repartition is required.
- Nano-X experiment: native server and launcher ran, but NOMMU fragmentation and the tiny screen made it impractical. User requested reverting to Workspace. Nano-X source patch and build artifacts remain separate under build-output/kodeck-v05.Yih5fg/nanox-test and microwindows; do not auto-start Nano-X.
