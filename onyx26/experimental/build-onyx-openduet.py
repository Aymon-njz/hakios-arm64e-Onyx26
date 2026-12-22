#!/usr/bin/env python3
"""Build the Onyx standalone OpenDuet boot image from captured hardware data."""
import argparse
import gzip
import hashlib
import struct
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "boot/opencore"))
from Library import OcBootImageLib as boot, OcDeviceTreeLib as dt
from Library import OcDuetLib as duet, OcProfileLib as profile, OcUsbLib as usb

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--dtb", type=Path, required=True)
parser.add_argument("--baseline", type=Path, required=True)
parser.add_argument("--loader", type=Path)
parser.add_argument("--verbose", action="store_true", help="show early XNU console messages")
parser.add_argument("--installed", action="store_true", help="reuse the baseline XNU payload and boot its installed system")
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()

# Verified against the Onyx recovery DT and v577's display log.
payload_base = 0xA8000000
framebuffer = (0xFC800000, 1280, 2772, 1280)
tree = dt.parse_dtb(args.dtb.read_bytes())
regions = profile.regs_by_path(tree)
if "qcom,tuna" not in tree.compatible():
    parser.error("expected the Qualcomm Tuna device tree captured from Onyx")
if reason := profile.payload_room(tree, regions, payload_base):
    parser.error(reason)

baseline = args.baseline.read_bytes()
version = boot.header_of(baseline)["version"]
if version != 4:
    parser.error("expected the v4 Onyx boot envelope")
controller = usb.driver(tree, regions, [])
if controller.get("controller") != "DWC3" or controller.get("base") != 0x0A600000:
    parser.error(f"unexpected Onyx USB controller: {controller}")
driver = usb.entry({key.capitalize(): controller[key]
                    for key in ("controller", "base", "steps", "iommu", "stream") if key in controller})
if not driver:
    parser.error("the USB description did not produce an OpenDuet driver entry")

args.output.parent.mkdir(parents=True, exist_ok=True)
flat = duet.build(args.output.parent / "OpenDuet")
if args.installed:
    import zlib

    decoder = zlib.decompressobj(31)
    original = decoder.decompress(boot.parts_of(baseline).kernel)
    if not decoder.eof:
        parser.error("baseline kernel gzip is incomplete")
    entries = None
    start = len(original)
    while (start := original.rfind(b"XNUP", 0, start)) >= 0:
        try:
            candidate = boot.payload_entries(original[start:])
        except boot.ImageError:
            continue
        if {name for name, _ in candidate} == {"loader.efi", "kernel", "ramdisk", "cmdline"}:
            entries = candidate
            break
    if entries is None:
        parser.error("baseline has no complete Onyx XNU payload")
    command = dict(entries)["cmdline"].rstrip(b"\0").decode().split()
    if not {"ufs=2", "ufs_write=1", "var_hfs=ufs_darwin_data"} <= set(command):
        parser.error("baseline is missing the installed storage boot arguments")
    command = [arg for arg in command if not arg.startswith("onyx_log_id=")]
    command.append("onyx_log_id=openduet-onyx-installed")
    if args.verbose:
        command = [arg for arg in command if arg != "-v" and not arg.startswith("console_quiet=")]
        command.extend(["-v", "console_quiet=0"])
    entries = [(name, value) for name, value in entries if name != "cmdline"]
    entries.append(("cmdline", " ".join(command).encode() + b"\0"))
    payload = boot.payload(entries)
    bringup_flag = 4  # DUET_ONYX_STORAGE, matched partition writes only.
else:
    if args.loader is None:
        parser.error("--loader is required for the standalone image")
    entries = [("loader.efi", args.loader.read_bytes()), ("usb-driver", driver), ("usb", b"1\0")]
    payload = boot.payload(entries)
    bringup_flag = 2  # DUET_BRINGUP, no UFS takeover.
duet.check_payload(payload)
configured = duet.configure(flat.read_bytes(), framebuffer, len(payload),
                            payload_base=payload_base, flags=bringup_flag)
kernel_blob = configured + payload
kernel_blob += bytes(-len(kernel_blob) % 16)
image = boot.android_image(gzip.compress(kernel_blob, 6, mtime=0), header_version=version,
                           os_version=struct.unpack_from("<I", baseline, 16)[0])

# Read the final artifact through the project's Android image and XNUP readers.
kernel = gzip.decompress(boot.parts_of(image).kernel)
config = duet.CONFIG.unpack_from(kernel, duet.CONFIG_AT)
assert boot.header_of(image)["version"] == version
assert kernel[56:60] == b"ARMd" and config[0] == b"ODCF"
assert config[2] == flat.stat().st_size and config[3] == payload_base
assert config[5:9] == framebuffer and config[11] == bringup_flag
assert boot.payload_entries(kernel[config[2]:]) == entries
args.output.write_bytes(image)
print(f"{args.output}: {len(image)} bytes, sha256 {hashlib.sha256(image).hexdigest()}")
print(f"USB: {controller['chip']}, {len(controller['steps'])} steps, complete GCC clock profile={controller['clocks']}")
