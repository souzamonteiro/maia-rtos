import contextlib
import http.client
import importlib.util
import io
import json
import os
from pathlib import Path
import signal
import struct
import sys
import tempfile
import threading
import types
from unittest.mock import patch


sys.dont_write_bytecode = True
root = Path(__file__).resolve().parents[2]
serial = types.ModuleType("serial")
serial.SerialException = type("SerialException", (Exception,), {})
serial.SerialTimeoutException = type("SerialTimeoutException", (serial.SerialException,), {})
with patch.dict(sys.modules, {"serial": serial}):
    spec = importlib.util.spec_from_file_location(
        "f0_flash_runner", root / "tests/hardware/run_f0_flash_probe.py"
    )
    runner = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(runner)

    fixture_spec = importlib.util.spec_from_file_location(
        "http_download_fixture", root / "tests/hardware/http_download_fixture.py"
    )
    fixture = importlib.util.module_from_spec(fixture_spec)
    fixture_spec.loader.exec_module(fixture)

    fixture_server = fixture.create_server("127.0.0.1", 0)
    fixture_thread = threading.Thread(target=fixture_server.serve_forever, daemon=True)
    fixture_thread.start()
    try:
        connection = http.client.HTTPConnection(*fixture_server.server_address)
        connection.request("GET", "/redirect")
        response = connection.getresponse()
        assert response.status == 302 and response.getheader("Location") == "/final"
        assert response.read() == fixture.REDIRECT_INTERMEDIATE_BODY
        connection.close()

        connection = http.client.HTTPConnection(*fixture_server.server_address)
        connection.request("GET", "/final")
        response = connection.getresponse()
        assert response.status == 200
        assert response.read() == fixture.REDIRECT_FINAL_BODY
        connection.close()

        connection = http.client.HTTPConnection(*fixture_server.server_address)
        connection.request("GET", "/chunked")
        response = connection.getresponse()
        assert response.status == 200 and response.version == 11
        assert response.getheader("Transfer-Encoding") == "chunked"
        assert response.read() == fixture.CHUNKED_BODY
        connection.close()
    finally:
        fixture_server.shutdown()
        fixture_server.server_close()
        fixture_thread.join(timeout=3)


class Clock:
    def __init__(self):
        self.now = 0.0

    def monotonic(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class Port:
    def __init__(self, clock, chunks):
        self.clock = clock
        self.chunks = list(chunks)
        self.closed = False
        self.writes = []

    def open(self):
        self.closed = False

    def close(self):
        self.closed = True

    def read(self, size):
        self.clock.now += 0.1
        chunk = self.chunks.pop(0) if self.chunks else b""
        if isinstance(chunk, Exception):
            raise chunk
        return chunk

    def write(self, data):
        self.writes.append(data)
        return len(data)

    def flush(self):
        raise AssertionError("serial output must not wait for an unbounded drain")


def run_capture(chunks, seconds=2, marker="msh> ", observe_seconds=0):
    clock = Clock()
    port = Port(clock, chunks)
    log = io.StringIO()
    with patch.object(runner.serial, "Serial", return_value=port, create=True), \
         patch.object(runner.time, "monotonic", clock.monotonic), \
         patch.object(runner.time, "sleep", clock.sleep), \
         contextlib.redirect_stdout(io.StringIO()):
        text = runner.capture("fake", seconds, log, marker, observe_seconds)
    assert port.closed
    return text, clock.now, log.getvalue()


text, elapsed, log = run_capture([b"boot\n", b"msh> ", b"later\n"])
assert text == "boot\nmsh> " and elapsed < 1 and "VISUAL_OBSERVATION_STARTED" not in log

text, elapsed, log = run_capture([b"boot\nmsh", b"> ", b"later\n"], observe_seconds=3)
assert text == "boot\nmsh> later\n" and 3.4 <= elapsed < 3.7
assert log.count("VISUAL_OBSERVATION_STARTED") == 1

clock = Clock()
port = Port(clock, [b"boot\nMAIA_F1_RUNTIME_INPUT_READY\n",
                    b"MAIA_F1_RUNTIME_PASS\n"])
log = io.StringIO()
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    text = runner.capture(
        "fake", 2, log, "MAIA_F1_RUNTIME_PASS", 0,
        "MAIA_F1_RUNTIME_INPUT_READY", b"Maia"
    )
assert "MAIA_F1_RUNTIME_PASS" in text
assert port.writes == [b"Maia"]
assert "SENT_INPUT bytes=4 hex=4d616961" in log.getvalue()

clock = Clock()
port = Port(clock, [b"msh>", b"test-", b"secret\n", b"STA: associated;\n",
                    b"Wi-Fi disconnected.\nSTA: disconnected;\n"])
log = io.StringIO()
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    text = runner.capture("fake", 2, log, runner.STA_DISCONNECTED, 0,
                          "msh>", b"test-secret\n", private=True)
assert port.writes == [b"test-secret\n"] and log.getvalue() == ""
assert runner.sta_results(text) == {
    "associated": True, "disconnected_after_association": True,
    "ipv4_bound": False, "dns_resolved": False, "ping_reply": False,
    "http_get": False, "https_get": False, "http_download": False,
    "https_example_result": "no_result",
    "download_readback": False,
    "download_collision_refused": False,
    "download_preserved_after_collision": False, "download_removed": False,
    "sntp_synced": False, "date_reported": False,
}
download_path = "/sd/maia-http-a1b2.html"
download_command = f"http-download example.com / {download_path}"
cat_command = f"cat {download_path}"
rm_command = f"rm {download_path}"
download_body = "<title>Example Domain</title>"
download_result = runner.sta_results(
    "STA: associated;\n"
    f"msh> {download_command}\n"
    f"http-download: HTTP status=200 saved 42 bytes to {download_path}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {download_command}\n"
    f"{runner.STA_HTTP_DOWNLOAD_EXISTS}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {rm_command}\n"
    f"msh> {cat_command}\n"
    f"cat: cannot open '{download_path}'\n"
    "Wi-Fi disconnected.\nSTA: disconnected;\n"
)
assert download_result["http_download"]
assert download_result["download_readback"]
assert download_result["download_collision_refused"]
assert download_result["download_preserved_after_collision"]
assert download_result["download_removed"]
changed_after_collision = runner.sta_results(
    "STA: associated;\n"
    f"msh> {download_command}\n"
    f"http-download: HTTP status=200 saved 42 bytes to {download_path}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {download_command}\n"
    f"{runner.STA_HTTP_DOWNLOAD_EXISTS}\n"
    f"msh> {cat_command}\n<title>Changed</title>\n"
    f"msh> {rm_command}\n"
    f"msh> {cat_command}\ncat: cannot open '{download_path}'\n"
    "Wi-Fi disconnected.\nSTA: disconnected;\n"
)
assert changed_after_collision["download_readback"]
assert changed_after_collision["download_collision_refused"]
assert changed_after_collision["download_preserved_after_collision"] is False
missing_collision = runner.sta_results(
    "STA: associated;\n"
    f"msh> {download_command}\n"
    f"http-download: HTTP status=200 saved 42 bytes to {download_path}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {download_command}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {rm_command}\n"
    f"msh> {cat_command}\ncat: cannot open '{download_path}'\n"
    "Wi-Fi disconnected.\nSTA: disconnected;\n"
)
assert missing_collision["download_collision_refused"] is False
assert missing_collision["download_preserved_after_collision"] is False
wrong_removed_path = runner.sta_results(
    "STA: associated;\n"
    f"msh> {download_command}\n"
    f"http-download: HTTP status=200 saved 42 bytes to {download_path}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {download_command}\n{runner.STA_HTTP_DOWNLOAD_EXISTS}\n"
    f"msh> {cat_command}\n{download_body}\n"
    f"msh> {rm_command}\n"
    "msh> cat /sd/maia-http-deadbeef.html\n"
    "cat: cannot open '/sd/maia-http-deadbeef.html'\n"
    "Wi-Fi disconnected.\nSTA: disconnected;\n"
)
assert wrong_removed_path["download_removed"] is False
assert runner.sta_results("STA: associated;\nexample.com has address 93.184.215.14\n"
                          "Wi-Fi disconnected.\nSTA: disconnected;\n")["dns_resolved"]
assert not runner.sta_results("STA: associated;\nWi-Fi disconnected.\n"
                              "example.com has address 93.184.215.14\n")["dns_resolved"]
assert runner.sta_results("STA: associated;\n192.168.1.1: icmp_seq=1 time=4.125 ms\n"
                          "Wi-Fi disconnected.\nSTA: disconnected;\n")["ping_reply"]
assert not runner.sta_results("STA: associated;\nWi-Fi disconnected.\n"
                              "192.168.1.1: icmp_seq=1 time=4.125 ms\n")["ping_reply"]
assert runner.sta_results(
    "STA: associated;\n"
    "Time synchronized successfully: 2026-12-05 18:20:30 UTC\n"
    "msh> date\n2026-12-05 18:20:31 UTC\n"
    "Wi-Fi disconnected.\nSTA: disconnected;\n")["sntp_synced"]
https_response = (
    "STA: associated;\n"
    "msh> https-get www.maiaplatform.org /robots.txt\n"
    "https-get: HTTPS status=200 body=69 bytes\n"
    "msh> https-get example.com /\n"
    f"{runner.STA_HTTPS_CERT_REJECTED}\n"
    "msh> wifi disconnect\nWi-Fi disconnected.\nSTA: disconnected;\n"
)
assert runner.sta_results(https_response)["https_get"]
assert runner.sta_results(https_response)["https_example_result"] == "certificate_rejected"
assert not runner.sta_results(
    https_response.replace("body=69", "body=68"))["https_get"]
assert not runner.sta_results(
    https_response.replace("status=200", "status=301"))["https_get"]
assert not runner.sta_results(
    https_response.replace("https-get: HTTPS status=200 body=69 bytes\n", "")
    .replace(runner.STA_HTTPS_CERT_REJECTED, "https-get: HTTPS status=200 body=69 bytes")
)["https_get"]
assert runner.sta_results(https_response.replace(
    runner.STA_HTTPS_CERT_REJECTED, "https-get: HTTPS status=200 body=577 bytes"
))["https_example_result"] == "http_200"
assert runner.sta_results(
    "STA: associated;\nWi-Fi disconnected.\n"
    "Time synchronized successfully: 2026-12-05 18:20:30 UTC\n"
    "STA: disconnected;\n")["sntp_synced"] is False
assert runner.sta_results("STA: associated; IPv4 10.0.0.2 mask 255.0.0.0 gw 10.0.0.1 "
                          "(DHCP bound)\nWi-Fi disconnected.\nSTA: disconnected;\n"
                          )["ipv4_bound"]
assert not runner.sta_results("STA: associated;\nWi-Fi disconnected.\n"
                              "STA: disconnected; (DHCP bound)\n")["ipv4_bound"]
timing_crlf = (
    "[TLS_TIMING] host=www.maiaplatform.org server_addr=16c862c8 result=0 "
    "wall_us=28053175 mbedtls_us=27710567 wait_us=342588 "
    "want_read=3 want_write=0\r\n"
)
assert len(runner.STA_HTTPS_TIMING.findall(timing_crlf)) == 1
clock = Clock()
port = Port(clock, [b"msh>", b"STA: disconnected;\n", b"", b"", b"",
                    b"Wi-Fi disconnected.\nSTA: disconnected;\n"])
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    text = runner.capture("fake", 5, io.StringIO(), runner.STA_DISCONNECTED, 0,
                          "msh>", b"wifi status\nwifi disconnect\n", 0.2,
                          private=True)
assert port.writes == [b"wifi status\n", b"wifi disconnect\n"]
assert text.endswith("Wi-Fi disconnected.\nSTA: disconnected;\n")


class NetworkCommandPort(Port):
    def __init__(self, clock):
        super().__init__(clock, [b"msh> "])
        self.running_until = 0.0

    def write(self, data):
        assert self.clock.now >= self.running_until, "command sent while the shell is busy"
        if data.startswith(b"https-get "):
            self.running_until = self.clock.now + 55
        if data.startswith(b"sntp "):
            self.running_until = self.clock.now + 50
        if data == b"wifi disconnect\n":
            self.chunks.append(b"Wi-Fi disconnected.\nSTA: disconnected;\n")
        return super().write(data)


clock = Clock()
port = NetworkCommandPort(clock)
commands = (f"sntp pool.ntp.org\ndate\n{runner.STA_HTTPS_MAIA_COMMAND}\n"
            f"{runner.STA_HTTPS_EXAMPLE_COMMAND}\nwifi disconnect\n").encode("ascii")
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    text = runner.capture("fake", 200, io.StringIO(), runner.STA_DISCONNECTED,
                          input_marker="msh>", input_data=commands,
                          input_line_delay=15.0, private=True,
                          reply_delays={b"sntp": runner.STA_SNTP_REPLY_DELAY_SECONDS,
                                        b"https-get": runner.STA_HTTPS_REPLY_DELAY_SECONDS})
assert port.writes == commands.splitlines(keepends=True)
assert text.endswith("Wi-Fi disconnected.\nSTA: disconnected;\n")

assert not runner.sta_results("Wi-Fi disconnected.\nSTA: disconnected;\n"
                              "STA: associated;\n")["disconnected_after_association"]
assert not runner.sta_results("STA: associated;\nSTA: disconnected;\n"
                              )["disconnected_after_association"]

clock = Clock()
port = Port(clock, [b"MAIA_F1_RUNTIME_PASS\n"])
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    try:
        runner.capture(
            "fake", 2, io.StringIO(), "MAIA_F1_RUNTIME_PASS", 0,
            "MAIA_F1_RUNTIME_INPUT_READY", b"Maia"
        )
    except RuntimeError as error:
        assert "input marker" in str(error)
    else:
        raise AssertionError("missing input marker must not silently skip input")
assert port.writes == []

text, elapsed, log = run_capture([b"boot\n"], seconds=1, observe_seconds=3)
assert text == "boot\n" and 1.2 <= elapsed < 1.4
assert "VISUAL_OBSERVATION_STARTED" not in log

text, elapsed, log = run_capture([b"msh> ", b"MAIA_NATIVE_FATAL\n"], observe_seconds=3)
assert "MAIA_NATIVE_FATAL" in text and elapsed < 1
assert log.count("VISUAL_OBSERVATION_STARTED") == 1

clock = Clock()
port = Port(clock, [RuntimeError("read failed")])
with patch.object(runner.serial, "Serial", return_value=port, create=True), \
     patch.object(runner.time, "monotonic", clock.monotonic), \
     patch.object(runner.time, "sleep", clock.sleep):
    try:
        runner.capture("fake", 2, io.StringIO(), "msh> ")
    except RuntimeError as error:
        assert str(error) == "read failed"
    else:
        raise AssertionError("capture must propagate unexpected read failures")
assert port.closed


def backup_bytes():
    header = bytearray(24)
    header[0] = 0xE9
    header[1] = 1
    image = bytes(header) + struct.pack("<II", 0x40000020, 4) + b"test"
    return image + bytes(8192 - len(image))


with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    image = directory / "probe.bin"
    image.write_bytes(b"probe")
    writes = []
    capture_calls = []
    fatal = False
    fail_capture = False
    interrupt_write = False
    interrupt_restore = False
    restore_hash = True

    def esptool(port, *args, log):
        assert "MAIA_WIFI_PASSWORD" not in os.environ
        if "read_flash" in args:
            Path(args[-1]).write_bytes(backup_bytes())
        elif "image_info" in args:
            return "Checksum: (valid)"
        elif "write_flash" in args:
            writes.append(Path(args[-1]).name)
            if writes[-1] == "probe.bin" and interrupt_write:
                os.kill(os.getpid(), signal.SIGTERM)
            if writes[-1] == "factory-backup-app.bin":
                assert signal.getsignal(signal.SIGTERM) == signal.SIG_IGN
                if interrupt_restore:
                    os.kill(os.getpid(), signal.SIGTERM)
                return "Hash of data verified." if restore_hash else ""
        return ""

    def capture(port, seconds, log, marker=None, observe_seconds=0,
                input_marker=None, input_data=None, input_line_delay=0.0,
                private=False, reply_delays=None):
        capture_calls.append((marker, observe_seconds, input_marker, input_data, input_line_delay))
        if private:
            if marker is not None:
                assert marker == runner.STA_DISCONNECTED
                commands = input_data.splitlines()
                if reply_delays:
                    minimum_schedule = sum(
                        max(input_line_delay, reply_delays.get(command.split()[0], 0))
                        for command in commands[:-1])
                    assert minimum_schedule + 20 <= seconds
                    if b"sntp" in reply_delays:
                        assert reply_delays[b"sntp"] >= 50
                    if b"http-seq" in reply_delays:
                        assert reply_delays[b"http-seq"] >= 40
                if commands[5] == b"sntp pool.ntp.org":
                    assert reply_delays[b"https-get"] >= 55
                    fixed_commands = [
                        b"wifi scan", b'wifi connect "Test Net" test-secret',
                        b"wifi status", b"wifi status", b"ifconfig",
                        b"sntp pool.ntp.org", b"date",
                    ]
                    timing_samples = commands.count(
                        b"https-get www.maiaplatform.org /robots.txt")
                    assert 1 <= timing_samples <= runner.STA_HTTPS_TIMING_MAX_SAMPLES
                    assert commands == fixed_commands + [
                        b"https-get www.maiaplatform.org /robots.txt"
                    ] * timing_samples + [
                        b"https-get example.com /",
                        b"wifi disconnect", b"wifi status",
                    ]
                    output = (
                        "STA: associated; IPv4 192.168.1.34 (DHCP bound)\n"
                        "Time synchronized successfully: 2026-12-05 18:20:30 UTC\n"
                        "msh> date\n2026-12-05 18:20:31 UTC\n"
                    )
                    for sample in range(timing_samples):
                        output += (
                            "msh> https-get www.maiaplatform.org /robots.txt\n"
                            f"[TLS_TIMING] host=www.maiaplatform.org "
                            f"server_addr=7f000001 result=0 "
                            f"wall_us={1000000 + sample} mbedtls_us=800000 "
                            "wait_us=100000 want_read=2 want_write=1\r\n"
                            "https-get: HTTPS status=200 body=69 bytes\n"
                        )
                    return output + (
                        "msh> https-get example.com /\n"
                        f"[TLS_TIMING] host=example.com server_addr=7f000001 "
                        f"result=-5 wall_us=900000 "
                        "mbedtls_us=700000 wait_us=100000 want_read=1 want_write=1\r\n"
                        f"{runner.STA_HTTPS_CERT_REJECTED}\n"
                        "msh> wifi disconnect\nWi-Fi disconnected.\nSTA: disconnected;\n"
                    )
                if commands[6].startswith(b"http-download "):
                    assert reply_delays is None
                    assert commands[:6] == [
                        b"wifi scan", b'wifi connect "Test Net" test-secret',
                        b"wifi status", b"wifi status", b"ifconfig",
                        b"ping 192.168.1.16 1",
                    ]
                    assert commands[6].startswith(
                        b"http-download 192.168.1.16 /oversize /sd/o")
                    limit_path = commands[6].split()[3]
                    assert commands[7] == b"cat " + limit_path
                    assert commands[8].startswith(
                        b"http-download 192.168.1.16 /truncated /sd/p")
                    partial_path = commands[8].split()[3]
                    assert commands[9] == b"cat " + partial_path
                    assert commands[10].startswith(
                        b"http-download 192.168.1.16 /close /sd/c")
                    close_path = commands[10].split()[3]
                    assert commands[11] == b"cat " + close_path
                    assert commands[12:] == [b"wifi disconnect", b"wifi status"]
                    assert max(map(len, commands)) <= 62
                    return (
                        "STA: associated; IPv4 192.168.1.34 mask "
                        "255.255.255.0 gw 192.168.1.1 (DHCP bound)\n"
                        "192.168.1.16: icmp_seq=1 time=4.125 ms\n"
                        f"msh> {commands[6].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_LIMIT_ERROR}\n"
                        f"msh> {commands[7].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_MISSING} "
                        f"'{limit_path.decode()}'\n"
                        f"msh> {commands[8].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_TRUNCATED_ERROR}\n"
                        f"msh> {commands[9].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_MISSING} "
                        f"'{partial_path.decode()}'\n"
                        f"msh> {commands[10].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_LIMIT_ERROR}\n"
                        f"msh> {commands[11].decode()}\n"
                        f"{runner.STA_HTTP_EDGE_MISSING} "
                        f"'{close_path.decode()}'\n"
                        "msh> wifi disconnect\nWi-Fi disconnected.\n"
                        "STA: disconnected;\n")
                if commands[6] == b"http-get 192.168.1.16 /chunked 18080":
                    assert reply_delays is None
                    assert commands == [
                        b"wifi scan", b'wifi connect "Test Net" test-secret',
                        b"wifi status", b"wifi status", b"ifconfig",
                        b"ping 192.168.1.16 1",
                        b"http-get 192.168.1.16 /chunked 18080",
                        b"wifi disconnect", b"wifi status",
                    ]
                    assert max(map(len, commands)) <= 62
                    return (
                        "STA: associated; IPv4 192.168.1.34 mask "
                        "255.255.255.0 gw 192.168.1.1 (DHCP bound)\n"
                        f"msh> {commands[6].decode()}\n"
                        "http-get: HTTP status=200 body=23 bytes\n"
                        f"{runner.STA_HTTP_CHUNKED_BODY.decode()}"
                        "msh> wifi disconnect\nWi-Fi disconnected.\n"
                        "STA: disconnected;\n")
                if commands[6] == b"http-seq 192.168.1.16 /ka1 /ka2 18080":
                    assert reply_delays == {b"http-seq": 40.0}
                    assert commands == [
                        b"wifi scan", b'wifi connect "Test Net" test-secret',
                        b"wifi status", b"wifi status", b"ifconfig",
                        b"ping 192.168.1.16 1",
                        b"http-seq 192.168.1.16 /ka1 /ka2 18080",
                        b"wifi disconnect", b"wifi status",
                    ]
                    assert max(map(len, commands)) <= 62
                    return (
                        "STA: associated; IPv4 192.168.1.34 mask "
                        "255.255.255.0 gw 192.168.1.1 (DHCP bound)\n"
                        f"msh> {commands[6].decode()}\n"
                        "http-seq: wifi status before GET 1: C6 link: ready; "
                        "STA: associated; frames rx 100 err 3 tx 10 err 0\n"
                        "http-seq: first HTTP status=200 body=27 bytes\n"
                        "fixture-connection=4 first\n"
                        "http-seq: connection reused\n"
                        "http-seq: wifi status after GET 1: C6 link: ready; "
                        "STA: associated; frames rx 108 err 3 tx 12 err 0\n"
                        "http-seq: second HTTP status=200 body=28 bytes\n"
                        "fixture-connection=4 second\n"
                        "http-seq: wifi status after GET 2: C6 link: ready; "
                        "STA: associated; frames rx 116 err 4 tx 14 err 0\n"
                        "msh> wifi disconnect\nWi-Fi disconnected.\n"
                        "STA: disconnected;\n"
                        "msh> wifi status\nC6 link: ready; STA: disconnected; "
                        "IPv4 unavailable; frames rx 120 err 7 tx 15 err 0\n")
                if commands[6].startswith(b"http-get "):
                    assert reply_delays is None
                    assert commands == [
                        b"wifi scan", b'wifi connect "Test Net" test-secret',
                        b"wifi status", b"wifi status", b"ifconfig",
                        b"ping 192.168.1.16 1",
                        b"http-get 192.168.1.16 /redirect 18080",
                        b"wifi disconnect", b"wifi status",
                    ]
                    assert max(map(len, commands)) <= 62
                    return (
                        "STA: associated; IPv4 192.168.1.34 mask "
                        "255.255.255.0 gw 192.168.1.1 (DHCP bound)\n"
                        "192.168.1.16: icmp_seq=1 time=4.125 ms\n"
                        f"msh> {commands[6].decode()}\n"
                        "http-get: HTTP status=200 body=23 bytes\n"
                        f"{runner.STA_HTTP_REDIRECT_BODY.decode()}"
                        "msh> wifi disconnect\nWi-Fi disconnected.\n"
                        "STA: disconnected;\n")
                assert set(reply_delays) == {b"sntp"}
                assert commands[:9] == [
                    b"wifi scan", b'wifi connect "Test Net" test-secret',
                    b"wifi status", b"wifi status", b"ifconfig",
                    b"nslookup example.com", b"ping 192.168.1.1 1", b"mem",
                    b"http-get example.com /",
                ]
                assert commands[9].startswith(b"http-download example.com / /sd/maia-http-")
                download_path = commands[9].split()[-1]
                assert commands[10] == b"cat " + download_path
                assert commands[11] == commands[9]
                assert commands[12] == b"cat " + download_path
                assert commands[13] == b"rm " + download_path
                assert commands[14] == b"cat " + download_path
                assert commands[15:] == [
                    b"sntp pool.ntp.org", b"date", b"wifi disconnect", b"wifi status",
                ]
                return ("wifi connect \"Test Net\" test-secret\nSTA: associated;\n"
                        "192.168.1.1: icmp_seq=1 time=4.125 ms\n"
                        "http-get: HTTP status=200 body=42 bytes\n"
                        f"msh> {commands[9].decode()}\n"
                        f"http-download: HTTP status=200 saved 42 bytes to {download_path.decode()}\n"
                        f"msh> {commands[10].decode()}\n<title>Example Domain</title>\n"
                        f"msh> {commands[11].decode()}\n"
                        f"{runner.STA_HTTP_DOWNLOAD_EXISTS}\n"
                        f"msh> {commands[12].decode()}\n<title>Example Domain</title>\n"
                        f"msh> {commands[13].decode()}\n"
                        f"msh> {commands[14].decode()}\n"
                        f"cat: cannot open '{download_path.decode()}'\n"
                        "Time synchronized successfully: 2026-12-05 18:20:30 UTC\n"
                        "msh> date\n2026-12-05 18:20:31 UTC\n"
                        "msh> wifi disconnect\nWi-Fi disconnected.\nSTA: disconnected;\n")
            return "test-secret\nmsh> "
        if marker is not None:
            if fail_capture:
                raise RuntimeError("capture failed")
            return "msh> " + ("MAIA_NATIVE_FATAL\n" if fatal else "")
        return "restored\n"

    def run(arguments, name, capture_fn=capture):
        argv = ["runner", "--image", str(image), "--out", str(directory / name), *arguments]
        with patch.object(sys, "argv", argv), patch.object(runner, "esptool", esptool), \
             patch.object(runner, "capture", capture_fn), contextlib.redirect_stderr(io.StringIO()), \
             contextlib.redirect_stdout(io.StringIO()):
            try:
                return runner.main()
            except SystemExit as error:
                return error.code

    assert run(["--marker", "msh> ", "--observe-seconds", "3"], "success") == 0
    report = json.loads((directory / "success/report.json").read_text())
    assert report["probe_pass"] and report["restore_verified"]
    assert report["boots"][0]["marker"] and not report["boots"][0]["fatal"]
    assert capture_calls == [("msh> ", 3, None, None, 0), (None, 0, None, None, 0)]
    assert writes == ["probe.bin", "factory-backup-app.bin"]

    capture_calls.clear()
    assert run([
        "--marker", "msh> ", "--input-marker", "READY", "--input-hex", "4d616961",
        "--input-line-delay", "0.5"
    ], "send-input") == 0
    assert capture_calls == [("msh> ", 0, "READY", b"Maia", 0.5), (None, 0, None, None, 0)]

    with patch.object(sys.stdin, "isatty", return_value=True), \
         patch.dict(os.environ), \
         patch.object(runner.getpass, "getpass", return_value="test-secret"):
        os.environ.pop("MAIA_WIFI_PASSWORD", None)
        assert run(["--wifi-sta-test", "--wifi-ssid", "Test Net",
                "--capture-seconds", "340"], "private") == 0
        assert run(["--wifi-sta-test", "--wifi-ssid", 'Test"Net',
                "--capture-seconds", "340"], "bad-ssid") == 2
        assert run(["--https-test", "--capture-seconds", "300"],
                   "https-needs-sta") == 2
    private = directory / "private"
    report = json.loads((private / "report.json").read_text())
    assert report["probe_pass"] and report["restore_verified"] and report["restore_shell_seen"]
    assert report["boots"][0]["disconnected_after_association"]
    assert report["boots"][0]["ping_reply"]
    assert report["boots"][0]["http_get"]
    assert report["boots"][0]["http_download"]
    assert report["boots"][0]["download_readback"]
    assert report["boots"][0]["download_collision_refused"]
    assert report["boots"][0]["download_preserved_after_collision"]
    assert report["boots"][0]["download_removed"]
    assert report["boots"][0]["sntp_synced"]
    assert report["boots"][0]["date_reported"]
    assert "test-secret" not in (private / "probe-boot-1.log").read_text()
    assert "test-secret" not in (private / "run.log").read_text()
    assert "test-secret" not in (private / "report.json").read_text()

    https_args = [
        "--wifi-sta-test", "--https-test", "--wifi-ssid", "Test Net",
        "--capture-seconds", "300",
    ]
    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run(https_args, "https") == 0
    https_report = json.loads((directory / "https/report.json").read_text())
    assert https_report["probe_pass"] and https_report["https_test"]
    assert "download_path" not in https_report
    assert https_report["boots"][0]["https_get"]
    assert https_report["boots"][0]["https_example_result"] == "certificate_rejected"

    https_timing_args = [
        "--wifi-sta-test", "--https-test", "--https-timing-samples", "5",
        "--wifi-ssid", "Test Net", "--capture-seconds", "540",
    ]
    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run(https_timing_args, "https-timing") == 0
    timing_report = json.loads((directory / "https-timing/report.json").read_text())
    assert timing_report["probe_pass"] and timing_report["restore_verified"]
    assert timing_report["https_timing_samples_requested"] == 5
    assert timing_report["boots"][0]["https_handshake_samples_valid"]
    assert len(timing_report["boots"][0]["https_handshake_samples"]) == 5
    assert timing_report["boots"][0]["https_timing_gets"] == 5
    assert timing_report["boots"][0]["https_example_result"] == "certificate_rejected"

    def capture_missing_timing_sample(*args, **kwargs):
        text = capture(*args, **kwargs)
        line = ("[TLS_TIMING] host=www.maiaplatform.org server_addr=7f000001 "
                "result=0 wall_us=1000000 ")
        return text.replace(line, "", 1)

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run(https_timing_args, "https-timing-missing",
                   capture_missing_timing_sample) == 1
    missing_timing_report = json.loads(
        (directory / "https-timing-missing/report.json").read_text())
    assert not missing_timing_report["probe_pass"]
    assert not missing_timing_report["boots"][0]["https_handshake_samples_valid"]

    def capture_missing_verified_get(*args, **kwargs):
        return capture(*args, **kwargs).replace(
            "https-get: HTTPS status=200 body=69 bytes\n", "", 1)

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run(https_timing_args, "https-timing-missing-get",
                   capture_missing_verified_get) == 1
    missing_get_report = json.loads(
        (directory / "https-timing-missing-get/report.json").read_text())
    assert not missing_get_report["probe_pass"]
    assert missing_get_report["boots"][0]["https_timing_gets"] == 4

    def capture_control_does_not_reject(*args, **kwargs):
        return capture(*args, **kwargs).replace(
            runner.STA_HTTPS_CERT_REJECTED,
            "https-get: TLS failed")

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run(https_timing_args, "https-timing-bad-control",
                   capture_control_does_not_reject) == 1
    bad_control_report = json.loads(
        (directory / "https-timing-bad-control/report.json").read_text())
    assert not bad_control_report["probe_pass"]
    assert bad_control_report["boots"][0]["https_example_result"] == "failed"

    def capture_without_sntp(*args, **kwargs):
        return capture(*args, **kwargs).replace(
            "Time synchronized successfully: 2026-12-05 18:20:30 UTC",
            "sntp: timeout")

    def capture_example_only(*args, **kwargs):
        return capture(*args, **kwargs).replace(
            "https-get: HTTPS status=200 body=69 bytes", "https-get: TLS failed"
        ).replace(runner.STA_HTTPS_CERT_REJECTED, "https-get: HTTPS status=200 body=69 bytes")

    for name, capture_fn in (
        ("https-no-sntp", capture_without_sntp), ("https-example-only", capture_example_only)
    ):
        with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
            assert run(https_args, name, capture_fn) == 1
        rejected = json.loads((directory / name / "report.json").read_text())
        assert not rejected["probe_pass"] and rejected["restore_verified"]

    with patch.object(sys.stdin, "isatty", return_value=False), \
         patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}), \
         patch.object(runner.getpass, "getpass") as prompt:
        assert run(["--wifi-sta-test", "--wifi-ssid", "Test Net",
                     "--capture-seconds", "340"], "private-env") == 0
        prompt.assert_not_called()
    private_env = directory / "private-env"
    assert json.loads((private_env / "report.json").read_text())["restore_verified"]
    assert "test-secret" not in (private_env / "run.log").read_text()
    assert "test-secret" not in (private_env / "report.json").read_text()

    class BlockedPort(Port):
        def write(self, data):
            if data.startswith(b"wifi connect "):
                assert 0 < self.write_timeout <= 2.0
                raise serial.SerialTimeoutException("test-secret")
            return super().write(data)

    clock = Clock()
    blocked_port = BlockedPort(clock, [b"msh> "])
    restore_port = Port(clock, [b"msh> "])
    writes.clear()
    with patch.object(runner.serial, "Serial", side_effect=[blocked_port, restore_port],
                      create=True), \
         patch.object(runner.time, "monotonic", clock.monotonic), \
         patch.object(runner.time, "sleep", clock.sleep), \
         patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        try:
            run(["--wifi-sta-test", "--https-test", "--wifi-ssid", "Test Net",
                 "--capture-seconds", "300"], "write-timeout", runner.capture)
        except RuntimeError as error:
            assert str(error) == "serial input write timed out"
            assert error.__suppress_context__
        else:
            raise AssertionError("a serial write timeout must fail the probe")
    assert blocked_port.closed and restore_port.closed
    assert writes == ["probe.bin", "factory-backup-app.bin"]
    timeout_out = directory / "write-timeout"
    timeout_report = json.loads((timeout_out / "report.json").read_text())
    assert not timeout_report["probe_pass"] and timeout_report["restore_verified"]
    assert timeout_report["restore_shell_seen"]
    timeout_log = (timeout_out / "run.log").read_text()
    assert "serial input write timed out" in timeout_log and "test-secret" not in timeout_log

    with patch.object(sys.stdin, "isatty", return_value=True), \
         patch.dict(os.environ), \
         patch.object(runner.getpass, "getpass", return_value="test-secret"):
        os.environ.pop("MAIA_WIFI_PASSWORD", None)
        assert run([
            "--wifi-download-edge-test", "--wifi-ssid", "Test Net",
            "--http-fixture-host", "192.168.1.16", "--capture-seconds", "240",
        ], "download-edge") == 0
    edge = directory / "download-edge"
    edge_report = json.loads((edge / "report.json").read_text())
    assert edge_report["probe_pass"] and edge_report["restore_verified"]
    assert edge_report["restore_shell_seen"]
    assert edge_report["http_fixture_host"] == "192.168.1.16"
    assert edge_report["http_fixture_port"] == 18080
    assert edge_report["download_close_path"].startswith("/sd/c")
    edge_boot = edge_report["boots"][0]
    assert edge_boot["associated"] and edge_boot["ipv4_bound"]
    assert edge_boot["fixture_host_ping_reply"]
    assert edge_boot["download_limit_rejected"]
    assert edge_boot["download_limit_file_removed"]
    assert edge_boot["download_truncated_rejected"]
    assert edge_boot["download_partial_file_removed"]
    assert edge_boot["download_close_oversize_rejected"]
    assert edge_boot["download_close_oversize_file_removed"]
    assert edge_boot["disconnected_after_association"]
    assert "test-secret" not in (edge / "probe-boot-1.log").read_text()
    edge_text = (edge / "probe-boot-1.log").read_text()
    changed_edge_result = runner.wifi_download_edge_results(
        edge_text.replace(
            runner.STA_HTTP_EDGE_LIMIT_ERROR,
            "http-download: connection failed"),
        "192.168.1.16", 18080,
        edge_report["download_limit_path"], edge_report["download_partial_path"],
        edge_report["download_close_path"])
    assert changed_edge_result["download_limit_rejected"] is False
    missing_partial_cleanup = runner.wifi_download_edge_results(
        edge_text.replace(
            f"{runner.STA_HTTP_EDGE_MISSING} "
            f"'{edge_report['download_partial_path']}'",
            "partial bytes remain"),
        "192.168.1.16", 18080,
        edge_report["download_limit_path"], edge_report["download_partial_path"],
        edge_report["download_close_path"])
    assert missing_partial_cleanup["download_partial_file_removed"] is False
    close_command = (
        f"http-download 192.168.1.16 /close "
        f"{edge_report['download_close_path']} 18080")
    missing_close_error = runner.wifi_download_edge_results(
        edge_text.replace(
            f"msh> {close_command}\n{runner.STA_HTTP_EDGE_LIMIT_ERROR}",
            f"msh> {close_command}\nhttp-download: connection failed"),
        "192.168.1.16", 18080,
        edge_report["download_limit_path"], edge_report["download_partial_path"],
        edge_report["download_close_path"])
    assert missing_close_error["download_close_oversize_rejected"] is False

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run([
            "--wifi-http-redirect-test", "--wifi-ssid", "Test Net",
            "--http-fixture-host", "192.168.1.16", "--capture-seconds", "180",
        ], "http-redirect") == 0
    redirect = directory / "http-redirect"
    redirect_report = json.loads((redirect / "report.json").read_text())
    assert redirect_report["probe_pass"] and redirect_report["restore_verified"]
    assert redirect_report["restore_shell_seen"]
    assert redirect_report["wifi_test"] == "http_redirect"
    assert redirect_report["http_fixture_host"] == "192.168.1.16"
    assert redirect_report["http_fixture_port"] == 18080
    assert redirect_report["boots"][0]["redirect_final_response"]
    assert redirect_report["boots"][0]["redirect_intermediate_body_hidden"]
    redirect_text = (redirect / "probe-boot-1.log").read_text()
    assert "test-secret" not in redirect_text
    assert "test-secret" not in (redirect / "run.log").read_text()
    assert "test-secret" not in (redirect / "report.json").read_text()
    changed_redirect = runner.wifi_http_redirect_results(
        redirect_text.replace("HTTP status=200 body=23 bytes",
                              "HTTP status=301 body=23 bytes"),
        "192.168.1.16", 18080)
    assert changed_redirect["redirect_final_response"] is False
    leaked_intermediate = runner.wifi_http_redirect_results(
        redirect_text.replace(
            "redirect-final-fixture\n",
            "redirect-final-fixture\nintermediate-body-must-not-leak\n"),
        "192.168.1.16", 18080)
    assert leaked_intermediate["redirect_intermediate_body_hidden"] is False

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run([
            "--wifi-http-chunked-test", "--wifi-ssid", "Test Net",
            "--http-fixture-host", "192.168.1.16", "--capture-seconds", "180",
        ], "http-chunked") == 0
    chunked = directory / "http-chunked"
    chunked_report = json.loads((chunked / "report.json").read_text())
    assert chunked_report["probe_pass"] and chunked_report["restore_verified"]
    assert chunked_report["restore_shell_seen"]
    assert chunked_report["wifi_test"] == "http_chunked"
    assert chunked_report["boots"][0]["fixture_host_ping_reply"] is False
    assert chunked_report["boots"][0]["chunked_final_response"]
    assert chunked_report["boots"][0]["chunked_framing_hidden"]
    chunked_text = (chunked / "probe-boot-1.log").read_text()
    assert "test-secret" not in chunked_text
    assert "test-secret" not in (chunked / "run.log").read_text()
    assert "test-secret" not in (chunked / "report.json").read_text()
    invalid_chunked = runner.wifi_http_chunked_results(
        chunked_text.replace("HTTP status=200 body=23 bytes",
                             "HTTP status=301 body=23 bytes"),
        "192.168.1.16", 18080)
    assert invalid_chunked["chunked_final_response"] is False
    leaked_chunked_framing = runner.wifi_http_chunked_results(
        chunked_text.replace(
            "chunked-response-final\n",
            "chunked-response-final\nX-Fixture-Trailer: accepted\n"),
        "192.168.1.16", 18080)
    assert leaked_chunked_framing["chunked_framing_hidden"] is False

    with patch.dict(os.environ, {"MAIA_WIFI_PASSWORD": "test-secret"}):
        assert run([
            "--wifi-http-keepalive-test", "--wifi-ssid", "Test Net",
            "--http-fixture-host", "192.168.1.16", "--capture-seconds", "180",
        ], "http-keepalive") == 0
    keepalive = directory / "http-keepalive"
    keepalive_report = json.loads((keepalive / "report.json").read_text())
    assert keepalive_report["probe_pass"] and keepalive_report["restore_verified"]
    assert keepalive_report["restore_shell_seen"]
    assert keepalive_report["wifi_test"] == "http_keepalive"
    assert keepalive_report["boots"][0]["fixture_host_ping_reply"] is False
    assert keepalive_report["boots"][0]["first_response_received"]
    assert keepalive_report["boots"][0]["second_response_received"]
    assert keepalive_report["boots"][0]["client_reused_connection"]
    assert keepalive_report["boots"][0]["fixture_confirmed_same_connection"]
    assert keepalive_report["boots"][0]["rx_counter_samples_complete"]
    assert keepalive_report["boots"][0]["rx_counter_samples"] == {
        "before_get_1": {"frames": 100, "errors": 3},
        "after_get_1": {"frames": 108, "errors": 3},
        "after_get_2": {"frames": 116, "errors": 4},
        "after_disconnect": {"frames": 120, "errors": 7},
    }
    keepalive_text = (keepalive / "probe-boot-1.log").read_text()
    assert "test-secret" not in keepalive_text
    assert "test-secret" not in (keepalive / "run.log").read_text()
    assert "test-secret" not in (keepalive / "report.json").read_text()
    assert runner.wifi_http_keepalive_results(
        keepalive_text.replace("http-seq: second HTTP status=200",
                               "http-seq: second HTTP status=500"),
        "192.168.1.16", 18080)["second_response_received"] is False
    assert runner.wifi_http_keepalive_results(
        keepalive_text.replace("fixture-connection=4 second",
                               "fixture-connection=5 second"),
        "192.168.1.16", 18080)["fixture_confirmed_same_connection"] is False
    missing_counter_sample = runner.wifi_http_keepalive_results(
        keepalive_text.replace(
            "http-seq: wifi status after GET 1:", "http-seq: Wi-Fi status"),
        "192.168.1.16", 18080)
    assert missing_counter_sample["rx_counter_samples_complete"] is False
    assert missing_counter_sample["rx_counter_samples"]["after_get_1"] is None

    writes.clear()
    with patch.object(sys.stdin, "isatty", return_value=False), \
         patch.dict(os.environ), \
         patch.object(runner.getpass, "getpass") as prompt:
        os.environ.pop("MAIA_WIFI_PASSWORD", None)
        assert run(["--wifi-sta-test", "--wifi-ssid", "Test Net",
                    "--capture-seconds", "340"], "no-tty") == 2
        prompt.assert_not_called()
    assert not writes and not (directory / "no-tty").exists()

    fatal = True
    writes.clear()
    assert run(["--marker", "msh> "], "fatal") == 1
    report = json.loads((directory / "fatal/report.json").read_text())
    assert not report["probe_pass"] and report["boots"][0]["fatal"]
    assert writes == ["probe.bin", "factory-backup-app.bin"]

    fail_capture = True
    writes.clear()
    try:
        run(["--marker", "msh> "], "exception")
    except RuntimeError as error:
        assert str(error) == "capture failed"
    else:
        raise AssertionError("capture failure must propagate after restoration")
    assert writes == ["probe.bin", "factory-backup-app.bin"]
    report = json.loads((directory / "exception/report.json").read_text())
    assert not report["probe_pass"] and report["restore_verified"]

    fail_capture = False
    fatal = False
    interrupt_write = True
    old_handler = signal.getsignal(signal.SIGTERM)
    writes.clear()
    try:
        run(["--marker", "msh> "], "interrupt")
    except InterruptedError:
        pass
    else:
        raise AssertionError("interrupt must propagate after restoration")
    assert writes == ["probe.bin", "factory-backup-app.bin"]
    assert signal.getsignal(signal.SIGTERM) == old_handler
    report = json.loads((directory / "interrupt/report.json").read_text())
    assert not report["probe_pass"] and report["restore_verified"]

    interrupt_write = False
    interrupt_restore = True
    writes.clear()
    assert run(["--marker", "msh> "], "restore-signal") == 0
    assert writes == ["probe.bin", "factory-backup-app.bin"]
    assert signal.getsignal(signal.SIGTERM) == old_handler

    interrupt_restore = False
    restore_hash = False
    writes.clear()
    try:
        run(["--marker", "msh> "], "restore-unverified")
    except RuntimeError as error:
        assert "did not confirm" in str(error)
    else:
        raise AssertionError("unverified restoration must fail explicitly")
    report = json.loads((directory / "restore-unverified/report.json").read_text())
    assert not report["restore_verified"]
    restore_hash = True

    writes.clear()
    image.write_bytes(bytes(4097))
    result = run(["--marker", "msh> "], "uncovered")
    assert "nothing was written" in result and not writes

    for index, arguments in enumerate((
        ["--marker", ""],
        ["--capture-seconds", "nan"],
        ["--capture-seconds", "inf"],
        ["--wifi-sta-test", "--https-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "299"],
        ["--wifi-sta-test", "--https-test", "--https-timing-samples", "5",
         "--wifi-ssid", "Test Net", "--capture-seconds", "539"],
        ["--wifi-sta-test", "--https-test", "--https-timing-samples", "2",
         "--wifi-ssid", "Test Net", "--capture-seconds", "540"],
        ["--wifi-sta-test", "--https-test", "--https-timing-samples", "6",
         "--wifi-ssid", "Test Net", "--capture-seconds", "600"],
        ["--wifi-sta-test", "--https-timing-samples", "5",
         "--wifi-ssid", "Test Net", "--capture-seconds", "540"],
        ["--wifi-sta-test", "--wifi-ssid", "Test Net", "--capture-seconds", "339"],
        ["--observe-seconds", "nan"],
        ["--observe-seconds", "-1"],
        ["--observe-seconds", "661"],
        ["--input-marker", "READY"],
        ["--input-hex", "4d"],
        ["--input-marker", "READY", "--input-hex", "not-hex"],
        ["--input-marker", "", "--input-hex", "4d"],
        ["--input-marker", "READY", "--input-hex", ""],
        ["--wifi-sta-test", "--wifi-ssid", "Test Net", "--capture-seconds", "35",
         "--input-marker", "READY", "--input-hex", "4d"],
        ["--wifi-download-edge-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "239", "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-redirect-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "179", "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-redirect-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "example.com"],
        ["--wifi-http-redirect-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180"],
        ["--wifi-http-redirect-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "192.168.1.16",
         "--http-fixture-port", "65536"],
        ["--wifi-http-chunked-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "179", "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-chunked-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "example.com"],
        ["--wifi-http-chunked-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180"],
        ["--wifi-http-chunked-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "192.168.1.16",
         "--http-fixture-port", "65536"],
        ["--wifi-http-keepalive-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "179", "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-keepalive-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "example.com"],
        ["--wifi-http-keepalive-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180"],
        ["--wifi-http-keepalive-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "180", "--http-fixture-host", "192.168.1.16",
         "--http-fixture-port", "65536"],
        ["--wifi-http-keepalive-test", "--wifi-http-chunked-test",
         "--wifi-ssid", "Test Net", "--capture-seconds", "180",
         "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-chunked-test", "--wifi-http-redirect-test",
         "--wifi-ssid", "Test Net", "--capture-seconds", "180",
         "--http-fixture-host", "192.168.1.16"],
        ["--wifi-http-redirect-test", "--wifi-download-edge-test",
         "--wifi-ssid", "Test Net", "--capture-seconds", "240",
         "--http-fixture-host", "192.168.1.16"],
        ["--wifi-download-edge-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "240", "--http-fixture-host", "example.com"],
        ["--wifi-download-edge-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "240"],
        ["--wifi-download-edge-test", "--wifi-sta-test", "--wifi-ssid", "Test Net",
         "--capture-seconds", "300", "--http-fixture-host", "192.168.1.16"],
    )):
        assert run(arguments, f"invalid-{index}") == 2
        assert not writes

print("PASS: bounded capture, download collision preservation, fatal detection, "
      "HTTP chunked/redirect/download fixtures, backup coverage, and restoration")
