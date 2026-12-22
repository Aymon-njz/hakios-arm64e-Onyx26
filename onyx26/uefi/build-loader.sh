#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${CLANG:=clang}" "${LLD_LINK:=lld-link}"
: "${IDENTITY_DT:?Set IDENTITY_DT to the extracted device tree from your own IPSW}"
mkdir -p out
python3 ../../base/xnuloader/mkidentity.py "$IDENTITY_DT" > out/identity.h
set --
if [ -n "${ONYX_LOCAL_GPT_HEADER:-}" ]; then
    set -- -include "$ONYX_LOCAL_GPT_HEADER"
fi
"$CLANG" --target=aarch64-unknown-windows -ffreestanding -fno-builtin \
    -fno-stack-protector -fshort-wchar -mgeneral-regs-only -O1 -Iout \
    -DPAYLOAD_BASE=0xA8000000ULL -DPAYLOAD_MAX_SIZE=0x04000000ULL \
    "$@" -c loader/loader.c -o out/loader.obj
"$LLD_LINK" /subsystem:efi_application /entry:efi_main /nodefaultlib \
    /base:0xA1000000 /out:out/loader-onyx.efi out/loader.obj
