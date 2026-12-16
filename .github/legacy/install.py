# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Guest-only client for the original live ISO's system bus installer."""

import secrets
from pathlib import Path

import dbus
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

disk = Path('/sys/block/vda')
if (not Path('/sys/firmware/efi').exists() or not Path('/run/live/medium/fixture.py').samefile(__file__)
        or (disk / 'serial').read_text().strip() != 'TilanuxFixture'
        or int((disk / 'size').read_text()) != 24 * 1024**3 // 512 or any(disk.glob('vda*'))):
    raise SystemExit('Fixture refused unexpected target')

DBusGMainLoop(set_as_default=True)
loop = GLib.MainLoop()
name = 'org.tilanux.Installer'
service = dbus.Interface(dbus.SystemBus().get_object(name, '/org/tilanux/Installer'), name)
result = []


def finished(success, message):
    result.append(success)
    if not success:
        print(message)
    loop.quit()


service.connect_to_signal('Finished', finished)
service.Install(dbus.Dictionary({
    'disk': '/dev/vda', 'hostName': 'baseline', 'userName': 'fixture',
    'fullName': 'Fixture User', 'timeZone': 'Europe/London', 'password': secrets.token_hex(24)
}, signature='sv'))
loop.run()
if not result[0]:
    raise SystemExit('Fixture refused by installer')
print('Fixture installed')
