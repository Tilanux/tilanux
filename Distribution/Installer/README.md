# Tilanux Installer

Installs Tilanux from the live system onto a disk. It starts with the live
session in the compositor's installation presentation, with the choice to
try the system first. On a system without `/run/live/medium` it exits with a
message; the installed system does not ship it.

The installer erases the chosen disk, copies the live image onto it, creates
the first user and installs the boot loader. The work is done as root by
`tilanux-installer-service`, a D-Bus activated system service, which only
runs from a live medium.

## Live presentation

The live session has one compositor and one installer process with one
window. Try Tilanux asks the shell for the desktop presentation through
`org.tilanux.LiveShell`; the installer keeps running and its window is
suspended while the desktop is shown. "Install Tilanux" in the launcher, or
any other start, reaches the running installer through
`org.tilanux.InstallerWindow` and requests the installation presentation
again. The shell then emits `InstallationRequested`. The installer drops
passwords, the partition plan and the disks it read, returns to its chooser
(or to the result page after a successful installation), and answers
`installationPrepared` for that generation. Disk Utility opens through
`LiveShell.launchUtility`, so it joins the utility stack over the installer.
The application menu has no quit command. Quit and close return to the
chooser from a configured step and otherwise offer Try Tilanux. Neither does
anything while a job runs or the presentation is changing.

## Source layout

- `application/`: `tilanux-installer`. The window and its pages present the
  steps; `InstallationWorkflow` holds the step logic and the reviewed
  choices, `DestinationDiscovery` the disks and layouts asked for,
  `LanguageConfiguration` and `RegionalConfiguration` the languages and time
  zones, and `InstallationClient` talks to the service and follows its job.
- `contracts/`: the installation request and the disk layout and partition
  plan that the application sends and the service checks, with their D-Bus
  encoding.
- `service/`: `tilanux-installer-service`. `InstallationRequestHandler`
  publishes `org.tilanux.Installer`, checks and authorizes each request and
  runs `InstallationExecution` on a thread of its own. The execution
  confirms that the destination's identity and layout are still the
  reviewed ones, then runs the stages in order (target preparation,
  partition creation, target mounts, extraction of the live image, target
  configuration, account creation, live package removal, boot loader
  installation and the initramfs) through `InstallationCommands`, which logs
  every command, checks its exit status and refuses to run once the
  destination disk changes. A failure reports which parts of the disk may
  have been changed; nothing is rolled back. `TargetPackages` asks the
  target's dpkg and installs missing packages from the medium.
- `data/`, `po/` and `tests/`: the desktop entries, the translations and the
  tests.

## Dependencies

The installer uses TilanuxUI; GoogleTest for the tests. At run time
the service needs util-linux, fdisk, e2fsprogs, dosfstools and squashfs-tools.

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
