import http.client
import importlib.util
from pathlib import Path
import sys
import threading
from urllib.request import urlopen


sys.dont_write_bytecode = True
root = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location(
    "http_download_fixture", root / "tests/hardware/http_download_fixture.py"
)
fixture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fixture)

server = fixture.create_server("127.0.0.1", 0)
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
host, port = server.server_address
base_url = "http://%s:%d" % (host, port)
try:
    with urlopen(base_url + "/health", timeout=2) as response:
        assert response.status == 200
        assert response.read() == fixture.HEALTH_BODY

    connection = http.client.HTTPConnection(host, port, timeout=2)
    connection.request("GET", "/ka1")
    response = connection.getresponse()
    assert response.status == 200 and response.version == 11
    assert response.getheader("Connection") == "keep-alive"
    first_body = response.read()
    first_socket = connection.sock
    assert first_socket is not None
    connection.request("GET", "/ka2")
    assert connection.sock is first_socket
    response = connection.getresponse()
    assert response.status == 200 and response.version == 11
    assert response.getheader("Connection") == "close"
    second_body = response.read()
    assert first_body.startswith(fixture.KEEPALIVE_BODY_PREFIX)
    assert second_body.startswith(fixture.KEEPALIVE_BODY_PREFIX)
    first_connection, first_label = first_body[
        len(fixture.KEEPALIVE_BODY_PREFIX):].strip().split(b" ")
    second_connection, second_label = second_body[
        len(fixture.KEEPALIVE_BODY_PREFIX):].strip().split(b" ")
    assert first_connection == second_connection
    assert first_label == b"first" and second_label == b"second"
    connection.close()

    with urlopen(base_url + "/close", timeout=2) as response:
        assert response.status == 200
        assert "Content-Length" not in response.headers
        assert "Transfer-Encoding" not in response.headers
        assert response.read() == fixture.CLOSE_DELIMITED_BODY

    try:
        with urlopen(base_url + "/oversize", timeout=2) as response:
            assert response.status == 200
            assert int(response.headers["Content-Length"]) == 65537
            response.read()
    except http.client.IncompleteRead as error:
        assert error.partial == b""
        assert error.expected == fixture.OVERSIZE_LENGTH
    else:
        raise AssertionError("oversize route must not send its declared body")

    try:
        with urlopen(base_url + "/truncated", timeout=2) as response:
            assert response.status == 200
            assert int(response.headers["Content-Length"]) == fixture.TRUNCATED_LENGTH
            response.read()
    except http.client.IncompleteRead as error:
        assert error.partial == fixture.TRUNCATED_BODY
    else:
        raise AssertionError("truncated route must end before its declared length")
finally:
    server.shutdown()
    server.server_close()
    thread.join(timeout=2)
    assert not thread.is_alive()

try:
    fixture.create_server("0.0.0.0", 18080)
except ValueError as error:
    assert "specific IPv4 interface" in str(error)
else:
    raise AssertionError("fixture must reject wildcard binding")

print("PASS: explicit bind, close-delimited oversize and truncated-body fixture")
