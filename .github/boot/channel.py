# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Serve only the signed full release on the CI machine's loopback interface."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import ssl


class Channel(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path not in {'/release.json', '/release.sig', '/manager.efi', '/installed.efi',
                             '/recovery.efi', '/recovery.runtime', '/system.full'}:
            return self.send_error(404)
        file = Path('bootstrap/A') / self.path[1:]
        size = file.stat().st_size
        request = self.headers.get('Range')
        match = re.fullmatch('bytes=([0-9]+)-', request) if request else None
        start = int(match[1]) if match else 0
        if start >= size:
            return self.send_error(416)
        self.send_response(206 if match else 200)
        if match:
            self.send_header('Content-Range', f'bytes {start}-{size-1}/{size}')
        self.send_header('Content-Length', str(size - start))
        self.end_headers()
        with file.open('rb') as source:
            source.seek(start)
            while block := source.read(1024 * 128):
                self.wfile.write(block)


def serve():
    channel = ThreadingHTTPServer(('127.0.0.1', 9443), Channel)
    tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.load_cert_chain('recovery/usr/lib/tilanux/channel.pem', 'keys/server')
    channel.socket = tls.wrap_socket(channel.socket, server_side=True)
    return channel
