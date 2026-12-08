#!/usr/bin/env python3
"""F0 flash-boot probe runner for the Tab5 (ESP32-P4).

Sequence: read back the factory app currently on the device, validate it,
write the native probe at the factory offset, reset and capture the boot log,
then always write the backed-up app back (esptool verifies by MD5) and capture
its boot log. The probe must clear USB_UART_CHIP_RST_DIS so the host can reset.
"""
import argparse
import getpass
import hashlib
import ipaddress
import json
import re
import math
import os
import signal
import struct
import subprocess
import sys
import time
import warnings
from pathlib import Path

import serial

ESPTOOL = "/Users/roberto/.espressif/python_env/idf5.4_py3.14_env/bin/esptool.py"
FACTORY_OFFSET = 0x10000
PROBE_MARKER = "MAIA_F0_FLASH_PROBE"
SERIAL_WRITE_TIMEOUT_SECONDS = 2.0
STA_ASSOCIATED = "STA: associated;"
STA_DHCP_BOUND = "(DHCP bound)"
STA_DISCONNECT_REPLY = "Wi-Fi disconnected."
STA_DISCONNECTED = "STA: disconnected;"
STA_DNS_HOST = "example.com"
STA_DNS_ANSWER = re.compile(re.escape(STA_DNS_HOST) + r" has address \d+\.\d+\.\d+\.\d+")
STA_PING_HOST = "192.168.1.1"
STA_PING_REPLY = re.compile(
    re.escape(STA_PING_HOST) + r": icmp_seq=\d+ time=\d+\.\d{3} ms")
STA_HTTP_GET = re.compile(r"http-get: HTTP status=\d+ body=\d+ bytes")
STA_HTTPS_MAIA_COMMAND = "https-get www.maiaplatform.org /robots.txt"
STA_HTTPS_EXAMPLE_COMMAND = "https-get example.com /"
# Allow the shell's 10 s DNS lookup and 40 s SNTP wait before sending date.
STA_SNTP_REPLY_DELAY_SECONDS = 55.0
# Allow the shell's 10 s DNS lookup and 45 s exchange before sending more input.
STA_HTTPS_REPLY_DELAY_SECONDS = 60.0
STA_HTTPS_MIN_CAPTURE_SECONDS = 300.0
STA_HTTPS_EXAMPLE_OK = re.compile(r"https-get: HTTPS status=200 body=[1-9]\d* bytes")
STA_HTTPS_CERT_REJECTED = "https-get: certificate verification failed (CA, hostname, or validity)"
STA_HTTPS_TIMING = re.compile(
    r"^\[TLS_TIMING\] host=(?P<host>[A-Za-z0-9.-]+) "
    r"server_addr=(?P<server_addr>[0-9a-fA-F]{8}) result=(?P<result>-?\d+) "
    r"wall_us=(?P<wall_us>\d+) mbedtls_us=(?P<mbedtls_us>\d+) "
    r"wait_us=(?P<wait_us>\d+) want_read=(?P<want_read>\d+) "
    r"want_write=(?P<want_write>\d+)\r?$", re.MULTILINE)
STA_HTTPS_TIMING_HOST = "www.maiaplatform.org"
STA_HTTPS_TIMING_MAX_SAMPLES = 5
STA_HTTP_DOWNLOAD = re.compile(
    r"http-download: HTTP status=\d+ saved \d+ bytes to "
    r"(?P<path>/sd/maia-http-[0-9a-f]+\.html)")
STA_HTTP_DOWNLOAD_EXISTS = "http-download: destination exists; choose another file"
STA_HTTP_DOWNLOAD_REMOVED = re.compile(
    r"cat: cannot open '(?P<path>/sd/maia-http-[0-9a-f]+\.html)'")
STA_HTTP_EDGE_LIMIT_ERROR = "http-download: response body exceeds 64 KiB"
STA_HTTP_EDGE_TRUNCATED_ERROR = "http-download: malformed or incomplete HTTP response"
STA_HTTP_EDGE_MISSING = "cat: cannot open"
STA_HTTP_REDIRECT_BODY = b"redirect-final-fixture\n"
STA_HTTP_REDIRECT_INTERMEDIATE = b"intermediate-body-must-not-leak\n"
STA_HTTP_CHUNKED_BODY = b"chunked-response-final\n"
STA_HTTP_KEEPALIVE_BODY_PREFIX = "fixture-connection="
STA_HTTP_CHUNKED_FRAMING = ("fixture=first", "X-Fixture-Trailer")
STA_SNTP_SYNCED = re.compile(
    r"Time synchronized successfully: \d{4}-\d{2}-\d{2} "
    r"\d{2}:\d{2}:\d{2} UTC")
STA_DATE_REPORTED = re.compile(
    r"msh> date\r?\n\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2} UTC")


def esptool(port, *args, log):
    cmd = [ESPTOOL, "--chip", "esp32p4", "--port", port, *args]
    # USB-Serial/JTAG can drop mid-transfer; writes are idempotent, so retry.
    attempts = 3 if "write_flash" in args else 1
    for attempt in range(1, attempts + 1):
        log.write("$ " + " ".join(cmd) + "\n")
        log.flush()
        result = subprocess.run(cmd, capture_output=True, text=True)
        log.write(result.stdout + result.stderr)
        log.flush()
        if result.returncode == 0:
            return result.stdout
        if attempt < attempts:
            log.write(f"[HOST] esptool attempt {attempt} failed; retrying\n")
            time.sleep(3.0)
    raise RuntimeError(f"esptool failed: {' '.join(args)}\n{result.stdout}{result.stderr}")


def image_length(data):
    """Length of an ESP app image (header, segments, checksum pad, SHA-256)."""
    if len(data) < 24 or data[0] != 0xE9:
        raise ValueError("backup does not start with an ESP image header")
    count = data[1]
    offset = 24
    for _ in range(count):
        _, length = struct.unpack_from("<II", data, offset)
        offset += 8 + length
    offset += 1
    offset = (offset + 15) & ~15
    if data[23] == 1:
        offset += 32
    if offset > len(data):
        raise ValueError("backup is shorter than the image it describes")
    return offset


def send_input(ser, data, log, private=False):
    try:
        written = ser.write(data)
    except serial.SerialTimeoutException:
        message = "serial input write timed out"
        log.write(f"\n[HOST] {message}\n")
        log.flush()
        raise RuntimeError(message) from None
    if written != len(data):
        raise RuntimeError(f"short serial input write: {written}/{len(data)} bytes")
    # The device response confirms delivery; a tty drain can block indefinitely.
    if not private:
        log.write(f"\n[HOST] SENT_INPUT bytes={len(data)} hex={data.hex()}\n")
        log.flush()


def capture(port, seconds, log, marker=None, observe_seconds=0.0,
            input_marker=None, input_data=None, input_line_delay=0.0,
            private=False, reply_delays=None):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 0.1
    ser.write_timeout = SERIAL_WRITE_TIMEOUT_SECONDS
    ser.dtr = False
    ser.rts = False
    text = ""
    marker_seen = False
    input_sent = False
    pending_lines = []
    next_line_at = 0.0
    try:
        ser.open()
        ser.rts = True
        time.sleep(0.2)
        ser.rts = False
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if pending_lines and time.monotonic() >= next_line_at:
                line = pending_lines.pop(0)
                send_input(ser, line, log, private)
                delay = input_line_delay
                if reply_delays:
                    command = line.split(None, 1)
                    if command:
                        delay = max(delay, reply_delays.get(command[0], 0.0))
                next_line_at = time.monotonic() + delay
            try:
                chunk = ser.read(4096)
            except serial.SerialException:
                ser.close()
                time.sleep(0.3)
                try:
                    ser.open()
                except serial.SerialException:
                    pass
                continue
            if chunk:
                decoded = chunk.decode("utf-8", "replace")
                text += decoded
                if not private:
                    log.write(decoded)
                    log.flush()
                if input_marker and not input_sent and input_marker in text:
                    if input_line_delay > 0:
                        pending_lines = input_data.splitlines(keepends=True)
                        next_line_at = time.monotonic()
                    else:
                        send_input(ser, input_data, log, private)
                    input_sent = True
                if marker and ("MAIA_NATIVE_FATAL" in text or "MAIA_STACK_FAULT" in text):
                    break
                if (marker and not marker_seen and marker in text and
                        not pending_lines and (input_sent or not input_marker)):
                    marker_seen = True
                    if observe_seconds == 0:
                        time.sleep(0.3)
                        break
                    message = f"[HOST] VISUAL_OBSERVATION_STARTED seconds={observe_seconds:g}"
                    log.write("\n" + message + "\n")
                    log.flush()
                    print(message, flush=True)
                    deadline = time.monotonic() + observe_seconds
    finally:
        ser.close()
    if input_marker and not input_sent:
        raise RuntimeError(f"input marker {input_marker!r} was not seen; input was not sent")
    if pending_lines:
        raise RuntimeError(f"capture ended with {len(pending_lines)} input line(s) unsent")
    return text


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def shell_command_output(text, command, next_command, start=0):
    command_start = text.find(f"msh> {command}", start)
    if command_start < 0:
        return None
    output_start = text.find("\n", command_start)
    if output_start < 0:
        return None
    output_end = text.find(f"msh> {next_command}", output_start + 1)
    if output_end < 0:
        return None
    return text[output_start + 1:output_end].rstrip("\r\n")


def interrupt_probe(signum, _frame):
    raise InterruptedError(f"probe interrupted by signal {signum}")


def sta_https_results(text):
    maia = shell_command_output(text, STA_HTTPS_MAIA_COMMAND, STA_HTTPS_EXAMPLE_COMMAND)
    example = shell_command_output(text, STA_HTTPS_EXAMPLE_COMMAND, "wifi disconnect")
    if example is None:
        example_result = "no_result"
    elif STA_HTTPS_EXAMPLE_OK.search(example):
        example_result = "http_200"
    elif STA_HTTPS_CERT_REJECTED in example:
        example_result = "certificate_rejected"
    else:
        example_result = "failed"
    return {
        "https_get": maia is not None and "https-get: HTTPS status=200 body=69 bytes"
        in maia.splitlines(),
        "https_example_result": example_result,
    }


def sta_results(text):
    associated = text.find(STA_ASSOCIATED)
    reply = text.find(STA_DISCONNECT_REPLY, associated + len(STA_ASSOCIATED))
    result_end = reply if reply >= 0 else len(text)
    download = STA_HTTP_DOWNLOAD.search(text, associated, result_end) \
        if associated >= 0 else None
    download_result = text[download.end():result_end] if download else ""
    download_path = download.group("path") if download else None
    download_command = f"http-download {STA_DNS_HOST} / {download_path}" \
        if download_path else None
    cat_command = f"cat {download_path}" if download_path else None
    rm_command = f"rm {download_path}" if download_path else None
    collision = download_result.find(STA_HTTP_DOWNLOAD_EXISTS) \
        if download else -1
    baseline = shell_command_output(
        text, cat_command, download_command, download.end()
    ) if download else None
    after_collision = shell_command_output(
        text, cat_command, rm_command, download.end() + collision + len(
            STA_HTTP_DOWNLOAD_EXISTS)
    ) if download and collision >= 0 else None
    removed = STA_HTTP_DOWNLOAD_REMOVED.search(download_result) \
        if download else None
    return {
        "associated": associated >= 0,
        "disconnected_after_association": associated >= 0 and reply >= 0 and
        STA_DISCONNECTED in text[reply + len(STA_DISCONNECT_REPLY):],
        "ipv4_bound": associated >= 0 and
        STA_DHCP_BOUND in text[associated:reply if reply >= 0 else len(text)],
        "dns_resolved": associated >= 0 and STA_DNS_ANSWER.search(
            text, associated, reply if reply >= 0 else len(text)) is not None,
        "ping_reply": associated >= 0 and STA_PING_REPLY.search(
            text, associated, reply if reply >= 0 else len(text)) is not None,
        "http_get": associated >= 0 and STA_HTTP_GET.search(
            text, associated, result_end) is not None,
        **sta_https_results(text[associated:result_end] if associated >= 0 else ""),
        "http_download": download is not None,
        "download_readback": baseline is not None and
        "Example Domain" in baseline,
        "download_collision_refused": collision >= 0,
        "download_preserved_after_collision": collision >= 0 and
        baseline is not None and after_collision is not None and
        baseline == after_collision and "Example Domain" in baseline,
        "download_removed": download is not None and removed is not None and
        removed.group("path") == download_path,
        "sntp_synced": associated >= 0 and STA_SNTP_SYNCED.search(
            text, associated, result_end) is not None,
        "date_reported": associated >= 0 and STA_DATE_REPORTED.search(
            text, associated, result_end) is not None,
    }


def wifi_download_edge_results(text, fixture_host, fixture_port,
                               limit_path, partial_path, close_path):
    associated = text.find(STA_ASSOCIATED)
    reply = text.find(STA_DISCONNECT_REPLY, associated + len(STA_ASSOCIATED))
    result_end = reply if reply >= 0 else len(text)
    limit_command = (
        f"http-download {fixture_host} /oversize {limit_path} {fixture_port}")
    limit_cat = f"cat {limit_path}"
    partial_command = (
        f"http-download {fixture_host} /truncated {partial_path} {fixture_port}")
    partial_cat = f"cat {partial_path}"
    close_command = f"http-download {fixture_host} /close {close_path} {fixture_port}"
    close_cat = f"cat {close_path}"
    close_result = shell_command_output(
        text, close_command, close_cat, associated)
    limit_result = shell_command_output(text, limit_command, limit_cat, associated)
    limit_file_result = shell_command_output(
        text, limit_cat, partial_command, associated)
    partial_result = shell_command_output(
        text, partial_command, partial_cat, associated)
    partial_file_result = shell_command_output(
        text, partial_cat, close_command, associated)
    close_file_result = shell_command_output(
        text, close_cat, "wifi disconnect", associated)
    return {
        "associated": associated >= 0,
        "ipv4_bound": associated >= 0 and
        STA_DHCP_BOUND in text[associated:result_end],
        "fixture_host_ping_reply": associated >= 0 and re.search(
            re.escape(fixture_host) + r": icmp_seq=\d+ time=\d+\.\d{3} ms",
            text[associated:result_end]) is not None,
        "download_limit_rejected": limit_result == STA_HTTP_EDGE_LIMIT_ERROR,
        "download_limit_file_removed": limit_file_result ==
        f"{STA_HTTP_EDGE_MISSING} '{limit_path}'",
        "download_truncated_rejected": partial_result ==
        STA_HTTP_EDGE_TRUNCATED_ERROR,
        "download_partial_file_removed": partial_file_result ==
        f"{STA_HTTP_EDGE_MISSING} '{partial_path}'",
        "download_close_oversize_rejected":
        close_result == STA_HTTP_EDGE_LIMIT_ERROR,
        "download_close_oversize_file_removed": close_file_result ==
        f"{STA_HTTP_EDGE_MISSING} '{close_path}'",
        "disconnected_after_association": associated >= 0 and reply >= 0 and
        STA_DISCONNECTED in text[reply + len(STA_DISCONNECT_REPLY):],
    }


def wifi_http_redirect_results(text, fixture_host, fixture_port):
    associated = text.find(STA_ASSOCIATED)
    reply = (text.find(STA_DISCONNECT_REPLY, associated + len(STA_ASSOCIATED))
             if associated >= 0 else -1)
    result_end = reply if reply >= 0 else len(text)
    command = f"http-get {fixture_host} /redirect {fixture_port}"
    exchange = shell_command_output(
        text, command, "wifi disconnect", associated) if associated >= 0 else None
    expected_status = (
        f"http-get: HTTP status=200 body={len(STA_HTTP_REDIRECT_BODY)} bytes")
    return {
        "associated": associated >= 0,
        "ipv4_bound": associated >= 0 and
        STA_DHCP_BOUND in text[associated:result_end],
        "fixture_host_ping_reply": associated >= 0 and re.search(
            re.escape(fixture_host) + r": icmp_seq=\d+ time=\d+\.\d{3} ms",
            text[associated:result_end]) is not None,
        "redirect_final_response": exchange is not None and
        expected_status in exchange.splitlines() and
        STA_HTTP_REDIRECT_BODY.rstrip(b"\n").decode("ascii") in
        exchange.splitlines(),
        "redirect_intermediate_body_hidden": exchange is not None and
        STA_HTTP_REDIRECT_INTERMEDIATE.rstrip(b"\n").decode("ascii") not in
        exchange,
        "disconnected_after_association": associated >= 0 and reply >= 0 and
        STA_DISCONNECTED in text[reply + len(STA_DISCONNECT_REPLY):],
    }


def wifi_http_chunked_results(text, fixture_host, fixture_port):
    associated = text.find(STA_ASSOCIATED)
    reply = (text.find(STA_DISCONNECT_REPLY, associated + len(STA_ASSOCIATED))
             if associated >= 0 else -1)
    result_end = reply if reply >= 0 else len(text)
    command = f"http-get {fixture_host} /chunked {fixture_port}"
    exchange = shell_command_output(
        text, command, "wifi disconnect", associated) if associated >= 0 else None
    expected_status = (
        f"http-get: HTTP status=200 body={len(STA_HTTP_CHUNKED_BODY)} bytes")
    return {
        "associated": associated >= 0,
        "ipv4_bound": associated >= 0 and
        STA_DHCP_BOUND in text[associated:result_end],
        "fixture_host_ping_reply": associated >= 0 and re.search(
            re.escape(fixture_host) + r": icmp_seq=\d+ time=\d+\.\d{3} ms",
            text[associated:result_end]) is not None,
        "chunked_final_response": exchange is not None and
        expected_status in exchange.splitlines() and
        STA_HTTP_CHUNKED_BODY.rstrip(b"\n").decode("ascii") in
        exchange.splitlines(),
        "chunked_framing_hidden": exchange is not None and
        all(marker not in exchange for marker in STA_HTTP_CHUNKED_FRAMING),
        "disconnected_after_association": associated >= 0 and reply >= 0 and
        STA_DISCONNECTED in text[reply + len(STA_DISCONNECT_REPLY):],
    }


def http_rx_counter_sample(text):
    match = re.search(r"frames rx (\d+) err (\d+)", text)
    if match is None:
        return None
    return {
        "frames": int(match.group(1)),
        "errors": int(match.group(2)),
    }


def http_seq_rx_counter_sample(exchange, stage):
    if exchange is None:
        return None
    marker = f"http-seq: wifi status {stage}:"
    marker_index = exchange.find(marker)
    if marker_index < 0:
        return None
    line = exchange[marker_index:].splitlines()[0]
    return http_rx_counter_sample(line)


def wifi_http_keepalive_results(text, fixture_host, fixture_port):
    associated = text.find(STA_ASSOCIATED)
    reply = (text.find(STA_DISCONNECT_REPLY, associated + len(STA_ASSOCIATED))
             if associated >= 0 else -1)
    result_end = reply if reply >= 0 else len(text)
    command = f"http-seq {fixture_host} /ka1 /ka2 {fixture_port}"
    exchange = shell_command_output(
        text, command, "wifi disconnect", associated) if associated >= 0 else None
    first_body = (re.search(
        re.escape(STA_HTTP_KEEPALIVE_BODY_PREFIX) + r"(\d+) first",
        exchange) if exchange is not None else None)
    second_body = (re.search(
        re.escape(STA_HTTP_KEEPALIVE_BODY_PREFIX) + r"(\d+) second",
        exchange) if exchange is not None else None)
    after_disconnect = (text[reply + len(STA_DISCONNECT_REPLY):]
                        if reply >= 0 else "")
    rx_counter_samples = {
        "before_get_1": http_seq_rx_counter_sample(exchange, "before GET 1"),
        "after_get_1": http_seq_rx_counter_sample(exchange, "after GET 1"),
        "after_get_2": http_seq_rx_counter_sample(exchange, "after GET 2"),
        "after_disconnect": http_rx_counter_sample(after_disconnect),
    }
    return {
        "associated": associated >= 0,
        "ipv4_bound": associated >= 0 and
        STA_DHCP_BOUND in text[associated:result_end],
        "fixture_host_ping_reply": associated >= 0 and re.search(
            re.escape(fixture_host) + r": icmp_seq=\d+ time=\d+\.\d{3} ms",
            text[associated:result_end]) is not None,
        "first_response_received": exchange is not None and
        "http-seq: first HTTP status=200" in exchange,
        "second_response_received": exchange is not None and
        "http-seq: second HTTP status=200" in exchange,
        "client_reused_connection": exchange is not None and
        "http-seq: connection reused" in exchange,
        "fixture_confirmed_same_connection": first_body is not None and
        second_body is not None and first_body.group(1) == second_body.group(1),
        "rx_counter_samples": rx_counter_samples,
        "rx_counter_samples_complete": all(
            sample is not None for sample in rx_counter_samples.values()),
        "disconnected_after_association": associated >= 0 and reply >= 0 and
        STA_DISCONNECTED in text[reply + len(STA_DISCONNECT_REPLY):],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--port", default="/dev/cu.usbmodem1301")
    parser.add_argument("--backup-size", type=lambda v: int(v, 0), default=0x300000)
    parser.add_argument("--capture-seconds", type=float, default=8.0)
    parser.add_argument("--boots", type=int, default=1, help="probe resets to capture")
    parser.add_argument("--marker", default=PROBE_MARKER,
                        help="success marker that ends each boot capture")
    parser.add_argument("--input-marker",
                        help="send --input-hex once this marker appears during capture")
    parser.add_argument("--input-hex",
                        help="hex bytes to send after --input-marker appears")
    parser.add_argument("--observe-seconds", type=float, default=0.0,
                        help="keep capturing for up to 660 seconds after the marker for visual inspection")
    parser.add_argument("--input-line-delay", type=float, default=0.0,
                        help="send --input-hex one line at a time, this many seconds apart")
    parser.add_argument("--wifi-sta-test", action="store_true",
                        help="prompt privately for a native shell Wi-Fi command and record only STA results")
    parser.add_argument("--https-test", action="store_true",
                        help="run SNTP and both HTTPS checks instead of the HTTP/SD regression")
    parser.add_argument("--https-timing-samples", type=int, default=0,
                        help="diagnostic only: repeat the trusted HTTPS GET 3-5 times")
    parser.add_argument("--wifi-ssid",
                        help="SSID for --wifi-sta-test (not a secret)")
    parser.add_argument("--wifi-download-edge-test", action="store_true",
                        help="test HTTP download size rejection and partial-file cleanup against a local fixture")
    parser.add_argument("--wifi-http-redirect-test", action="store_true",
                        help="test a same-origin HTTP redirect against a local fixture")
    parser.add_argument("--wifi-http-chunked-test", action="store_true",
                        help="test HTTP/1.1 chunked decoding against a local fixture")
    parser.add_argument("--wifi-http-keepalive-test", action="store_true",
                        help="test two sequential GETs on one HTTP/1.1 connection")
    parser.add_argument("--wifi-ps", choices=("none", "min", "max"),
                        help="set the C6 Wi-Fi power-save mode before association")
    parser.add_argument("--http-fixture-host",
                        help="specific IPv4 address hosting the local HTTP fixture")
    parser.add_argument("--http-fixture-port", type=int, default=18080,
                        help="local HTTP fixture port (default: 18080)")
    args = parser.parse_args()

    if args.boots < 1:
        parser.error("--boots must be at least one")
    if not math.isfinite(args.capture_seconds) or args.capture_seconds <= 0:
        parser.error("--capture-seconds must be finite and positive")
    if not 0 <= args.observe_seconds <= 660:
        parser.error("--observe-seconds must be between 0 and 660")
    if not math.isfinite(args.input_line_delay) or not 0 <= args.input_line_delay <= 30:
        parser.error("--input-line-delay must be between 0 and 30 seconds")
    if not args.marker:
        parser.error("--marker must not be empty")
    if (args.input_marker is None) != (args.input_hex is None):
        parser.error("--input-marker and --input-hex must be provided together")
    if args.input_marker == "":
        parser.error("--input-marker must not be empty")
    try:
        input_data = bytes.fromhex(args.input_hex) if args.input_hex is not None else None
    except ValueError:
        parser.error("--input-hex must contain valid hexadecimal bytes")
    if input_data == b"":
        parser.error("--input-hex must contain at least one byte")

    wifi_profiles = (args.wifi_sta_test, args.wifi_download_edge_test,
                     args.wifi_http_redirect_test, args.wifi_http_chunked_test,
                     args.wifi_http_keepalive_test)
    if sum(wifi_profiles) > 1:
        parser.error("choose only one Wi-Fi test profile")
    if args.https_test and not args.wifi_sta_test:
        parser.error("--https-test requires --wifi-sta-test")
    if args.https_timing_samples and not args.https_test:
        parser.error("--https-timing-samples requires --https-test")
    if args.https_timing_samples and not (
            3 <= args.https_timing_samples <= STA_HTTPS_TIMING_MAX_SAMPLES):
        parser.error("--https-timing-samples must be between 3 and 5")
    has_http_fixture = (args.wifi_download_edge_test or args.wifi_http_redirect_test or
                        args.wifi_http_chunked_test or
                        args.wifi_http_keepalive_test)
    if args.http_fixture_host is not None and not has_http_fixture:
        parser.error("--http-fixture-host requires an HTTP fixture test")
    if args.http_fixture_port != 18080 and not has_http_fixture:
        parser.error("--http-fixture-port requires an HTTP fixture test")
    wifi_test = args.wifi_sta_test or has_http_fixture
    if has_http_fixture:
        if args.http_fixture_host is None:
            parser.error("HTTP fixture tests require --http-fixture-host")
        try:
            args.http_fixture_host = str(ipaddress.IPv4Address(args.http_fixture_host))
        except ipaddress.AddressValueError:
            parser.error("--http-fixture-host must be an IPv4 address")
        if args.http_fixture_port < 1 or args.http_fixture_port > 65535:
            parser.error("--http-fixture-port must be between 1 and 65535")
    if wifi_test:
        if args.boots != 1 or args.marker != PROBE_MARKER or args.observe_seconds or \
                args.input_marker is not None or args.input_line_delay:
            parser.error("Wi-Fi tests use their own one-boot serial sequence")
        if not args.wifi_ssid or len(args.wifi_ssid) > 32 or any(
                not " " <= character <= "~" or character in "\"'"
                for character in args.wifi_ssid):
            parser.error("Wi-Fi tests require a printable --wifi-ssid without quotes")
        minimum_capture = (240.0 if args.wifi_download_edge_test else
                           180.0 if args.wifi_http_redirect_test or
                           args.wifi_http_chunked_test or
                           args.wifi_http_keepalive_test else 340.0)
        if args.https_test:
            minimum_capture = STA_HTTPS_MIN_CAPTURE_SECONDS + max(
                0, args.https_timing_samples - 1) * STA_HTTPS_REPLY_DELAY_SECONDS
        if args.capture_seconds < minimum_capture:
            parser.error(f"Wi-Fi test requires --capture-seconds of at least {minimum_capture:g}")
        password = os.environ.pop("MAIA_WIFI_PASSWORD", None)
        if password is None:
            if not sys.stdin.isatty():
                parser.error("Wi-Fi tests require MAIA_WIFI_PASSWORD or an interactive terminal")
            with warnings.catch_warnings():
                warnings.simplefilter("error", getpass.GetPassWarning)
                try:
                    password = getpass.getpass("Wi-Fi password (hidden): ")
                except (getpass.GetPassWarning, EOFError):
                    parser.error("could not read the Wi-Fi password without echo")
        if not password or len(password) > 64 or any(
                not "!" <= character <= "~" for character in password):
            parser.error("Wi-Fi password must be a printable single token of at most 64 bytes")
        if args.wifi_download_edge_test:
            nonce = f"{time.time_ns() & 0xFFFFFFFF:08x}"
            limit_path = f"/sd/o{nonce}.bin"
            partial_path = f"/sd/p{nonce}.bin"
            close_path = f"/sd/c{nonce}.bin"
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                f"ping {args.http_fixture_host} 1",
                f"http-download {args.http_fixture_host} /oversize "
                f"{limit_path} {args.http_fixture_port}",
                f"cat {limit_path}",
                f"http-download {args.http_fixture_host} /truncated "
                f"{partial_path} {args.http_fixture_port}",
                f"cat {partial_path}",
                f"http-download {args.http_fixture_host} /close "
                f"{close_path} {args.http_fixture_port}",
                f"cat {close_path}",
                "wifi disconnect", "wifi status",
            ]
        elif args.wifi_http_redirect_test:
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                f"ping {args.http_fixture_host} 1",
                f"http-get {args.http_fixture_host} /redirect "
                f"{args.http_fixture_port}",
                "wifi disconnect", "wifi status",
            ]
        elif args.wifi_http_chunked_test:
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                f"ping {args.http_fixture_host} 1",
                f"http-get {args.http_fixture_host} /chunked "
                f"{args.http_fixture_port}",
                "wifi disconnect", "wifi status",
            ]
        elif args.wifi_http_keepalive_test:
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                f"ping {args.http_fixture_host} 1",
                f"http-seq {args.http_fixture_host} /ka1 /ka2 "
                f"{args.http_fixture_port}",
                "wifi disconnect", "wifi status",
            ]
        elif args.https_test:
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                "sntp pool.ntp.org", "date",
            ]
            commands.extend([STA_HTTPS_MAIA_COMMAND] *
                            (args.https_timing_samples or 1))
            commands.extend((STA_HTTPS_EXAMPLE_COMMAND,
                             "wifi disconnect", "wifi status"))
        else:
            download_path = f"/sd/maia-http-{time.time_ns():x}.html"
            download_command = f"http-download example.com / {download_path}"
            cat_command = f"cat {download_path}"
            remove_command = f"rm {download_path}"
            commands = [
                "wifi scan",
                f'wifi connect "{args.wifi_ssid}" {password}',
                "wifi status", "wifi status", "ifconfig",
                f"nslookup {STA_DNS_HOST}", f"ping {STA_PING_HOST} 1", "mem",
                "http-get example.com /",
                download_command, cat_command, download_command, cat_command,
                remove_command, cat_command, "sntp pool.ntp.org", "date",
            ]
            commands.extend(("wifi disconnect", "wifi status"))
        if args.wifi_ps:
            commands[1:1] = [f"wifi ps {args.wifi_ps}"]
        if (has_http_fixture or args.https_test) and max(map(len, commands)) > 62:
            parser.error("Wi-Fi command exceeds the 62-character shell line limit")
        input_data = ("\n".join(commands) + "\n").encode("ascii")
        wifi_secret = password
        del password
        args.input_marker = "msh>"
        args.input_line_delay = 15.0
        args.marker = STA_DISCONNECTED

    args.out.mkdir(parents=True, exist_ok=True)
    log = (args.out / "run.log").open("w")
    report = {
        "image": str(args.image),
        "image_sha256": sha256(args.image),
        "boots": [],
        "probe_pass": False,
        "restore_verified": False,
    }
    if wifi_test:
        report["wifi_test"] = (
            "http_chunked" if args.wifi_http_chunked_test else
            "http_keepalive" if args.wifi_http_keepalive_test else
            "http_redirect" if args.wifi_http_redirect_test else
            "download_edge" if args.wifi_download_edge_test else "sta")
        report["https_test"] = args.https_test
        report["wifi_ps"] = args.wifi_ps
    if args.https_timing_samples:
        report["https_timing_samples_requested"] = args.https_timing_samples
    if args.wifi_sta_test and not args.https_test:
        report["download_path"] = download_path
    if has_http_fixture:
        report["http_fixture_host"] = args.http_fixture_host
        report["http_fixture_port"] = args.http_fixture_port
    if args.wifi_download_edge_test:
        report["download_limit_path"] = limit_path
        report["download_partial_path"] = partial_path
        report["download_close_path"] = close_path

    backup = args.out / "factory-backup-raw.bin"
    esptool(args.port, "--after", "no_reset", "read_flash",
            hex(FACTORY_OFFSET), hex(args.backup_size), str(backup), log=log)
    raw = backup.read_bytes()
    app_len = image_length(raw)
    app_len_padded = (app_len + 0xFFF) & ~0xFFF
    image_size = args.image.stat().st_size
    image_size_padded = (image_size + 0xFFF) & ~0xFFF
    if app_len_padded > len(raw) or image_size == 0 or image_size_padded > app_len_padded:
        raise SystemExit("backup does not cover every flash sector the probe would overwrite; nothing was written")
    app = args.out / "factory-backup-app.bin"
    app.write_bytes(raw[:app_len_padded])
    info = esptool(args.port, "image_info", str(app), log=log)
    if "(valid)" not in info or "invalid" in info.lower():
        raise SystemExit("backup app image did not validate; nothing was written")
    report.update(backup_app_length=app_len, backup_app_sha256=sha256(app))

    guarded_signals = [signal.SIGINT, signal.SIGTERM]
    if hasattr(signal, "SIGHUP"):
        guarded_signals.append(signal.SIGHUP)
    previous_handlers = {sig: signal.getsignal(sig) for sig in guarded_signals}
    try:
        for sig in guarded_signals:
            signal.signal(sig, interrupt_probe)
        try:
            esptool(args.port, "--after", "no_reset", "write_flash",
                    hex(FACTORY_OFFSET), str(args.image), log=log)
            for boot in range(args.boots):
                log.write(f"\n[HOST] probe boot {boot + 1}\n")
                log.flush()
                capture_options = {"private": True} if wifi_test else {}
                if args.wifi_sta_test:
                    capture_options["reply_delays"] = {b"sntp": STA_SNTP_REPLY_DELAY_SECONDS}
                if args.https_test:
                    capture_options["reply_delays"][b"https-get"] = STA_HTTPS_REPLY_DELAY_SECONDS
                if args.wifi_http_keepalive_test:
                    capture_options["reply_delays"] = {b"http-seq": 40.0}
                text = capture(args.port, args.capture_seconds, log, args.marker,
                               args.observe_seconds, args.input_marker, input_data,
                               args.input_line_delay, **capture_options)
                fatal = any(marker in text for marker in (
                    "MAIA_NATIVE_FATAL", "MAIA_STACK_FAULT", "lwIP assertion failed"))
                if args.wifi_download_edge_test:
                    result = wifi_download_edge_results(
                        text, args.http_fixture_host, args.http_fixture_port,
                        limit_path, partial_path, close_path)
                    reached = all((
                        result["associated"], result["ipv4_bound"],
                        result["download_limit_rejected"],
                        result["download_limit_file_removed"],
                        result["download_truncated_rejected"],
                        result["download_partial_file_removed"],
                        result["download_close_oversize_rejected"],
                        result["download_close_oversize_file_removed"],
                        result["disconnected_after_association"],
                    ))
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(
                        text.replace(wifi_secret, "***"))
                    report["boots"].append({"marker": reached, "fatal": fatal, **result})
                elif args.wifi_http_redirect_test:
                    result = wifi_http_redirect_results(
                        text, args.http_fixture_host, args.http_fixture_port)
                    reached = all(
                        result[name] for name in (
                            "associated", "ipv4_bound", "fixture_host_ping_reply",
                            "redirect_final_response",
                            "redirect_intermediate_body_hidden",
                            "disconnected_after_association"))
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(
                        text.replace(wifi_secret, "***"))
                    report["boots"].append({"marker": reached, "fatal": fatal, **result})
                elif args.wifi_http_chunked_test:
                    result = wifi_http_chunked_results(
                        text, args.http_fixture_host, args.http_fixture_port)
                    reached = all(
                        result[name] for name in (
                            "associated", "ipv4_bound", "chunked_final_response",
                            "chunked_framing_hidden",
                            "disconnected_after_association"))
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(
                        text.replace(wifi_secret, "***"))
                    report["boots"].append({"marker": reached, "fatal": fatal, **result})
                elif args.wifi_http_keepalive_test:
                    result = wifi_http_keepalive_results(
                        text, args.http_fixture_host, args.http_fixture_port)
                    reached = all(
                        result[name] for name in (
                            "associated", "ipv4_bound", "first_response_received",
                            "second_response_received", "client_reused_connection",
                            "fixture_confirmed_same_connection",
                            "rx_counter_samples_complete",
                            "disconnected_after_association"))
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(
                        text.replace(wifi_secret, "***"))
                    report["boots"].append({"marker": reached, "fatal": fatal, **result})
                elif args.wifi_sta_test:
                    result = sta_results(text)
                    if args.https_timing_samples:
                        timing = []
                        for match in STA_HTTPS_TIMING.finditer(text):
                            sample = {
                                key: (int(value) if key not in ("host", "server_addr")
                                      else value)
                                for key, value in match.groupdict().items()
                            }
                            if sample["host"] == STA_HTTPS_TIMING_HOST:
                                timing.append(sample)
                        result["https_handshake_samples"] = timing
                        result["https_handshake_samples_valid"] = (
                            len(timing) == args.https_timing_samples and
                            all(sample["result"] == 0 and sample["wall_us"] > 0 and
                                sample["mbedtls_us"] <= sample["wall_us"] and
                                sample["wait_us"] <= sample["wall_us"] and
                                sample["mbedtls_us"] + sample["wait_us"] <= sample["wall_us"]
                                for sample in timing))
                        result["https_timing_gets"] = text.count(
                            "https-get: HTTPS status=200 body=69 bytes")
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(
                        text.replace(wifi_secret, "***"))
                    reached = (result["disconnected_after_association"] and
                               result["sntp_synced"] and result["date_reported"])
                    if args.https_test:
                        reached = reached and result["ipv4_bound"] and result["https_get"]
                        if args.https_timing_samples:
                            reached = (reached and result["https_handshake_samples_valid"] and
                                       result["https_timing_gets"] ==
                                       args.https_timing_samples and
                                       result["https_example_result"] ==
                                       "certificate_rejected")
                    else:
                        reached = reached and all(
                            result[name] for name in (
                                "ping_reply", "http_get", "http_download", "download_readback",
                                "download_collision_refused", "download_preserved_after_collision",
                                "download_removed"))
                    report["boots"].append({"marker": reached, "fatal": fatal, **result})
                else:
                    (args.out / f"probe-boot-{boot + 1}.log").write_text(text)
                    reached = args.marker in text
                    report["boots"].append({"marker": reached, "fatal": fatal, "bytes": len(text)})
                if fatal or not reached:
                    break
            report["probe_pass"] = len(report["boots"]) == args.boots and all(
                b["marker"] and not b["fatal"] for b in report["boots"]
            )
        finally:
            for sig in guarded_signals:
                signal.signal(sig, signal.SIG_IGN)
            try:
                log.write("\n[HOST] restoring backed-up factory app\n")
                restored_output = esptool(args.port, "--after", "no_reset", "write_flash",
                                           hex(FACTORY_OFFSET), str(app), log=log)
                if "Hash of data verified." not in restored_output:
                    raise RuntimeError("esptool did not confirm the restored app hash")
                report["restore_verified"] = True
                if wifi_test:
                    restored = capture(args.port, 12.0, log, private=True)
                    report["restore_shell_seen"] = "msh>" in restored
                else:
                    restored = capture(args.port, 12.0, log)
                    (args.out / "restore-boot.log").write_text(restored)
                    report["restore_boot_bytes"] = len(restored)
            finally:
                (args.out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    finally:
        for sig, handler in previous_handlers.items():
            signal.signal(sig, handler)

    print(json.dumps(report, indent=2))
    return 0 if report["probe_pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
