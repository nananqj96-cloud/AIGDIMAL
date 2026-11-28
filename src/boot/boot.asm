# src/boot/boot.asm -- the payload boot sector.
#
# 512 bytes, 16-bit real mode, ORG 0x7C00, assembled by src/boot/mkmbr.py with
# GNU as/ld (objcopy -O binary). NASM is not used because it is not installable
# offline here and not reachable from the build network; the encoding is the
# same. mkmbr.py asserts the result is exactly 512 bytes with 0x55AA at 510 and
# nothing but zeros at 440..509.
#
# The BIOS enters at 0:0x7C00. We relocate to 0:0x0600 first so the sector can
# load the stashed original MBR back over 0x7C00 and jump into it. Every data
# reference goes through (label - $$ + 0x0600) because the relocated image runs
# 0x7600 bytes below its link address.

    .code16
    .intel_syntax noprefix

    .set RELOC,   0x0600
    .set DELTA,   RELOC - 0x7C00
    .set VSEG,    0xB800
    .set STASH,   1                  # mkmbr.py stashes the original at LBA 1
    .set LOGO_ROW, 7
    .set LOGO_COL, 24                # (80 - 32) / 2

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
    mov si, 0x7C00
    mov di, RELOC
    mov cx, 256
    rep movsw
    ljmp 0, (.Lreloc + DELTA)

.Lreloc:
    mov ax, 0x0003                   # text mode 3
    int 0x10
    mov ah, 0x01                     # hide the cursor
    mov cx, 0x2607
    int 0x10

    mov ax, VSEG
    mov es, ax

    mov si, offset (art + DELTA)      # the pillar, 32x16 bitmap
    xor bp, bp
.Lrow:
    mov ax, bp
    mov cl, 160
    mul cl
    mov di, ax
    add di, LOGO_COL * 2
    mov ax, bp
    mov cl, 4                        # 4 bytes per 32 pixel row
    mul cl
    add ax, si
    mov bx, ax                       # bx = this row's four bytes
    xor dx, dx                       # dx = column 0..31
.Lcol:
    mov ax, dx
    mov cl, 3
    shr ax, cl                       # which byte
    push bx
    add bx, ax
    mov al, cs:[bx]
    pop bx
    mov cx, dx
    and cx, 7
    mov ah, 0x80
    shr ah, cl                       # mask for this column
    test al, ah
    jz .Lblank
    mov al, 0xDB                     # solid block
    mov ah, 0x09                     # bright blue pillar
    jmp .Lput
.Lblank:
    mov ax, 0x0720
.Lput:
    mov es:[di], ax
    add di, 2
    inc dx
    cmp dx, 32
    jb .Lcol
    inc bp
    cmp bp, 16
    jb .Lrow

    mov si, offset (msg_name + DELTA)
    mov dx, 13
    mov bl, 0x0F
    call .Lprint
    mov si, offset (msg_body + DELTA)
    mov dx, 15
    mov bl, 0x07
    call .Lprint
    mov si, offset (msg_foot + DELTA)
    mov dx, 20
    mov bl, 0x0C
    call .Lprint

    mov di, 3                        # ~3 s: three BIOS second ticks
.Lwait2:
    mov ah, 0x00
    int 0x1A                         # tick count in cx:dx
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
    mov si, offset (dap + DELTA)
    mov ah, 0x42                     # extended read: stash -> 0x7C00
    mov dl, 0x80
    int 0x13
    jc .Lchs
    ljmp 0, 0x7C00
.Lchs:
    mov ah, 0x02                     # CHS fallback: C0 H0 S2
    mov al, 1
    mov ch, 0
    mov cl, 2
    mov dh, 0
    mov dl, 0x80
    mov bx, 0x7C00
    int 0x13
    jc .Lhang
    ljmp 0, 0x7C00
.Ldead:
.Lhang:
    hlt
    jmp .Lhang

# si = string, dx = screen row, bl = attribute
.Lprint:
    pusha
    mov ax, VSEG
    mov es, ax
    mov ax, dx
    mov cl, 160
    mul cl
    add ax, LOGO_COL * 2 - 12
    mov di, ax
.Lpnext:
    mov al, cs:[si]
    inc si
    test al, al
    jz .Lpout
    mov ah, bl
    mov es:[di], ax
    add di, 2
    jmp .Lpnext
.Lpout:
    popa
    ret

# ---------------------------------------------------------------------------
#  data: everything below 440, addressed as offset + DELTA
# ---------------------------------------------------------------------------
.p2align 1
art:                                 # arena.ai pillar: cap, two legs, base
    .byte 0x00,0x3F,0xFF,0xFC
    .byte 0x01,0xFF,0xFF,0xFF
    .byte 0x03,0xFF,0xFF,0xFF
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x03,0xF0,0x0F,0xC0
    .byte 0x1F,0xFF,0xFF,0xF8
    .byte 0x1F,0xFF,0xFF,0xF8
    .byte 0x1F,0xFF,0xFF,0xF8

dap:
    .byte 16, 0                         # size, reserved
    .word 1                             # sectors
    .word 0x7C00, 0                     # buffer
    .quad STASH                         # lba

msg_name:   .asciz "arena.ai"
msg_body:   .asciz "no boot sector here"
msg_foot:   .asciz "made by ai for a video"

    .org 440
    .space 70                        # disk signature + partition table, zero
    .org 510
    .word 0xAA55
