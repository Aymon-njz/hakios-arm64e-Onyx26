#!/usr/bin/env python3
"""Repack the XNUP payload of a locally supplied Onyx v4 Mu-Silicium image."""
import argparse
import gzip
from pathlib import Path
import struct
import zlib



def split(image):
    if image[:8] != b"ANDROID!" or struct.unpack_from("<I", image, 40)[0] != 4:
        raise ValueError("expected an Android v4 boot image")
    size = struct.unpack_from("<I", image, 8)[0]
    decoder = zlib.decompressobj(31)
    raw = decoder.decompress(image[4096:4096 + size])
    if not decoder.eof:
        raise ValueError("incomplete boot kernel gzip")
    for pos in range(len(raw) - 8, -1, -1):
        if raw[pos:pos + 4] != b"XNUP":
            continue
        length = struct.unpack_from("<I", raw, pos + 4)[0]
        if pos + 8 + length != len(raw):
            continue
        at = pos + 8
        entries = {}
        while at + 24 <= len(raw):
            name, size, flags = struct.unpack_from("<16sII", raw, at)
            if not name.strip(b"\0"):
                if at + 24 == len(raw) and entries.keys() == {b"loader.efi", b"kernel", b"ramdisk", b"cmdline"}:
                    original_size = struct.unpack_from("<I", image, 8)[0]
                    return raw[:pos], entries, decoder.unused_data, image[4096 + ((original_size + 4095) & ~4095):]
                break
            name = name.rstrip(b"\0")
            at += 24
            if flags or name in entries or at + size > len(raw):
                break
            entries[name] = raw[at:at + size]
            at += (size + 15) & ~15
    raise ValueError("no complete Onyx XNUP payload")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline", "loader", "kernel", "ramdisk", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--cmdline", type=Path, required=True)
    args = parser.parse_args()
    original = args.baseline.read_bytes()
    prefix, old_entries, trailer, rest = split(original)
    data = {
        b"loader.efi": args.loader.read_bytes(),
        b"kernel": args.kernel.read_bytes(),
        b"ramdisk": args.ramdisk.read_bytes(),
        b"cmdline": args.cmdline.read_bytes().rstrip(b"\n\0") + b"\0",
    }
    body = b"".join(struct.pack("<16sII", name, len(data[name]), 0) +
                    data[name] + bytes(-len(data[name]) % 16) for name in old_entries) + bytes(24)
    payload = b"XNUP" + struct.pack("<I", len(body)) + body
    if len(payload) > 0x04000000:
        parser.error("payload exceeds the 64 MiB Onyx reservation")
    envelope = gzip.compress(prefix + payload, mtime=0) + trailer
    header = bytearray(original[:4096])
    struct.pack_into("<I", header, 8, len(envelope))
    result = bytes(header) + envelope + bytes(-len(envelope) % 4096) + rest
    if split(result) != (prefix, data, trailer, rest):
        raise RuntimeError("repacked image failed round-trip validation")
    with args.output.open("xb") as stream:
        stream.write(result)


if __name__ == "__main__":
    main()
