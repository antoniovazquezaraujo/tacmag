"""Prueba cliente Python ↔ codec C ↔ malla ↔ catálogo Lua."""
from pathlib import Path
import select
import subprocess
from tacmag_usb import Client, ACTIVATE, package

ROOT = Path(__file__).resolve().parents[1]


class Pipe:
    def __init__(self, process):
        self.process = process

    def write(self, data):
        self.process.stdin.write(data)
        self.process.stdin.flush()

    def read_until(self, delimiter, size):
        result = bytearray()
        while len(result) < size and select.select([self.process.stdout], [], [], 1)[0]:
            byte = self.process.stdout.read(1)
            assert byte
            result.extend(byte)
            if byte == delimiter:
                break
        return bytes(result)


def test_client():
    exe = ROOT / "firmware/host-lua/test_usb_mesh"
    with subprocess.Popen([exe, "--stdio"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          bufsize=0) as process:
        client = Client(Pipe(process))
        assert (client.gateway, client.master) == (3, 100)
        assert not list(client.catalog())
        data = package(ROOT / "simulator/lua/intellilamp.lua", "1.2.3")
        client.install(data)
        client.exchange(ACTIVATE, b"intellilamp")
        assert list(client.catalog()) == [(0, "intellilamp", "1.2.3", len(data), "*")]
        assert client.get(0) == data
        process.stdin.close()
        assert process.wait(timeout=2) == 0


if __name__ == "__main__":
    test_client()
    print("Cliente USB ↔ firmware C OK")
