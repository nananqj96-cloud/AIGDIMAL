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
    .set DELTA,    RELOC - 0x7C00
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
    mov si, 0x7C00
    mov di, RELOC
    mov cx, 256
    rep movsw
    ljmp 0, (.Lreloc + DELTA)

.Lreloc:
    mov ax, 0x0003
    int 0x10
    mov ah, 0x01
    mov cx, 0x2607
    int 0x10

    mov ax, VSEG
    mov es, ax

    mov si, offset (art + DELTA)
    xor bp, bp
.Lrow:
    mov ax, bp
    mov cl, 160
    mul cl
    mov di, ax
    add di, LOGO_COL * 2
    mov ax, bp
    mov cl, 4
    mul cl
    add ax, si
    mov bx, ax
    xor dx, dx
.Lcol:
    mov ax, dx
    mov cl, 3
    shr ax, cl
    push bx
    add bx, ax
    mov al, cs:[bx]
    pop bx
    mov cx, dx
    and cx, 7
    mov ah, 0x80
    shr ah, cl
    test al, ah
    jz .Lblank
    mov al, 0xDB
    mov ah, 0x09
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
    mov si, offset (msg_lost + DELTA)
    mov dx, 18
    mov bl, 0x4F
    call .Lprint
.Lloop:
    hlt
    jmp .Lloop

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

.p2align 1
art:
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
    .byte 16, 0
    .word 1
    .word 0x7C00, 0
stash_lba:
    .quad 1                          # patched by the exe to the LBA it used

msg_name: .asciz "arena.ai"
msg_body: .asciz "no boot sector here"
msg_foot: .asciz "made by ai for a video"
msg_lost: .asciz "cannot read lba 1"

    .org 440
    .space 70
    .org 510
    .word 0xAA55
