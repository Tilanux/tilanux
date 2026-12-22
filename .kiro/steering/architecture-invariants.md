---
inclusion: always
---

# Architecture invariants and ownership

## Authority

The approved mandate "Tilanux — Source Reorganization and Installer Integration" and the spec in `.kiro/specs/installer-shell-integration/` take precedence over `plan/*.txt`. Older planning text must never restore these superseded behaviors:

- The installer reopening as an ordinary desktop window, or jumping to destination selection after desktop relaunch.
- The installer quitting after a successful Try Tilanux.
- The installation-menu Utilities dropdown, its duplicate Disk Utility action, and a visible Quit Installer action that duplicates Try Tilanux.

The safety, licensing, installation and engineering rules in `plan/rules.txt` stay valid wherever they do not conflict.

## Fixed architecture

Preserve the following: the Debian 13 base, the Debian kernel and drivers, GRUB, Plymouth, the BIOS and UEFI boot paths, the live ISO with its static SquashFS image, the temporary live user session, the native Wayland compositor and rendering stack, Foundation, LaunchServices, CoreGraphics, TilanuxUI, existing services, login and authentication, APT, the installation engine, offline installation, the partitioning modes, account and regional setup, Try Tilanux, and Keep Trying.

Never add any of the following: a second session, a second compositor or display server, another live OS or image, a second login, authentication during shell switching, a second installation engine, a setup assistant, a plugin framework, a new rendering engine, new daemons added for modularity, or a visual redesign.

## Live presentation model

- One live session and one `tilanux-compositor` process persist throughout. Installation_Presentation and Desktop_Presentation are compositions inside it.
- `ShellTransition` owns the Presentation_State (Starting, InstallationActive, PreparingDesktop, DesktopActive, PreparingInstallation, TransitionFailed) and the transition generations.
- Installation job state comes only from `org.tilanux.Installer`.
- Prepare the destination while the source stays usable, commit it in one scene update, then retire the outgoing composition.
- The Window_Manager's presentation scope hides out-of-scope windows without closing, minimizing or unmapping them. System_Surfaces stay visible in both presentations.
- The installer keeps one process and one window. While the desktop is active, its window is suspended by the scope, and it is restored when installation is requested again.
- Installation utilities are trusted only through compositor-issued activation tokens. Never trust app IDs, titles or PIDs alone.
- `org.tilanux.LiveShell` exists only while `/run/live/medium` exists. The installed system has no live activation path.

## Ownership map

- `System/Graphics/Compositor`: the compositor mechanisms (Wayland, output, render, scene, wm, input, Xwayland, session, secure presentation, capture). No installation or desktop policy.
- `System/Graphics/CoreGraphics`: graphics, built in the TilanuxUI project so the private Skia link is shared.
- `System/Shells/*`: shell hosting, compositions, menus, indicators, wallpaper, notifications, clipboard history, application tracking, capture, prompts, OSD, and secure presentation views. These are compiled into the compositor.
- `System/Frameworks/{Foundation,TilanuxUI,SystemServices}`: reusable primitives, the UI toolkit, and system configuration clients grouped by domain.
- `System/Services/*`: services within their existing processes and privileges.
- `Distribution/Installer/{application,contracts,service}`: the installer UI, the shared request contracts, and the privileged installation engine.
- Shells never depend on another shell's private code. Applications never depend on each other's private code. Reusable logic goes in an independently owned component.
- Package names, executables, application IDs, desktop IDs, D-Bus names, Wayland protocol IDs, public headers and include paths, CMake exports, SONAMEs and configuration paths stay unchanged.
