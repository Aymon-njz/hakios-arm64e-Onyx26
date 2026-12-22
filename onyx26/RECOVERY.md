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
