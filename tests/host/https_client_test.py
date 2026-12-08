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


def create_certificates(directory, *, ec_intermediate=False):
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
    issuer_cert, issuer_key = ca_cert, ca_key
    leaf_key_args = ["rsa:2048"]
    leaf_digest = "-sha256"
    if ec_intermediate:
        issuer_key = os.path.join(directory, "intermediate.key")
        issuer_csr = os.path.join(directory, "intermediate.csr")
        issuer_cert = os.path.join(directory, "intermediate.pem")
        issuer_extensions = os.path.join(directory, "intermediate.ext")
        with open(issuer_extensions, "w", encoding="ascii") as output:
            output.write(
                "basicConstraints=critical,CA:TRUE,pathlen:0\n"
                "keyUsage=critical,keyCertSign\n"
            )
        run_checked([
            "openssl", "req", "-newkey", "ec", "-pkeyopt",
            "ec_paramgen_curve:secp384r1", "-nodes", "-keyout", issuer_key,
            "-out", issuer_csr, "-subj", "/CN=MaiaRTOS test intermediate",
        ])
        run_checked([
            "openssl", "x509", "-req", "-in", issuer_csr, "-CA", ca_cert,
            "-CAkey", ca_key, "-CAcreateserial", "-out", issuer_cert, "-days",
            "2", "-sha256", "-extfile", issuer_extensions,
        ])
        leaf_key_args = ["ec", "-pkeyopt", "ec_paramgen_curve:prime256v1"]
        leaf_digest = "-sha384"
    run_checked([
        "openssl", "req", "-newkey", *leaf_key_args, "-nodes", "-keyout",
        leaf_key, "-out", leaf_csr, "-subj", "/CN=localhost",
    ])
    run_checked([
        "openssl", "x509", "-req", "-in", leaf_csr, "-CA", issuer_cert,
        "-CAkey", issuer_key, "-CAcreateserial", "-out", leaf_cert, "-days",
        "2", leaf_digest, "-extfile", extensions,
    ])
    if ec_intermediate:
        with open(issuer_cert, "rb") as issuer, open(leaf_cert, "ab") as chain:
            chain.write(issuer.read())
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
                request_line = request.split(b"\r\n", 1)[0]
                if (self.server.mode == "valid-redirect" and
                        request_line.startswith(b"GET / HTTP/")):
                    conn.sendall(
                        b"HTTP/1.0 302 Found\r\nLocation: /final\r\n"
                        b"Content-Length: 0\r\nConnection: close\r\n\r\n"
                    )
                else:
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
    server.mode = mode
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
    expected_requests = (2 if mode == "valid-redirect" else
                         1 if mode == "valid" else 0)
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
        for mode in ("valid", "valid-redirect", "unknown-ca", "hostname-mismatch",
                     "clock-invalid"):
            run_case(sys.argv[1], mode, ca_cert, leaf_cert, leaf_key)
    with tempfile.TemporaryDirectory(prefix="maia-https-ecdsa-test-") as directory:
        run_case(sys.argv[1], "valid", *create_certificates(directory, ec_intermediate=True))
    print("https_client_test: PASS (verified TLS, same-origin redirect, "
          "RSA and P-384/SHA-384 chains, negative verification cases)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
