# iOS 26 on Onyx

This source drop records the Mu-Silicium → XNU path used by the bootable v577 Onyx build for the POCO F7 and Redmi Turbo 4 Pro. The Android v4 boot image contains an XNUP container with the EFI loader, XNU and a bootstrap ramdisk. The installed iOS volumes are on internal UFS. The small ramdisk is the bootstrap, not a copy of the installed system.

| Component | Source |
| --- | --- |
| XNU, Onyx GPU, display, touch, battery, UFS, APFS/HFS and platform services | [XNU patch](kernel/xnu-12377.121.6-onyx.patch) |
| Boot shim and EFI payload launch | [Mu-Silicium patch](uefi/mu-silicium-onyx.patch), [Mu Basecore patch](uefi/mu-basecore-onyx.patch) |
| XNU EFI application and image packaging | [Loader](uefi/loader), [build script](uefi/build-loader.sh), [repacker](uefi/repack.py), [v577 arguments](uefi/v577-bootargs.txt) |
| Bootstrap sources and system image tooling | [Runtime](runtime), [system image tooling](../tools/onyx-image), [GPU userspace](../gpu2) |
| New OpenDuet work | [Experimental patch](experimental/openduet-onyx.patch), [packer](experimental/build-onyx-openduet.py) |

## Local inputs and build

- Apply the XNU patch to Apple OSS XNU commit `ac9718fb1af618d5ce8678d0dc6e8a58f252216f` (12377.121.6). Use the iPhoneOS ARM64 BCM2837 development configuration, arm64e host support, and matching XNU dependencies, SDK, KDK and IIG tooling. This snapshot includes the generated GPU register tables. The `tools/generate-*.py` files are reference generators that expect the corresponding Qualcomm/ Mesa source and device-tree checkouts. The kernel include for generated touch firmware expects a sibling `onyx-ios26-dada-port/out` directory. Generate that include with `prepare-csot-firmware.py` from the verified local CSOT firmware described by the script.
- Apply the Mu-Silicium patch to [Project-Silicium/Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium) commit `42fe563791e51bf5500c2e470ed294ca0c94b97c` and the Basecore patch to its `3c9c7b2e211e62d2a954ad760a36fe05adc43aa3` dependency. Use its Onyx platform and the existing Onyx firmware build inputs. The v577 envelope uses XNUP at `0xA8000000` with a 64 MiB reservation.
- Set `IDENTITY_DT` to the extracted raw iOS device tree for the installed IPSW and run `onyx26/uefi/build-loader.sh` with LLVM clang and lld-link. This generates the identity header locally. Onyx GPU firmware can be checked against the [recorded hashes](gpu-firmware-hashes.json).
- For an existing Onyx installation, repackage its local Mu-Silicium v4 boot image using `onyx26/uefi/repack.py --baseline BASE.img --loader loader-onyx.efi --kernel XNU --ramdisk BOOTSTRAP.apfs --cmdline onyx26/uefi/v577-bootargs.txt --output ONYX.img`. The baseline supplies the existing Mu-Silicium envelope. The bootstrap and installed iOS volumes are local inputs.
- The public loader uses a zero placeholder for the installation-specific partition GUID and refuses Darwin data writes until a local identity is supplied. An operator who already has a verified installed layout can provide the original partition GUID as the `BLOCK_DARWIN_UNIQ` EFI GUID initializer in the file passed through `ONYX_LOCAL_GPT_HEADER`. The existing LUN, type, name, geometry and write-range checks still apply. These values are specific to the recorded layout and are not a generic installation script.

## Verification scope

The v577 Mu-Silicium image reached iOS on the developer's phone. The public source snapshot was exported later and contains additional brightness and ADSP work. It does not reproduce the tested binary byte for byte. Display brightness and charging remain unverified. The OpenDuet experiment targets upstream commit `7fc79679883c8fe4e4859470c2fc30398da30692`. Its installed-storage variant went black during boot and the public patch uses a placeholder partition identity.

Apple system files, the extracted device tree, Qualcomm and panel firmware, private captures, and flashable bundles containing those inputs are supplied separately by each builder. Original source notices and licenses are retained.

The [GPU source snapshots](gpu/) include the active local changes against Mesa `85fda3b36405bcaea8bffc64aa4f2651dc90770d`, metal2vulkan `720ef1ce9ae2a2068999a8675717418b9416283e`, and NativeMetal `c6d29caad6d880cc8204ebe3bc34d77479a3255d`. Apply each snapshot to its pinned checkout as a unit. It includes changes already present in the older GPU patch series.

See the [public contributor setup and original-machine recovery guide](RECOVERY.md).
