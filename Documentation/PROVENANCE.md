# Provenance of the initial import

Every source below was imported from its TitaniumOS repository's
maintained HEAD as a plain tree (git archive), preserving file modes and
symbolic links, without importing any Git history. The TitaniumOS
repositories remain untouched as historical references.

| Monorepo path | Source repository | Imported revision | Subject |
|---|---|---|---|
| `System/Frameworks/TilanuxUI`, `System/Graphics/CoreGraphics` | `TitaniumOS/titanium-toolkit` | `6bfffe9a` | Tests: the fail marker's migrated hash, and the URL's wider glyphs |
| `System/Frameworks/SystemServices` | `TitaniumOS/titanium-framework` | `43b2f272` | PackageKit tests: the package id sits at index 2 of the a(uuss) entry |
| `System/Graphics/Compositor`, `System/Shells` | `TitaniumOS/titanium-compositor` | `8527204f` | Tests: the Silver geometry, and the search list after the rename |
| `System/Services/Session` | `TitaniumOS/titanium-core` | `f3684c4b` | Tests: the sorted scope names answer the titanium rename |
| `System/Services/DisplayManager` | `TitaniumOS/titanium-dm` | `03ac3c48` | daemon: wait 150 s for a session's display and log takeover failures |
| `System/Compatibility/Qt` | `TitaniumOS/qt-plugins` | `dc284a84` | Follow the accent and the Silver palette in Qt applications |
| `System/Services/DesktopPortals` | `TitaniumOS/xdg-desktop-portal-titanium` | `c2143a6d` | Tests: a mode change announces the accent colour beside the scheme |
| `apps/store` | `TitaniumOS/store` | `bad64baa` | The description a populated catalog carries, converted instead of fatal |
| `System/Applications/SystemSettings` | `TitaniumOS/settings` | `72c56d2c` | Settings' own catalog entry: first-party AppStream metainfo |
| `System/Applications/Files` | `TitaniumOS/filemanager` | `088d923a` | Files' own catalog entry: first-party AppStream metainfo |
| `System/Applications/Terminal` | `TitaniumOS/terminal` | `ef80bca7` | Terminal's own catalog entry: first-party AppStream metainfo |
| `System/Applications/ActivityMonitor` | `TitaniumOS/system-monitor` | `4d987c4d` | System Monitor's own catalog entry: first-party AppStream metainfo |
| `System/Applications/DiskUtility` | `TitaniumOS/disk-utility` | `8c23a62e` | Disk Utility's own catalog entry: first-party AppStream metainfo |
| `System/Applications/Clock` | `TitaniumOS/clock` | `c58df272` | Clock's own catalog entry: first-party AppStream metainfo |
| `System/Applications/TextEditor` | `TitaniumOS/text-editor` | `43956afa` | Text Editor's own catalog entry: first-party AppStream metainfo |
| `System/Applications/VideoPlayer` | `TitaniumOS/video-player` | `a3325e57` | Video Player's own catalog entry: first-party AppStream metainfo |
| `System/Applications/Calendar` | `TitaniumOS/calendar` | `f7b749b6` | Calendar's own catalog entry: first-party AppStream metainfo |
| `System/Applications/Calculator` | `TitaniumOS/calculator` | `85b26ee6` | Calculator's own catalog entry: first-party AppStream metainfo |
| `System/Applications/Preview` | `TitaniumOS/preview` | `48e8f649` | Preview's own catalog entry: first-party AppStream metainfo |
| `System/Services/ComputerUse` | `TitaniumOS/titanium-computer-use` | `8f8a7e58` | Adopt the Titanium identity |
| `Distribution/Installer` | `TitaniumOS/titanium-installer` | `3af8a969` | Show the shared Titanium wordmark; drop the repeated name from the headings |
| `System/Resources/Icons` | `TitaniumOS/icons` | `1a7c5518` | Adopt the Titanium identity |
| `System/Resources/Wallpapers` | `TitaniumOS/wallpapers` | `b34cffad` | Adopt the Titanium identity |
| `Distribution/Boot/Plymouth` | `TitaniumOS/plymouth-theme` | `75967329` | Show the supplied static metallic logo; fix the missing boot wordmark |
| `Distribution/Debian` | `TitaniumOS/packaging` | `13f2a005` | Store 0.1.2: the description conversion corrected, not fatal |
| `Distribution/ImageConstruction` | `TitaniumOS/titanium` (`iso/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |
| `Website` | `TitaniumOS/titanium` (`website/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |
| `Documentation` | `TitaniumOS/titanium` (`docs/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |

The paths are the current locations. The trees were later relocated with
`git mv`, so their history follows them, and every file keeps its copyright,
SPDX and upstream notices:

| Former location | Current location |
|---|---|
| `System/Library/Frameworks/Foundation` | `System/Frameworks/Foundation` |
| `System/Library/Frameworks/TilanuxUI` (`src/ui`, `src/wayland`) | `System/Frameworks/TilanuxUI` (`src/<responsibility>`, `src/platform/wayland`) |
| `System/Library/Frameworks/TilanuxUI/src/CoreGraphics` | `System/Graphics/CoreGraphics` |
| `System/Library/Frameworks/SystemServices` | `System/Frameworks/SystemServices`; `CoreServices` became `SystemInformation`, and the `SystemConfiguration` clients are named by domain |
| `System/Library/CoreServices/WindowServer` | `System/Graphics/Compositor`; its `core` and `embedded` groups became `runtime` and `toolkit_host` |
| `System/Library/CoreServices/WindowServer/SystemUIServer/shell` | `System/Shells/<Component>` |
| `System/Library/CoreServices/LoginWindow` | `System/Services/DisplayManager` |
| `System/Library/CoreServices/FileServices` | `System/Services/FileServices` |
| `System/Library/CoreServices/DesktopPortals` | `System/Services/DesktopPortals` |
| `System/Library/Services/Session` | `System/Services/Session` |
| `System/Library/Services/ComputerUse` | `System/Services/ComputerUse` |
| `System/Library/Protocols` | `System/Protocols` |
| `System/Library/Compatibility/Qt` | `System/Compatibility/Qt` |
| `System/Library/Resources/{Icons,Wallpapers,Branding}` | `System/Resources/{Icons,Wallpapers,Branding}` |
| `Distribution/Installer/{src,common,daemon}` | `Distribution/Installer/{application,contracts,service}` |

Within components, Disk Utility's sources were grouped into discovery
(`udisks`), `planning`, `execution` and presentation (`views`, `dialogs`),
and Files' desktop surface ownership is in `src/desktop`. In the installer,
`Backend` became `InstallationClient`, `Languages` and `TimeZones` became
`LanguageConfiguration` and `RegionalConfiguration`, `Installer` and
`Partitioning` became `InstallationRequest` and `PartitionPlan`,
`InstallerService` became
`InstallationRequestHandler`, `InstallJob` was divided into
`InstallationExecution` and the stage units, `Plan`'s helpers moved into the
stages that use them, and `Disks`, `Layout` and `KeepAwake` became
`StorageDeviceDiscovery`, `DiskLayoutReading` and `PowerInhibition`.

Foundation and LaunchServices derive from the base library in the toolkit
import. CoreGraphics contains the graphics and codec sources of the same
import. The application launcher and pending D-Bus calls moved from the
compositor. FileServices contains the mount and transfer services of the
file manager import. Shared Wayland XML comes from the compositor and
retains its wire names and versions. The system information utility derives
from the Tilanux About window, with hardware formatting in SystemServices' SystemInformation.
The Store appears in the import record only.

Also imported:
- `Developer/Tools/` from `TitaniumOS/.github` (`ci/`, 0868d974) —
  the local build scripts the CI workflows call.
- `System/Resources/Branding/titanium-wordmark.png` and
  `System/Resources/Branding/titanium-os-release` from the `titanium-release`
  packaging tree (`TitaniumOS/packaging` 13f2a005) —
  the shared branding resources of the release package. The imported
  wordmark was the predecessor's placeholder — lettering reading
  "Titanium" — and has since been replaced by the official Tilanux
  master (`System/Resources/Branding/Tilanux_Logo.webp`, supplied by the
  project's owner) and its reproducible derivatives; the placeholder
  file itself is gone. `System/Resources/Branding/tilanux-os-release` remains,
  migrated, as the record copy of the release identity.

The upstream derivation of the imported sources themselves — the
modern Cutefish ecosystem, the licenses and the attribution each
component carries — is documented in `Documentation/UPSTREAM.md`.

## Shared system libraries

The system information code in `System/Frameworks/SystemServices/SystemInformation` derives from
Settings' About page. Process identification originates in the compositor
shell and System Monitor. The resource readers, including the NVIDIA
interface, originate in System Monitor. The source notices and upstream
licenses continue to apply to these files. The standalone About window
uses the installed icon theme for computer artwork.
