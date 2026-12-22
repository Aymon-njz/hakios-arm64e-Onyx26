.text
.p2align 2
.globl _onyx_live_flock
_onyx_live_flock:
    mov x16, #131
    svc #0x80
    cneg x0, x0, cs
    ret
