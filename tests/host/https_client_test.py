#!/usr/bin/env python3
import os
import socket
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading


def run_checked(arguments):
    subprocess.run(arguments, check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def create_certificates(directory):
    ca_key = os.path.join(directory, "test-ca.key")
    ca_cert = os.path.join(directory, "test-ca.pem")
    leaf_key = os.path.join(directory, "localhost.key")
    leaf_csr = os.path.join(directory, "localhost.csr")
    leaf_cert = os.path.join(directory, "localhost.pem")
    extensions = os.path.join(directory, "localhost.ext")
    with open(extensions, "w", encoding="ascii") as output:
        output.write(
            "basicConstraints=critical,CA:FALSE\n"
            "keyUsage=critical,digitalSignature,keyEncipherment\n"
            "extendedKeyUsage=serverAuth\n"
            "subjectAltName=DNS:localhost\n"
        )
    run_checked([
        "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
        "-keyout", ca_key, "-out", ca_cert, "-days", "2", "-sha256",
        "-subj", "/CN=MaiaRTOS test CA",
    ])
    run_checked([
        "openssl", "req", "-newkey", "rsa:2048", "-nodes", "-keyout",
        leaf_key, "-out", leaf_csr, "-subj", "/CN=localhost",
    ])
    run_checked([
        "openssl", "x509", "-req", "-in", leaf_csr, "-CA", ca_cert,
        "-CAkey", ca_key, "-CAcreateserial", "-out", leaf_cert, "-days",
        "2", "-sha256", "-extfile", extensions,
    ])
    return ca_cert, leaf_cert, leaf_key


class HttpsHandler(socketserver.BaseRequestHandler):
    def handle(self):
        context = self.server.context
        try:
            with context.wrap_socket(self.request, server_side=True) as conn:
                request = bytearray()
                while b"\r\n\r\n" not in request:
                    chunk = conn.recv(512)
                    if not chunk:
                        return
                    request.extend(chunk)
                conn.sendall(
                    b"HTTP/1.0 200 OK\r\nContent-Length: 13\r\n"
                    b"Connection: close\r\n\r\nHTTPS_TEST_OK"
                )
                self.server.requests += 1
        except (ssl.SSLError, ConnectionError, OSError):
            pass


class HttpsServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def run_case(executable, mode, ca_cert, leaf_cert, leaf_key):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.maximum_version = ssl.TLSVersion.TLSv1_2
    context.set_ciphers("ECDHE+AESGCM")
    context.load_cert_chain(leaf_cert, leaf_key)
    server = HttpsServer(("127.0.0.1", 0), HttpsHandler)
    server.context = context
    server.requests = 0
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        subprocess.run(
            [executable, mode, str(server.server_address[1]), ca_cert],
            check=True,
        )
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=3)
    expected_requests = 1 if mode == "valid" else 0
    if server.requests != expected_requests:
        raise AssertionError(
            f"{mode}: expected {expected_requests} HTTP requests, "
            f"observed {server.requests}"
        )


def main():
    if len(sys.argv) != 2:
        return 2
    with tempfile.TemporaryDirectory(prefix="maia-https-test-") as directory:
        ca_cert, leaf_cert, leaf_key = create_certificates(directory)
        for mode in ("valid", "unknown-ca", "hostname-mismatch",
                     "clock-invalid"):
            run_case(sys.argv[1], mode, ca_cert, leaf_cert, leaf_key)
    print("https_client_test: PASS (valid chain/host, unknown CA, hostname, clock)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
