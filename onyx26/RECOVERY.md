# Rebuild and recover iOS 26 on Onyx

## Public contributor setup

The drivers, loader, GPU patches and system-image tools are available directly from GitHub.

```sh
git clone --branch onyx26-working-port https://github.com/Aymon-njz/hakios-arm64e-Onyx26.git
cd hakios-arm64e-Onyx26
```

1. Follow the [Onyx build notes](README.md) for the pinned XNU, Mu-Silicium and GPU revisions and their patches.
2. Obtain the iPhoneOS 26 SDK through Xcode, the matching XNU build dependencies and Kernel Debug Kit from Apple, and the matching iOS restore inputs. Extract the raw iOS device tree locally for the loader build.
3. Obtain the Onyx firmware from a matching stock package or your own device. Check the GPU files against the [firmware hashes](gpu-firmware-hashes.json) and generate the [CSOT touch header](prepare-csot-firmware.py).
4. Rebuild the iOS system volume using the [system-image tools](../tools/onyx-image/README.md). Use the loader build and repack instructions in the Onyx build notes to assemble the boot image against your local Mu-Silicium baseline. A storage-backed install needs its own verified partition layout and partition identity.
5. Keep your own stock boot and recovery images available before testing.

The public snapshot was exported after v577. It includes later brightness and charging work and cannot reproduce the tested binary byte for byte. A clean-machine reinstall from public sources and separately obtained inputs remains unverified.

## Original-machine recovery

The v577 recovery release is a separate backup of the exact tested image and the original machine's inputs. The public contributor setup above does not use that archive.

## Download the encrypted backup

The release assets are encrypted with age. Keep the recovery identity separately from GitHub, such as in your password manager or on a removable drive. On the original Mac it is at `~/Onyx26-Recovery/onyx26-recovery.agekey`.

After cloning the source branch, download and verify the assets from the [v577 recovery release](https://github.com/Aymon-njz/hakios-arm64e-Onyx26/releases/tag/onyx26-recovery-v577). Use a fresh download directory. The original paths in the archives are relative to the old project workspace.

```sh
gh release download onyx26-recovery-v577 -R Aymon-njz/hakios-arm64e-Onyx26
shasum -a 256 -c SHA256SUMS
mkdir -p restored
age -d -i /path/to/onyx26-recovery.agekey onyx26-v577-boot.tar.zst.age | zstd -dc | tar -xf - -C restored
cat onyx26-rebuild.tar.zst.age.* | age -d -i /path/to/onyx26-recovery.agekey | zstd -dc | tar -xf - -C restored
```

The boot archive restores the exact v577 boot image. The rebuild archive restores local toolchain inputs, firmware, the matching bootstrap sources and deployment utilities. The installed iOS system image and personal data are outside the backup scope. Rebuild the system from your own matching iOS restore inputs before a fresh install. The recovery archive has been prepared from the laptop's files. A clean-machine rebuild and fresh phone installation still need verification.
