# File Presentation

`tilanux-file-presentation` owns the system's file-presentation capabilities,
independently of the optional Files application:

- the file chooser portal backend (`org.tilanux.FileChooser`);
- Quick Look previews (`org.tilanux.FilePreview`);
- the desktop file surface, drawn on the session's trusted connection
  (`tilanux_shell_v1` desktop role) over the `--desktop-socket` path.

It also builds `libfilepresentation`, the shared file-browsing library
(listing, the folder model, thumbnails, file operations, MIME and the shared
views and dialogs). The Files browser (`tilanux-filemanager`) links this
library and adds the browser window, its navigation and the
`org.freedesktop.FileManager1` service; it is a recommendation, not a
requirement, of the system. Removing it leaves the chooser, the previews and
the desktop surface working. A folder opened from the desktop is handed to
the browser over `org.freedesktop.FileManager1`; without the browser a
notification asks to install Files. `tests/WithoutBrowserTest.cpp` checks
all of this on a bus where the browser cannot run.
