# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Serve the exact signed candidate over TLS on the isolated VM network."""
import http.server
from pathlib import Path
import ssl


class Channel(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory='/work/installation', **kwargs)

    def copyfile(self, source, output):
        fault = Path('/work/mode').read_text().strip()
        if fault == 'truncated' and self.path == '/system.tar.zst':
            output.write(source.read(1024 * 1024))
            return
        if (fault, self.path) in (('bad-signature', '/release.sig'), ('hash', '/system.tar.zst')):
            output.write(bytes([source.read(1)[0] ^ 1]))
        super().copyfile(source, output)


server = http.server.ThreadingHTTPServer(('127.0.0.1', 8443), Channel)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain('/work/observe/fixture/ca.pem', '/work/server.key')
server.socket = context.wrap_socket(server.socket, server_side=True)
server.serve_forever()
