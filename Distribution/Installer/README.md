# Tilanux Installer

Installs Tilanux from the live system onto a disk. It opens full screen when
the live session starts, with the choice to try the system first; "Install
Tilanux" in the launcher brings it back.

The installer erases the chosen disk, copies the live image onto it, creates
the first user and installs the boot loader. The work is done as root by
`tilanux-installer-service`, a D-Bus activated system service, which only
runs from a live medium.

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
  runs `InstallationExecution` on a thread of its own. The execution runs
  the stages in order (target preparation, partition creation, target
  mounts, target configuration, account creation, live package removal and
  boot loader installation) through `InstallationCommands`, which logs every
  command and refuses to run once the destination disk changes.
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
