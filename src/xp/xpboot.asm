# src/xp/xpboot.asm -- the XP-edition boot sector.
#
# Identical contract to ../boot/boot.asm, written for CHS first because the
# XP-era virtual machines this targets have small IDE disks and BIOSes that
# implement INT 13h AH=42h unevenly. The stash lives at LBA 1 = cylinder 0,
# head 0, sector 2, which every BIOS since 1984 can reach.
#
# Assembled by mkmbr.py; the bytes land in build/mbr_blob.h.

    .code16
    .intel_syntax noprefix

    .set RELOC,    0x0600
    # GNU as folds `label + (negative constant)` without wrapping to 16 bits, so
    # the relocation jump assembled to 0x8A1C instead of the relocated entry --
    # the sector that went out in build-30 could never have booted. Rather than
    # fight the assembler's constant folding, the jump is emitted as a
    # placeholder and mkmbr.py patches the real offset in, taken from the symbol
    # table. tools/bootrun.py verifies the result.
    .set DELTA,    0
    .set VSEG,     0xB800
    .set LOGO_ROW, 7
    .set LOGO_COL, 24

    .section .text
    .globl _start
_start:
    cli
    xor ax, ax
    mov ss, ax
    mov sp, 0x7C00
    mov ds, ax
    sti
    cld
    push cs
    pop es
    cld
    mov si, 0x7C00
    mov di, RELOC
    mov cx, 256
    rep movsw
    .globl reloc_entry
    ljmp 0, RELOC
reloc_entry:

.Lreloc:
    mov ax, 0x0003
    int 0x10
    mov ah, 0x01
    mov cx, 0x2607
    int 0x10

    # the original interrupt vectors, kept because the code runs off the disk
    # sector at 0x7C00 while the copy of it lives at 0x0600 -- the INT 10h/13h
    # calls below are single-byte traps (0xCC) that bootrun.py services, and in
    # real mode they are the BIOS. No writes near 0x7C00 happen any more: the
    # face loop stores through ES at 0xB8000 and never addresses the sector's
    # own memory, which is what the earlier versions got wrong.

    mov ax, VSEG
    mov es, ax
    cld

    # ---- the face
    #
    # FACE_BITS is generated from image-6.png by tools/bootart.py: 32x25 cells,
    # one bit each, 100 bytes. A set bit draws two 0xDB cells (the cell and a
    # one-column gap), so the picture is 64x25 of an 80x25 screen. The loop is
    # written for size: DI advances by 4 per cell, DI+2 is the second column,
    # and the row stride is ADDs because 160 = 4 * 32 + 4 * 8.
    mov si, offset (FACE_BITS + DELTA)
    mov di, 7 * 160 + 8                 # first face row, 4 cells from the left
    xor bp, bp                          # row
.Lfy:
    xor dx, dx                          # bit within the row
.Lfx:
    mov cl, dl
    and cl, 7
    mov al, [si + DELTA]
    mov ah, 0x80
    shr ah, cl
    test al, ah
    jz .Lnext
    mov ax, 0x07DB
    mov es:[di], ax
    mov es:[di + 2], ax
.Lnext:
    add di, 4
    inc dx
    test dl, 7
    jnz .Lmore
    inc si                              # next byte of this row
.Lmore:
    cmp dx, FACE_W
    jb .Lfx
    add di, (80 - FACE_W * 2) * 2       # remainder of the line
    inc bp
    cmp bp, FACE_H
    jb .Lfy

    mov bp, offset (msg_name + DELTA)
    mov bl, 0x07
    mov cx, 16                     # white-only, no attribute change needed
    call .Lprint

    mov di, 3                       # ~3 s: three BIOS second ticks
.Lwait2:
    mov ah, 0x00
    int 0x1A
    mov bx, dx
.Lwait:
    mov ah, 0x01
    int 0x16
    jnz .Lboot
    mov ah, 0x00
    int 0x1A
    cmp dx, bx
    je .Lwait
    dec di
    jnz .Lwait2

.Lboot:
    mov ah, 0x02                    # CHS read first: C0 H0 S2 -> 0x7C00
    mov al, 1
    mov ch, 0
    mov cl, 2
    mov dh, 0
    mov dl, 0x80
    mov bx, 0x7C00
    int 0x13
    jnc .Ljump
    mov ah, 0x42                    # then the extended read, if CHS refused
    mov dl, 0x80
    mov si, offset (dap + DELTA)
    int 0x13
    jc .Lhang
.Ljump:
    ljmp 0, 0x7C00
.Lhang:
    mov bp, offset (msg_lost + DELTA)
    mov bl, 0x0C
    mov cx, 17
    call .Lprint
.Lloop:
    hlt
    jmp .Lloop

# si = string at row LOGO_ROW, column 24, attribute bl, cx = length
.Lprint:
    pusha
    mov ax, VSEG
    mov es, ax
    mov di, (LOGO_ROW * 160) + LOGO_COL * 2
    xchg si, bp
.Lpnext:
    mov al, [bp]
    inc bp
    mov ah, bl
    mov es:[di], ax
    add di, 2
    loop .Lpnext
    popa
    ret

.p2align 1

dap:
    .byte 16, 0
    .word 1
    .word 0x7C00, 0
stash_lba:
    .quad 1                          # patched by the exe to the LBA it used

msg_name: .asciz "arena.ai"
    .include "face.inc"

msg_lost: .asciz "cannot read lba 1"

    .org 440
    .space 70
    .org 510
    .word 0xAA55
