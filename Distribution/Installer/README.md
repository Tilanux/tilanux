# Tilanux Installer

Installs Tilanux onto a disk from the installation environment. The
installation ISO boots straight into the installer: the compositor runs with
`--role installation` and the installer is its one window, with no desktop
presentation and no "Try Tilanux".

The installer erases the chosen disk, writes the system onto it and installs
the boot loader. It creates no account and configures nothing personal: the
first account, the time zone, the locale and the keyboard are the Setup
Assistant's, in the installed system. The installer's own language choice
travels with the request only as a preselection hint. The work is done as root
by `tilanux-installer-service`, a D-Bus activated system service, which runs
only in the installation environment.

## The installer window

The installation session has one compositor, built for the Installation role,
and one installer process with one window. "Install Tilanux" in the launcher,
or any other start, reaches the running installer through
`org.tilanux.InstallerWindow`, which brings its window forward. The installer
asks the Installation shell for Disk Utility through
`org.tilanux.InstallationShell.launchUtility` (`base/InstallationShell.h`). The
shell answers only the verified installer process and starts Disk Utility with
an activation token the compositor issues for the utility stack, so it opens
over the installer window. A refused or failed request is reported to the user;
the installer never starts Disk Utility another way. The application
menu has no quit command: the installer is the whole installation session. Quit
and close return to the chooser from a configured step and otherwise do nothing;
neither acts while a job runs.

## Source layout

- `application/`: `tilanux-installer`. The window and its pages present the
  steps (language, utilities, destination, manual partitioning, review,
  progress and result); `InstallationWorkflow` holds the step logic and the
  reviewed choices, `DestinationDiscovery` the disks and layouts asked for,
  `LanguageConfiguration` the installer's own language, and
  `InstallationClient` talks to the service and follows its job.
- `contracts/`: the installation request and the disk layout and partition
  plan that the application sends and the service checks, with their D-Bus
  encoding.
- `service/`: `tilanux-installer-service`. `InstallationRequestHandler`
  publishes `org.tilanux.Installer`, checks and authorizes each request and
  runs `InstallationExecution` on a thread of its own. The execution first
  checks the medium's system payload (`system/filesystem.squashfs`) against
  its manifest (`system/payload.manifest`, format in
  `PayloadVerification.h`) and refuses a damaged medium before anything is
  written. It then confirms that the destination's identity and layout are
  still the reviewed ones and runs the stages in order (target preparation,
  partition creation with the Btrfs subvolumes `@` and `@home`, target
  mounts, extraction of the verified payload, target initialisation, boot
  loader installation and the initramfs). The payload holds the operating
  system only, so nothing is removed from the target. `TargetConfiguration`
  initialises the target as a machine of its own: an fstab mounting every
  file system by UUID and each Btrfs subvolume by name, a new machine ID,
  the first-boot setup state through the target's own
  `tilanux-setup-state set-pending` (with the installer's language and
  keyboard as hints) and recovery protection through the target's own
  `tilanux-recovery enable`, whose layout check must agree with the
  reviewed plan. Nothing of the installation environment (network
  connections, locale, keyboard, time zone, host name) is written into the
  target. `BootloaderInstallation` records GRUB's debconf settings, installs
  the platform's boot loader package from the medium's offline pool
  (`system/offline-pool`, through `TargetPackages`) and runs the target's
  `grub-install` and `update-grub`; the target's own `update-initramfs`
  then regenerates its initramfs. The stages run through
  `InstallationCommands`, which logs every command, checks its exit status
  and refuses to run once the destination disk changes. Success is reported
  only after every stage, the unmounting of every target mount and a final
  sync. A failure reports which parts of the disk may have been changed;
  nothing is rolled back.
- `data/`, `po/` and `tests/`: the desktop entries, the translations and the
  tests.

## Dependencies

The installer uses TilanuxUI; GoogleTest for the tests. At run time
the service needs util-linux, fdisk, e2fsprogs, btrfs-progs, dosfstools and
squashfs-tools.

```sh
sudo apt install cmake pkg-config libgtest-dev
```

## Build and install

```sh
mkdir build
cd build
cmake -DCMAKE_INSTALL_PREFIX=/usr ..
make
sudo make install
```

## Tests

```sh
cmake -DBUILD_TESTING=ON ..
make
ctest --output-on-failure
```

## License

BSD-3-Clause; see [LICENSE](LICENSE).
