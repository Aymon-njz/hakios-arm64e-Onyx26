# Onyx iOS 26 system-image audit and repair

The Onyx image reached SpringBoard, but only Photos and Settings appeared.
The device log measured 256 executable app bundles, with only 23 accepted
registrations and 233 rejected. Those executables are present in the system
image: restoring icons alone does not establish that the apps can launch.
The recurring backboardd `push_surface` assertion is a separate unresolved
rendering problem. This patch does not claim GPU acceleration or fixed touch.

## Image integration corrections

* Determine the OS major version from the extracted SystemVersion.plist and
  pass it explicitly to `mkjobs.py`. A custom extraction-directory name must
  not silently select the iOS 16 service exclusions. In particular, iOS 26
  requires `dmd` to avoid the observed appprotectiond/ScreenTime lookup storm.
* Keep the selected launch jobs as real files on the system volume, as the
  donor iOS 26 recipe already requires. A versioned image contract lets early
  init keep that directory instead of covering it with the bootstrap copy.
  The marker and jobs must be on the same filesystem as the root; missing or
  invalid contracts retain the legacy path. No system-job trust is fabricated.
* A registration repair utility is optional (`ONYX_REGISTER_SYSTEM_APPS=1`).
  It runs as a mobile-session LaunchDaemon, loads CoreServices explicitly,
  and calls the native system-only rebuild with target uid 501. It does not
  run before launchd, cross System-to-User XPC session boundaries, scan root's default registry as proof of mobile's state,
  synthesize registration dictionaries, erase app data, or reset IconState.
* The plaintext APFS reader reports FileProtectionNone only when the volume
  explicitly has APFS_FS_UNENCRYPTED. It does not claim encrypted-file support.
  The follow-up kernel patch is applied by `kernel/apply.sh`.
* Correct the README's inherited Oryon/full-SMP claims. SM8735 is not the donor
  SoC; Dada GPU/clock/touch tables must not be enabled as Onyx support.

These are correctness fixes and integration repairs, **not proof that all
233 app failures are resolved**. Native rebuild results, installed versus
placeholder state, and actual app launches must be checked on the phone.

## Building

For a normal source build, use the project's private IPSW inputs and cross
SDK/toolchain, select `ARCH=arm64e`, `IOS_MAJOR=26`, `JOBS_IN_SYSTEM=1`, and
`SYSTEM=1`. Enable `ONYX_REGISTER_SYSTEM_APPS=1` only for the repair run.
Never commit the extracted Apple files, images, native binaries or logs.

For an existing locally generated HakiOS APFS image, `repack-system.py`
derives a replacement while preserving unchanged compressed streams. This
avoids holding an extra multi-gigabyte compression spool. It requires the
HakiOS `apfs.py`/`mkapfs.py` tools, including the small bounded-copy patch:

```sh
git -C /path/to/hakios apply /path/to/this-repo/tools/onyx-image/mkapfs-stream-copy.patch
python3 tools/onyx-image/repack-system.py \
  --apfs-tools /path/to/hakios/tools/apfs \
  --source /private/build/system.apfs \
  --jobs /private/build/corrected-LaunchDaemons \
  --contract /private/build/system-jobs-inline \
  --output /private/build/system-repaired.apfs
python3 tools/onyx-image/verify-repacked.py \
  --apfs-tools /path/to/hakios/tools/apfs \
  --source /private/build/system.apfs \
  --image /private/build/system-repaired.apfs
```

The contract file contains exactly `onyx-ios26-system-jobs-v1` followed by a
newline. The job set must include the required native installation/container
services, plus `com.apple.dmd`. If the registration utility is enabled, include
its plist and executable. A matching early-init/kernel boot image is required.
The tool refuses unsupported extra attributes/compression rather than silently
losing metadata. The reader is independent of the writer for verification.

## Validation performed

* Repack fixtures preserve plain, resource-compressed, inline-compressed and
  empty files plus symlinks; only the selected job directory is replaced.
* Service-policy fixtures keep `dmd` for iOS 26 with a custom source path,
  retain the iOS 16 policy, and exclude the hardware watchdog.
* The actual init-contract header rejects wrong, missing, overlong and
  cross-filesystem contracts.
* The actual APFS attribute block reports None only for an unencrypted volume.
* The local full image readback verifies **244,667 unchanged regular files**,
  **232,784 directories**, and **2,719 symlinks**, including hashes of stored
  compressed/plain payloads. Job changes are intentionally excluded.
* Kernel, early init and native registration utility compile locally. The
  known pre-existing missing-kext-export warnings remain.

Deployment must validate the previous system against a retained rollback
image and verify the complete written prefix. Do not repartition, format
userdata, overwrite the persistent data extent, or overwrite the saved journal.
The local Onyx installation has a 64 GiB HFS data extent beginning at 16 GiB;
those addresses are device-specific and are not a generic flashing recipe.


### Follow-up: measured session and capacity failures

The on-device native NSError established that the root/System-session client
cannot reach `com.apple.lsd.mapdb`: launchd explicitly refuses System-to-User
XPC initiation. The repair job now follows the native mobile service policy
(`UserName=mobile`, no System-only session limit), and the utility requires
uid501. This fixes the demonstrated client routing error; app acceptance and
launch behavior still need phone verification. It does not change launchd's
session checks or publish mobile services globally.

The data filesystem and Foundation both measured 68,719,476,736 bytes total
and 67,720,073,216 free. StorageUI separately obtains its total through the
MobileGestalt DiskUsage/TotalDiskCapacity path. `onyx_storage.m` provides a
narrow fallback when that native dictionary has no usable total (nonpositive
or below available data bytes). It derives total/system/data/available values
from the actual exposed mounts, preserves unrelated keys and valid native
answers, and rejects overflow/inconsistent filesystem values. No block-device
size, filesystem counter, or file attribution is fabricated. This reports the
exposed iOS volumes, not all Android/UFS partition capacity. Runtime validation
of the negative storage display remains required.
