# Native application development

The initial SDK targets AMD64 Debian 13, C++20, GCC 14 and Debian's
libstdc++ with its default C++11 ABI. Use matching headers and libraries
from one signed archive. Applications using a different C++ runtime,
nondefault packing or an incompatible standard library ABI require a
separate port.

| Development package | CMake package | Targets |
| --- | --- | --- |
| `tilanux-foundation-dev` | `TilanuxFoundation` | `Tilanux::Foundation`, `Tilanux::LaunchServices` |
| `tilanux-ui-dev` | `TilanuxUI` | `Tilanux::UI`, `Tilanux::CoreGraphics` |
| `tilanux-framework-dev` | `TilanuxSystem` | `Tilanux::System`, `Tilanux::Resources` |
| `tilanux-framework-dev` | `TilanuxFiles`, `TilanuxPdf` | `Tilanux::Files`, `Tilanux::FilesThumbnails`, `Tilanux::Pdf` |
| `tilanux-framework-dev` | `TilanuxClients` | Request individual components such as `appearance` or `bluez` |

`find_package(TilanuxClients 2.1 REQUIRED COMPONENTS udisks)` exports
`Tilanux::UDisksClient`. Include `<tilanux/udisks/Model.h>` for storage
inventory. The runtime client lives in `tilanux-system-clients`. Installation
planning and its authorization remain private to the installation domain.

## Document List

[Document List](../Developer/Examples/DocumentList) is a standalone CMake
project. The package workflow mounts just that directory and a signed
repository in a fresh build container. The program is excluded from the
system product. Its desktop entry accepts local files through `%F`.
Ordinary launches create a window per invocation and inherit the Wayland
activation token. The headless `--verify` mode exercises layout and rendering.
Interactive file selection and notification delivery require a user session.

```cmake
find_package(TilanuxUI 1 REQUIRED)
find_package(TilanuxSystem 2 REQUIRED)
target_link_libraries(document-list PRIVATE Tilanux::UI Tilanux::System)
```

## Ownership and interaction

Create one `tilanux::ui::Application` on the event thread before windows
and remove windows before destroying it. Use the desktop filename without
`.desktop` for the application ID. Supply a separate gettext domain if
needed. Window and view appearance modes inherit by default. Passing
`std::nullopt` restores inheritance. Query semantic colors while painting.

A window owns its content view. A view owns its children. Keep the menu
alive while a window uses it. Bind printable shortcuts to menu rows through
`Menu::bindCommand`. Bind special keys and domain-specific input with
`Window::addShortcut`. Provide accessible names for glyphs. View roles,
selection state and keyboard focus are available in process. These semantics
alone do not establish screen-reader coverage.

Use `ActionButton` for a custom control with native keyboard and pointer
activation. Use `CardField` for Return, Shift+Return and Escape handling
in a floating document search panel. `runSingleWindow` publishes a utility
after it owns its application service name. Document applications handle
`launchRequested` and `quitRequested` explicitly so they can prompt for
unsaved work.

Keep a `FileChooser` alive through the portal response. Closing it or
destroying the parent cancels the request. Notification callbacks stop
when their `tilanux::system::Notifications` owner is destroyed. A nonzero
notification ID indicates server acceptance. Only the user and the server
control presentation.

## Compatibility

Foundation, LaunchServices, CoreGraphics and TilanuxUI use SONAME major 1.
SystemServices uses major 2 for the transition from the pre-SDK libraries. Incompatible changes
to public layouts, symbols or calling conventions require a new SONAME and
a rebuild of consumers. The package manifest fingerprints dependencies
transitively. Keep header-only changes and inline functions in that review.
Installed APIs for application views, controls and system clients are the
developer interface. Test drivers, trusted connections, embedded host and
GPU integration ship in `tilanux-platform-dev` and can change with the platform. The SDK
supplies no WindowServer sources or private compositor headers.
