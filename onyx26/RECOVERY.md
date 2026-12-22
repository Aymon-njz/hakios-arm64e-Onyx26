# Restore the Onyx project after deleting the build machine

The source branch is only one part of the backup. Keep a separate recoverable copy of the following inputs before removing the workspace.

| Input | What to retain |
| --- | --- |
| Phone-tested boot | The exact `onyx26-v577-brightness-boot-repair.img` and its SHA-256 manifest. It contains the matching Mu-Silicium envelope, EFI loader, kernel and bootstrap ramdisk. |
| Installed iOS system | The matching iOS 26 restore inputs, the built or repacked system volume, and any applied filesystem repairs. A fresh IPSW alone does not include the Onyx system adjustments. |
| Persistent storage | The Onyx partition layout and a private backup of the installed Darwin data volume if its current contents matter. The public loader intentionally has a placeholder for the installation-specific GPT identity. |
| Stock Onyx inputs | The board's stock firmware and device tree, and the stock recovery/boot image needed to return to recovery. Use the recorded GPU hashes and the CSOT firmware hash in the generator. |
| Build dependencies | The pinned XNU, Mu-Silicium and GPU source revisions, the matching SDK and KDK, XNU dependency outputs, and the IIG inputs used by the build. Preserve the local toolchain and dependency bundle if an exact rebuild is required. |

The sources here do not constitute a verified clean-machine reinstall. In particular, the v577 image cannot be reconstructed byte for byte from this later source snapshot, and the experimental OpenDuet image is not a replacement for that baseline. Keep proprietary firmware and Apple system images, partition identifiers, and personal data in a private backup.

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
