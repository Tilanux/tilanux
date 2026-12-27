# Tilanux Plymouth Theme

The boot splash of Tilanux: the static metallic Tilanux logo, centered
on a pure black screen, above the indeterminate loading indicator near
the bottom. Also the GRUB theme of the boot menu, and the installed
system's GRUB defaults: a hidden menu and a quiet kernel command line.

## Design

The authoritative logo asset is `tilanux-logo/logo.png`: the official
metallic Tilanux wordmark, derived from the committed master
(`System/Resources/Branding/Tilanux_Logo.webp`) by `System/Resources/Branding/make-derivatives.sh`
— its transparent padding cropped, downscaled once with an area-average
filter to 845 px wide (845 × 132), the maximum size it is ever rendered
at, encoded as a lossless PNG. It is
shown centered at about 22% of the screen width (the 1920x1080 design
reference) and never animated: no fades, no movement, no effects. The
scale is the smaller of the display's two design-normalized factors, so
the logo keeps its proportions and its maximum size on standard,
high-resolution and ultrawide displays alike.

The loading indicator is the original design's bar, unchanged: a thin
translucent 220x3 track with rounded ends, near the bottom center 12%
of the screen height above the bottom edge, with an 88-pixel metallic
silver segment sweeping left to right across it every 1.9 seconds on
the original `cubic-bezier(.45,0,.2,1)` easing, clipped to the track,
repeating for as long as the splash is up. It is visible and moving
from the first frame; it is never a determinate progress bar.

## Implementation

The theme is the Plymouth script plugin (`tilanux-logo.script`):

- `tilanux-logo/logo.png` — the static logo, drawn once, centered.
- `tilanux-logo/track.png`, `sweep.png`, `cover.png` — the loading
  indicator's translucent track, the sliding gradient segment, and the
  pure-black covers that reproduce the design's `overflow: hidden`.
- `tilanux-logo/{box,entry,bullet,lock}.png` — the password dialog of
  an encrypted boot, in the Tilanux palette.
- `tilanux-text` — the fallback for consoles without graphics, with
  the same identity.
- `grub/tilanux` — the boot menu's nine-patch frames and colors, on
  the same black background.
- `defaults/tilanux-plymouth-theme.cfg` — the installed system's
  `/etc/default/grub.d` fragment, described below.
- `defaults/plymouthd.defaults` — the Plymouth distribution defaults
  that select `tilanux-logo`. The package diverts Debian's
  `/usr/share/plymouth/plymouthd.defaults` to
  `plymouthd.defaults.debian` and installs this one in its place, so it
  never edits plymouth's conffile `/etc/plymouth/plymouthd.conf`, where
  an administrator's `plymouth-set-default-theme` choice still wins.

The sweep's easing curve is baked as a lookup table, since the script
language has no bezier solver. The bar scales with the display height;
the logo scales as described above. The splash needs no browser,
JavaScript, Python, font or network at boot — only the theme's own PNG
assets and the script interpreter built into Plymouth.

The previous implementation pre-rendered a 52-frame wordmark
introduction from the HTML design and carried its generator, the
embedded Inter ExtraLight outlines and the design files; all of that is
removed. The boot logo is the official wordmark derivative.

## Boot menu defaults

The package installs the GRUB defaults of the installed system as
`/etc/default/grub.d/tilanux-plymouth-theme.cfg`. They reach a new
installation with the package in the system payload: the installer runs
`update-grub` in the target, which reads them. No image hook or installer
step writes boot configuration.

- `GRUB_TIMEOUT=1`, `GRUB_TIMEOUT_STYLE=hidden`: no menu and no countdown.
  During the one-second hidden timeout, GRUB 2.12's menu code
  (`grub-core/normal/menu.c`, `grub_key_is_interrupt` in
  `grub-core/kern/term.c`) shows the menu when Escape or F4 is pressed or
  while a Shift key reads as held. No extra script is involved; a
  `keystatus --shift` stanza would read the same key state.
  - BIOS: the console reads Shift from the BIOS keyboard flags.
  - UEFI: the console reads Shift through the firmware's
    `EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL`, which reports a Shift held on its
    own only when the firmware exposes modifier-only key states. GRUB does
    not request that, and EDK2-based firmware (OVMF among it) does not do
    it by default, so on such firmware Shift alone may not show the menu;
    Escape does. Which keys work on which firmware is recorded only from
    the VM harness.
  - Debian builds GRUB without quick boot, so there is no `recordfail`
    and a failed boot does not open the menu on the next boot. GRUB's own
    errors are always printed, and a failed entry returns to the menu.
- `GRUB_DISTRIBUTOR="Tilanux"` and `GRUB_THEME`: the entry names and the
  Tilanux GRUB theme.
- `GRUB_DISABLE_OS_PROBER=false`: the menu lists the other operating
  systems `os-prober` finds, if it is installed. It reads other partitions
  read-only through `grub-mount`. On a virtual-machine host whose guests
  use raw partitions or LVM volumes, set it back to `true`.
- `GRUB_CMDLINE_LINUX_DEFAULT` adds `quiet loglevel=3 splash
  plymouth.force-scale=1 vt.global_cursor_default=0`. Kernel messages
  less severe than critical are kept off the console and stay in the
  journal; with `quiet`, systemd still shows failed units on the console
  (`systemd.show_status` defaults to `error`), and an emergency or rescue
  shell ends the splash.

The entries keep Debian's `Loading Linux …` and `Loading initial ramdisk …`
lines. Debian's `10_linux` hardcodes `quiet_boot="0"` (GRUB is configured
without `--enable-quiet-boot`), no `GRUB_` variable controls them, and
`/etc/grub.d/10_linux` is a `grub-common` conffile: editing it from this
package would break Debian policy and make dpkg prompt on GRUB updates, and
a diverted copy would stop following Debian's fixes to it.

The grub-btrfs snapshot submenu (`/etc/grub.d/41_snapshots-btrfs`) is part
of the same menu and is reachable whenever the menu is shown.

## Licensing

The script theme is adapted from the Cutefish boot theme (Uri Herrera,
Frederic Gaudet; GPL-2.0-or-later) and keeps its copyright and license.
The logo asset is the Tilanux project's supplied wordmark. As the
package's `debian/copyright` records, `tilanux-logo` and `tilanux-text`
are distributed under GPL-2.0-or-later, and the GRUB theme (`grub`) and
the GRUB defaults (`defaults`) are original work of Asaad Khan under
LicenseRef-Tilanux-Proprietary.
