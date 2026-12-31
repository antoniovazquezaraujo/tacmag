#!/usr/bin/env python3
"""Cliente local de la pasarela USB-C TacMag. Requiere pyserial para CDC."""
import argparse
import binascii
import hashlib
from pathlib import Path
import secrets
import struct
import time

BEGIN, DATA, END, CANCEL, LIST, GET, ACTIVATE, RESULT = range(0x60, 0x68)
ERRORS = ("correcto", "petición inválida", "ocupado", "offset incorrecto",
          "hash incorrecto", "paquete o versión inválidos", "catálogo lleno",
          "error de flash", "no encontrado", "error Lua")


def u32(value):
    return struct.pack("<I", value)


def encode(kind, dst, seq, payload):
    if len(payload) > 48:
        raise ValueError("payload demasiado largo")
    raw = struct.pack("<BBIIHBB", 0, kind, 0, dst, seq, 1, len(payload)) + payload
    raw += struct.pack(">H", binascii.crc_hqx(raw, 0xffff))
    return b"".join(bytes([len(part)+1]) + part for part in raw.split(b"\0")) + b"\0"


def decode(wire):
    if not wire.endswith(b"\0") or len(wire) > 66:
        return None
    data = wire[:-1]
    chunks = []
    while data:
        size = data[0]
        if not size or size > len(data):
            return None
        chunks.append(data[1:size])
        data = data[size:]
    raw = b"\0".join(chunks)
    if len(raw) < 16 or raw[0] >> 4 or raw[13] != len(raw)-16:
        return None
    if binascii.crc_hqx(raw[:-2], 0xffff) != int.from_bytes(raw[-2:], "big"):
        return None
    return (*struct.unpack_from("<BIIH", raw, 1), raw[14:-2])


def package(path, version):
    code = path.read_bytes()
    if not 0 < len(code) <= 65536:
        raise ValueError("el programa debe ocupar entre 1 y 65536 bytes")
    manifest = (f"id={path.stem}\nversion={version}\napi=1\nentry=main.lua\n").encode()
    body = manifest + code
    header = (f"TACMAG-APP 1\nmanifest-length: {len(manifest)}\n"
              f"payload-length: {len(code)}\nsha256: {hashlib.sha256(body).hexdigest()}\n\n")
    return header.encode() + body


class Client:
    def __init__(self, port):
        self.port = port
        self.master = self.gateway = self.seq = 0
        self.exchange(1, b"")

    def exchange(self, kind, body, session=None):
        sid = session or u32(secrets.randbelow(0xffffffff)+1)
        for _ in range(4):
            self.seq = (self.seq+1) & 0xffff
            self.port.write(encode(kind, self.master, self.seq, b"" if kind == 1 else sid+body))
            deadline = time.monotonic()+3
            while time.monotonic() < deadline:
                reply = decode(self.port.read_until(b"\0", 66))
                if not reply:
                    continue
                op, src, dst, seq, data = reply
                if kind == 1:
                    if op == 1 and seq == self.seq and len(data) == 4:
                        self.gateway, self.master = src, int.from_bytes(data, "little")
                        if self.master:
                            return
                        time.sleep(0.5)
                        break
                    continue
                if (op, src, dst) != (RESULT, self.master, self.gateway):
                    continue
                if len(data) < 6 or data[:5] != sid+bytes([kind]):
                    continue
                if data[5]:
                    if kind == LIST and data[5] == 8:
                        return None
                    raise ValueError(ERRORS[data[5]] if data[5] < len(ERRORS) else data[5])
                if kind == DATA and data[6:] != u32(int.from_bytes(body[:4], "little")+len(body)-4):
                    continue  # confirmación tardía de otro fragmento
                return data[6:]
        raise TimeoutError("sin respuesta del coordinador")

    def install(self, data):
        sid = u32(secrets.randbelow(0xffffffff)+1)
        self.exchange(BEGIN, u32(len(data))+hashlib.sha256(data).digest(), sid)
        try:
            for pos in range(0, len(data), 40):
                self.exchange(DATA, u32(pos)+data[pos:pos+40], sid)
            self.exchange(END, b"", sid)
        except (KeyboardInterrupt, ValueError, TimeoutError):
            try:
                self.exchange(CANCEL, b"", sid)
            except (TimeoutError, ValueError):
                pass
            raise

    def catalog(self):
        for i in range(3):
            info = self.exchange(LIST, bytes([i]))
            if info is None:
                break
            active, size, a, b, c = struct.unpack_from("<BIHHH", info)
            yield i, info[11:].decode(), f"{a}.{b}.{c}", size, "*" if active else "-"

    def get(self, index):
        key = bytes([index])
        meta = self.exchange(GET, key+u32(0xffffffff))
        size = int.from_bytes(meta[:4], "little")
        if not 0 < size <= 66816 or len(meta) != 36:
            raise ValueError("metadatos incorrectos")
        result = bytearray()
        while len(result) < size:
            offset = u32(len(result))
            block = self.exchange(GET, key+offset)
            if block[:4] != offset or len(block) <= 4:
                raise ValueError("fragmento incorrecto")
            result.extend(block[4:])
        if len(result) != size or hashlib.sha256(result).digest() != meta[4:]:
            raise ValueError("descarga dañada")
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("puerto")
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("listar")
    put = commands.add_parser("instalar")
    put.add_argument("archivo", type=Path)
    put.add_argument("--version", default="1.0.0")
    commands.add_parser("activar").add_argument("id")
    get = commands.add_parser("recuperar")
    get.add_argument("indice", type=int, choices=range(3))
    get.add_argument("archivo", type=Path)
    args = parser.parse_args()
    import serial
    with serial.Serial(args.puerto, 115200, timeout=0.4, write_timeout=2) as port:
        client = Client(port)
        print(f"Pasarela {client.gateway:08x}, maestro {client.master:08x}")
        if args.action == "listar":
            for entry in client.catalog():
                print(*entry)
        elif args.action == "activar":
            client.exchange(ACTIVATE, args.id.encode())
        elif args.action == "instalar":
            path = args.archivo
            client.install(package(path, args.version) if path.suffix == ".lua" else path.read_bytes())
        else:
            data = client.get(args.indice)
            with args.archivo.open("xb") as output:
                output.write(data)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
