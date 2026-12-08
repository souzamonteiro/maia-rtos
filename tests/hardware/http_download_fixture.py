#!/usr/bin/env python3
"""Serve bounded HTTP responses for Tab5 download, redirect, chunked,
and connection-reuse tests."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
import threading

BODY_LIMIT = 64 * 1024
OVERSIZE_LENGTH = BODY_LIMIT + 1
TRUNCATED_LENGTH = 2048
TRUNCATED_BODY = (b"partial-download-fixture-" * 64)[:1024]
HEALTH_BODY = b"fixture-ready\n"
CLOSE_DELIMITED_BODY = b"x" * OVERSIZE_LENGTH
REDIRECT_INTERMEDIATE_BODY = b"intermediate-body-must-not-leak\n"
REDIRECT_FINAL_BODY = b"redirect-final-fixture\n"
CHUNKED_BODY = b"chunked-response-final\n"
KEEPALIVE_BODY_PREFIX = b"fixture-connection="


class FixtureServer(ThreadingHTTPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, server_address, request_handler):
        super().__init__(server_address, request_handler)
        self._connection_lock = threading.Lock()
        self._next_connection_id = 1

    def next_connection_id(self):
        with self._connection_lock:
            connection_id = self._next_connection_id
            self._next_connection_id += 1
            return connection_id


class FixtureHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def setup(self):
        super().setup()
        self.fixture_connection_id = self.server.next_connection_id()

    def do_GET(self):
        if self.path in ("/ka1", "/ka2"):
            self.protocol_version = "HTTP/1.1"
            is_final = self.path == "/ka2"
            label = b"second" if is_final else b"first"
            body = (KEEPALIVE_BODY_PREFIX +
                    str(self.fixture_connection_id).encode("ascii") +
                    b" " + label + b"\n")
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Connection", "close" if is_final else "keep-alive")
            self.end_headers()
            self.wfile.write(body)
            self.wfile.flush()
            self.close_connection = is_final
            return
        if self.path == "/chunked":
            self.protocol_version = "HTTP/1.1"
            self.send_response(200)
            self.send_header("Transfer-Encoding", "chunked")
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(b"11;fixture=first\r\nchunked-response-\r\n")
            self.wfile.flush()
            self.wfile.write(b"6\r\nfinal\n\r\n")
            self.wfile.flush()
            self.wfile.write(b"0\r\nX-Fixture-Trailer: accepted\r\n\r\n")
            self.wfile.flush()
            return
        if self.path == "/redirect":
            self.send_response(302)
            self.send_header("Location", "/final")
            self.send_header("Content-Length",
                             str(len(REDIRECT_INTERMEDIATE_BODY)))
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(REDIRECT_INTERMEDIATE_BODY)
            self.wfile.flush()
            return
        if self.path == "/final":
            content_length, body = len(REDIRECT_FINAL_BODY), REDIRECT_FINAL_BODY
        elif self.path == "/oversize":
            content_length, body = OVERSIZE_LENGTH, b""
        elif self.path == "/truncated":
            content_length, body = TRUNCATED_LENGTH, TRUNCATED_BODY
        elif self.path == "/health":
            content_length, body = len(HEALTH_BODY), HEALTH_BODY
        elif self.path == "/close":
            content_length, body = None, CLOSE_DELIMITED_BODY
        else:
            self.send_error(404)
            return

        self.send_response(200)
        if content_length is not None:
            self.send_header("Content-Length", str(content_length))
        self.send_header("Connection", "close")
        self.end_headers()
        if body:
            self.wfile.write(body)
            self.wfile.flush()

    def log_message(self, format_string, *args):
        connection = (" connection=%d" % self.fixture_connection_id
                      if self.path in ("/ka1", "/ka2") else "")
        print("%s%s - %s" % (
            self.client_address[0], connection, format_string % args), flush=True)


def create_server(bind_address, port):
    address = ipaddress.IPv4Address(bind_address)
    if address.is_unspecified or address.is_multicast:
        raise ValueError("bind address must name one specific IPv4 interface")
    if not 0 <= port <= 65535:
        raise ValueError("port must be between 0 and 65535")
    return FixtureServer((str(address), port), FixtureHandler)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind-address", required=True,
                        help="specific local IPv4 address; wildcard binds are refused")
    parser.add_argument("--port", type=int, default=18080)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    try:
        server = create_server(args.bind_address, args.port)
    except (ValueError, OSError) as error:
        parser.error(str(error))
    print("HTTP fixture listening on %s:%d" % server.server_address, flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
