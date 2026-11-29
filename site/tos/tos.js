// ============================================================================
//  foxxyOS in the browser -- the shell, the window manager, the editors.
//
//  This is not an emulator: there is no x86 here.  It is a re-creation of the
//  parts of TempleOS you actually see, with the same shape -- a 640x480
//  16-colour frame buffer, 8x8 text cells, tasks drawn as draggable bordered
//  windows, a HolyC prompt that evaluates, and the two foxxyOS editors.
//
//  The font below is TempleOS's own (Kernel/FontStd.HC), read out of the
//  TempleOS tree by tools/build_font.py.  The palette is foxxyOS's:
//  site/foxxy/index.html and foxxy/hc/FoxxyTheme.HC use the same numbers.
// ============================================================================
"use strict";

const FOXYFONT = [
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,
  0x00,0x00,0xff,0x00,0xff,0x00,0x00,0x00,
  0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,
  0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,
  0x00,0x00,0x00,0x00,0xf8,0x18,0x18,0x18,
  0x00,0x00,0xfc,0x0c,0xec,0x6c,0x6c,0x6c,
  0x00,0x00,0x00,0x00,0x1f,0x18,0x18,0x18,
  0x00,0x00,0x7f,0x60,0x6f,0x6c,0x6c,0x6c,
  0x18,0x18,0x18,0x18,0xf8,0x00,0x00,0x00,
  0x6c,0x6c,0xec,0x0c,0xfc,0x00,0x00,0x00,
  0x18,0x18,0x18,0x18,0x1f,0x00,0x00,0x00,
  0x6c,0x6c,0x6f,0x60,0x7f,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x18,0x3c,0x3c,0x18,0x18,0x00,0x18,0x00,
  0x36,0x36,0x36,0x00,0x00,0x00,0x00,0x00,
  0x6c,0x6c,0xfe,0x6c,0xfe,0x6c,0x6c,0x00,
  0x30,0xfc,0x16,0x7c,0xd0,0x7e,0x18,0x00,
  0x06,0x66,0x30,0x18,0x0c,0x66,0x60,0x00,
  0x1c,0x36,0x36,0x1c,0xb6,0x66,0xdc,0x00,
  0x18,0x18,0x18,0x00,0x00,0x00,0x00,0x00,
  0x30,0x18,0x0c,0x0c,0x0c,0x18,0x30,0x00,
  0x0c,0x18,0x30,0x30,0x30,0x18,0x0c,0x00,
  0x00,0x18,0x7e,0x3c,0x7e,0x18,0x00,0x00,
  0x00,0x18,0x18,0x7e,0x18,0x18,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x0c,
  0x00,0x00,0x00,0x7e,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00,
  0x00,0x60,0x30,0x18,0x0c,0x06,0x00,0x00,
  0x3c,0x66,0x76,0x7e,0x6e,0x66,0x3c,0x00,
  0x18,0x1c,0x18,0x18,0x18,0x18,0x7e,0x00,
  0x3c,0x66,0x60,0x30,0x18,0x0c,0x7e,0x00,
  0x3c,0x66,0x60,0x38,0x60,0x66,0x3c,0x00,
  0x30,0x38,0x3c,0x36,0x7e,0x30,0x30,0x00,
  0x7e,0x06,0x3e,0x60,0x60,0x66,0x3c,0x00,
  0x38,0x0c,0x06,0x3e,0x66,0x66,0x3c,0x00,
  0x7e,0x60,0x30,0x18,0x0c,0x0c,0x0c,0x00,
  0x3c,0x66,0x66,0x3c,0x66,0x66,0x3c,0x00,
  0x3c,0x66,0x66,0x7c,0x60,0x30,0x1c,0x00,
  0x00,0x00,0x18,0x18,0x00,0x18,0x18,0x00,
  0x00,0x00,0x18,0x18,0x00,0x18,0x18,0x0c,
  0x30,0x18,0x0c,0x06,0x0c,0x18,0x30,0x00,
  0x00,0x00,0x7e,0x00,0x7e,0x00,0x00,0x00,
  0x0c,0x18,0x30,0x60,0x30,0x18,0x0c,0x00,
  0x3c,0x66,0x30,0x18,0x18,0x00,0x18,0x00,
  0x3c,0x66,0x76,0x56,0x76,0x06,0x3c,0x00,
  0x3c,0x66,0x66,0x7e,0x66,0x66,0x66,0x00,
  0x3e,0x66,0x66,0x3e,0x66,0x66,0x3e,0x00,
  0x3c,0x66,0x06,0x06,0x06,0x66,0x3c,0x00,
  0x1e,0x36,0x66,0x66,0x66,0x36,0x1e,0x00,
  0x7e,0x06,0x06,0x3e,0x06,0x06,0x7e,0x00,
  0x7e,0x06,0x06,0x3e,0x06,0x06,0x06,0x00,
  0x3c,0x66,0x06,0x76,0x66,0x66,0x3c,0x00,
  0x66,0x66,0x66,0x7e,0x66,0x66,0x66,0x00,
  0x7e,0x18,0x18,0x18,0x18,0x18,0x7e,0x00,
  0x7c,0x30,0x30,0x30,0x30,0x36,0x1c,0x00,
  0x66,0x36,0x1e,0x0e,0x1e,0x36,0x66,0x00,
  0x06,0x06,0x06,0x06,0x06,0x06,0x7e,0x00,
  0xc6,0xee,0xfe,0xd6,0xd6,0xc6,0xc6,0x00,
  0x66,0x66,0x6e,0x7e,0x76,0x66,0x66,0x00,
  0x3c,0x66,0x66,0x66,0x66,0x66,0x3c,0x00,
  0x3e,0x66,0x66,0x3e,0x06,0x06,0x06,0x00,
  0x3c,0x66,0x66,0x66,0x56,0x36,0x6c,0x00,
  0x3e,0x66,0x66,0x3e,0x36,0x66,0x66,0x00,
  0x3c,0x66,0x06,0x3c,0x60,0x66,0x3c,0x00,
  0x7e,0x18,0x18,0x18,0x18,0x18,0x18,0x00,
  0x66,0x66,0x66,0x66,0x66,0x66,0x3c,0x00,
  0x66,0x66,0x66,0x66,0x66,0x3c,0x18,0x00,
  0xc6,0xc6,0xd6,0xd6,0xfe,0xee,0xc6,0x00,
  0x66,0x66,0x3c,0x18,0x3c,0x66,0x66,0x00,
  0x66,0x66,0x66,0x3c,0x18,0x18,0x18,0x00,
  0x7e,0x60,0x30,0x18,0x0c,0x06,0x7e,0x00,
  0x3e,0x06,0x06,0x06,0x06,0x06,0x3e,0x00,
  0x00,0x06,0x0c,0x18,0x30,0x60,0x00,0x00,
  0x7c,0x60,0x60,0x60,0x60,0x60,0x7c,0x00,
  0x3c,0x66,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0xff,0xff,
  0x0c,0x18,0x30,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x3c,0x60,0x7c,0x66,0x7c,0x00,
  0x06,0x06,0x3e,0x66,0x66,0x66,0x3e,0x00,
  0x00,0x00,0x3c,0x66,0x06,0x66,0x3c,0x00,
  0x60,0x60,0x7c,0x66,0x66,0x66,0x7c,0x00,
  0x00,0x00,0x3c,0x66,0x7e,0x06,0x3c,0x00,
  0x38,0x0c,0x0c,0x3e,0x0c,0x0c,0x0c,0x00,
  0x00,0x00,0x7c,0x66,0x66,0x7c,0x60,0x3c,
  0x06,0x06,0x3e,0x66,0x66,0x66,0x66,0x00,
  0x18,0x00,0x1c,0x18,0x18,0x18,0x3c,0x00,
  0x18,0x00,0x1c,0x18,0x18,0x18,0x18,0x0e,
  0x06,0x06,0x66,0x36,0x1e,0x36,0x66,0x00,
  0x1c,0x18,0x18,0x18,0x18,0x18,0x3c,0x00,
  0x00,0x00,0x6c,0xfe,0xd6,0xd6,0xc6,0x00,
  0x00,0x00,0x3e,0x66,0x66,0x66,0x66,0x00,
  0x00,0x00,0x3c,0x66,0x66,0x66,0x3c,0x00,
  0x00,0x00,0x3e,0x66,0x66,0x3e,0x06,0x06,
  0x00,0x00,0x7c,0x66,0x66,0x7c,0x60,0xe0,
  0x00,0x00,0x36,0x6e,0x06,0x06,0x06,0x00,
  0x00,0x00,0x7c,0x06,0x3c,0x60,0x3e,0x00,
  0x0c,0x0c,0x3e,0x0c,0x0c,0x0c,0x38,0x00,
  0x00,0x00,0x66,0x66,0x66,0x66,0x7c,0x00,
  0x00,0x00,0x66,0x66,0x66,0x3c,0x18,0x00,
  0x00,0x00,0xc6,0xd6,0xd6,0xfe,0x6c,0x00,
  0x00,0x00,0x66,0x3c,0x18,0x3c,0x66,0x00,
  0x00,0x00,0x66,0x66,0x66,0x7c,0x60,0x3c,
  0x00,0x00,0x7e,0x30,0x18,0x0c,0x7e,0x00,
  0x30,0x18,0x18,0x0e,0x18,0x18,0x30,0x00,
  0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00,
  0x0c,0x18,0x18,0x70,0x18,0x18,0x0c,0x00,
  0x8c,0xd6,0x62,0x00,0x00,0x00,0x00,0x00,
  0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
  0x1e,0x33,0x03,0x33,0x1e,0x18,0x30,0x1e,
  0x00,0x33,0x00,0x33,0x33,0x33,0x7e,0x00,
  0x38,0x00,0x1e,0x33,0x3f,0x03,0x1e,0x00,
  0x7e,0xc3,0x3c,0x60,0x7c,0x66,0xfc,0x00,
  0x33,0x00,0x1e,0x30,0x3e,0x33,0x7e,0x00,
  0x07,0x00,0x1e,0x30,0x3e,0x33,0x7e,0x00,
  0x0c,0x0c,0x1e,0x30,0x3e,0x33,0x7e,0x00,
  0x00,0x00,0x3e,0x03,0x03,0x3e,0x60,0x3c,
  0x7e,0xc3,0x3c,0x66,0x7e,0x06,0x3c,0x00,
  0x33,0x00,0x1e,0x33,0x3f,0x03,0x1e,0x00,
  0x07,0x00,0x1e,0x33,0x3f,0x03,0x1e,0x00,
  0x33,0x00,0x0e,0x0c,0x0c,0x0c,0x1e,0x00,
  0x3e,0x63,0x1c,0x18,0x18,0x18,0x3c,0x00,
  0x07,0x00,0x0e,0x0c,0x0c,0x0c,0x1e,0x00,
  0x33,0x0c,0x1e,0x33,0x33,0x3f,0x33,0x00,
  0x0c,0x0c,0x00,0x1e,0x33,0x3f,0x33,0x00,
  0x38,0x00,0x3f,0x06,0x1e,0x06,0x3f,0x00,
  0x00,0x00,0xfe,0x30,0xfe,0x33,0xfe,0x00,
  0x7c,0x36,0x33,0x7f,0x33,0x33,0x73,0x00,
  0x1e,0x33,0x00,0x1e,0x33,0x33,0x1e,0x00,
  0x00,0x33,0x00,0x1e,0x33,0x33,0x1e,0x00,
  0x00,0x07,0x00,0x1e,0x33,0x33,0x1e,0x00,
  0x1e,0x33,0x00,0x33,0x33,0x33,0x7e,0x00,
  0x00,0x07,0x00,0x33,0x33,0x33,0x7e,0x00,
  0x00,0x33,0x00,0x33,0x33,0x3f,0x30,0x1f,
  0x63,0x1c,0x3e,0x63,0x63,0x3e,0x1c,0x00,
  0x33,0x00,0x33,0x33,0x33,0x33,0x1e,0x00,
  0x18,0x18,0x7e,0x03,0x03,0x7e,0x18,0x18,
  0x1c,0x36,0x26,0x0f,0x06,0x67,0x3f,0x00,
  0x33,0x33,0x1e,0x3f,0x0c,0x3f,0x0c,0x00,
  0x0f,0x1b,0x1b,0x2f,0x33,0x7b,0x33,0x70,
  0x70,0xd8,0x18,0x7e,0x18,0x18,0x1b,0x0e,
  0x38,0x00,0x1e,0x30,0x3e,0x33,0x7e,0x00,
  0x1c,0x00,0x0e,0x0c,0x0c,0x0c,0x1e,0x00,
  0x00,0x38,0x00,0x1e,0x33,0x33,0x1e,0x00,
  0x00,0x38,0x00,0x33,0x33,0x33,0x7e,0x00,
  0x00,0x1f,0x00,0x1f,0x33,0x33,0x33,0x00,
  0x3f,0x00,0x33,0x37,0x3f,0x3b,0x33,0x00,
  0x3c,0x36,0x36,0x7c,0x00,0x7e,0x00,0x00,
  0x3c,0x66,0x66,0x3c,0x00,0x7e,0x00,0x00,
  0x0c,0x00,0x0c,0x06,0x03,0x33,0x1e,0x00,
  0x00,0x00,0x00,0x3f,0x03,0x03,0x00,0x00,
  0x00,0x00,0x00,0x3f,0x30,0x30,0x00,0x00,
  0x63,0x33,0x1b,0x7c,0xc6,0x73,0x19,0xf8,
  0x63,0x33,0x1b,0xcf,0xe6,0xf3,0xf9,0xc0,
  0x00,0x18,0x00,0x18,0x18,0x3c,0x3c,0x18,
  0x00,0xcc,0x66,0x33,0x66,0xcc,0x00,0x00,
  0x00,0x33,0x66,0xcc,0x66,0x33,0x00,0x00,
  0x44,0x11,0x44,0x11,0x44,0x11,0x44,0x11,
  0xaa,0x55,0xaa,0x55,0xaa,0x55,0xaa,0x55,
  0xbb,0xee,0xbb,0xee,0xbb,0xee,0xbb,0xee,
  0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,
  0x18,0x18,0x18,0x18,0x1f,0x18,0x18,0x18,
  0x18,0x18,0x1f,0x18,0x1f,0x18,0x18,0x18,
  0x6c,0x6c,0x6c,0x6c,0x6f,0x6c,0x6c,0x6c,
  0x00,0x00,0x00,0x00,0x7f,0x6c,0x6c,0x6c,
  0x00,0x00,0x1f,0x18,0x1f,0x18,0x18,0x18,
  0x6c,0x6c,0x6f,0x60,0x6f,0x6c,0x6c,0x6c,
  0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,0x6c,
  0x00,0x00,0x7f,0x60,0x6f,0x6c,0x6c,0x6c,
  0x6c,0x6c,0x6f,0x60,0x7f,0x00,0x00,0x00,
  0x6c,0x6c,0x6c,0x6c,0x7f,0x00,0x00,0x00,
  0x18,0x18,0x1f,0x18,0x1f,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x1f,0x18,0x18,0x18,
  0x18,0x18,0x18,0x18,0xf8,0x00,0x00,0x00,
  0x18,0x18,0x18,0x18,0xff,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0xff,0x18,0x18,0x18,
  0x18,0x18,0x18,0x18,0xf8,0x18,0x18,0x18,
  0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,
  0x18,0x18,0x18,0x18,0xff,0x18,0x18,0x18,
  0x18,0x18,0xf8,0x18,0xf8,0x18,0x18,0x18,
  0x6c,0x6c,0x6c,0x6c,0xec,0x6c,0x6c,0x6c,
  0x6c,0x6c,0xec,0x0c,0xfc,0x00,0x00,0x00,
  0x00,0x00,0xfc,0x0c,0xec,0x6c,0x6c,0x6c,
  0x6c,0x6c,0xef,0x00,0xff,0x00,0x00,0x00,
  0x00,0x00,0xff,0x00,0xef,0x6c,0x6c,0x6c,
  0x6c,0x6c,0xec,0x0c,0xec,0x6c,0x6c,0x6c,
  0x00,0x00,0xff,0x00,0xff,0x00,0x00,0x00,
  0x6c,0x6c,0xef,0x00,0xef,0x6c,0x6c,0x6c,
  0x18,0x18,0xff,0x00,0xff,0x00,0x00,0x00,
  0x6c,0x6c,0x6c,0x6c,0xff,0x00,0x00,0x00,
  0x00,0x00,0xff,0x00,0xff,0x18,0x18,0x18,
  0x00,0x00,0x00,0x00,0xff,0x6c,0x6c,0x6c,
  0x6c,0x6c,0x6c,0x6c,0xfc,0x00,0x00,0x00,
  0x18,0x18,0xf8,0x18,0xf8,0x00,0x00,0x00,
  0x00,0x00,0xf8,0x18,0xf8,0x18,0x18,0x18,
  0x00,0x00,0x00,0x00,0xfc,0x6c,0x6c,0x6c,
  0x6c,0x6c,0x6c,0x6c,0xef,0x6c,0x6c,0x6c,
  0x18,0x18,0xff,0x00,0xff,0x18,0x18,0x18,
  0x18,0x18,0x18,0x18,0x1f,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0xf8,0x18,0x18,0x18,
  0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
  0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,
  0x0f,0x0f,0x0f,0x0f,0x0f,0x0f,0x0f,0x0f,
  0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
  0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,
  0x00,0x00,0x6e,0x3b,0x13,0x3b,0x6e,0x00,
  0x00,0x1e,0x33,0x1f,0x33,0x1f,0x03,0x03,
  0x00,0x7f,0x63,0x03,0x03,0x03,0x03,0x00,
  0x00,0x7f,0x36,0x36,0x36,0x36,0x36,0x00,
  0x7f,0x66,0x0c,0x18,0x0c,0x66,0x7f,0x00,
  0x00,0x00,0x7e,0x33,0x33,0x33,0x1e,0x00,
  0x00,0x66,0x66,0x66,0x66,0x3e,0x06,0x03,
  0x00,0x6e,0x3b,0x18,0x18,0x18,0x18,0x00,
  0x3f,0x0c,0x1e,0x33,0x33,0x1e,0x0c,0x3f,
  0x1c,0x36,0x63,0x7f,0x63,0x36,0x1c,0x00,
  0x1c,0x36,0x63,0x63,0x36,0x36,0x77,0x00,
  0x38,0x0c,0x18,0x3e,0x33,0x33,0x1e,0x00,
  0x00,0x00,0x7e,0xdb,0xdb,0x7e,0x00,0x00,
  0x60,0x30,0x7e,0xdb,0xdb,0x7e,0x06,0x03,
  0x3c,0x06,0x03,0x3f,0x03,0x06,0x3c,0x00,
  0x1e,0x33,0x33,0x33,0x33,0x33,0x33,0x00,
  0x00,0x3f,0x00,0x3f,0x00,0x3f,0x00,0x00,
  0x0c,0x0c,0x3f,0x0c,0x0c,0x00,0x3f,0x00,
  0x06,0x0c,0x18,0x0c,0x06,0x00,0x3f,0x00,
  0x18,0x0c,0x06,0x0c,0x18,0x00,0x3f,0x00,
  0x70,0xd8,0xd8,0x18,0x18,0x18,0x18,0x18,
  0x18,0x18,0x18,0x18,0x18,0x1b,0x1b,0x0e,
  0x0c,0x0c,0x00,0x3f,0x00,0x0c,0x0c,0x00,
  0x00,0x4e,0x39,0x00,0x4e,0x39,0x00,0x00,
  0x1c,0x36,0x36,0x1c,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x18,0x00,0x00,0x00,
  0xf0,0x30,0x30,0x30,0x37,0x36,0x3c,0x38,
  0x1e,0x36,0x36,0x36,0x36,0x00,0x00,0x00,
  0x1e,0x30,0x1c,0x06,0x3e,0x00,0x00,0x00,
  0x00,0x00,0x3c,0x3c,0x3c,0x3c,0x00,0x00,
  0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
];

// ---------------------------------------------------------------- palette --
// Numeric order is TempleOS's: 0 black, 1 blue, 2 green, 3 cyan, 4 red,
// 5 purple, 6 brown, 7 lt gray, 8 dk gray, 9 lt blue, 10 lt green, 11 lt cyan,
// 12 lt red, 13 lt purple, 14 yellow, 15 white.
// The sixteen colours, in TempleOS's index order, come from
// foxxy/hc/FoxxyTheme.HC at build time (tools/build_tos.py) -- there is no
// second copy of the palette to drift.
const DARK = [
  // from foxxy/hc/FoxxyTheme.HC, in TempleOS's index order
  "#14161A", "#2A3A4A", "#9BD37F", "#63D8E8",   // BLACK, BLUE, GREEN, CYAN
  "#E86A5C", "#2A1A3A", "#C07020", "#8A919C",   // RED, PURPLE, BROWN, LTGRAY
  "#272B33", "#0B0D10", "#101216", "#33383F",   // DKGRAY, LTBLUE, LTGREEN, LTCYAN
  "#FF6A5A", "#4A2A5E", "#FF9E3D", "#E6E9EF",   // LTRED, LTPURPLE, YELLOW, WHITE
];
// The stock TempleOS palette, for the F12 toggle, so the difference is the
// point rather than a claim.
const STOCK = [
  "#000000", "#0000AA", "#00AA00", "#00AAAA", "#AA0000", "#AA00AA", "#AA5500", "#AAAAAA",
  "#555555", "#5555FF", "#55FF55", "#55FFFF", "#FF5555", "#FF55FF", "#FFFF55", "#FFFFFF",
];
let PALETTE = DARK.slice();

const BLACK = 0, BLUE = 1, GREEN = 2, CYAN = 3, RED = 4, PURPLE = 5, BROWN = 6,
  LTGRAY = 7, DKGRAY = 8, LTBLUE = 9, LTGREEN = 10, LTCYAN = 11, LTRED = 12,
  LTPURPLE = 13, YELLOW = 14, WHITE = 15;

// foxxyOS does not keep TempleOS's bright text slots bright: LTGREEN, LTCYAN
// and DKGRAY are surfaces there (desktop gradient, borders, raised panels).
// Text may only use these indices, which stay legible against both the
// window body and the desktop in the dark edition -- and are the classic
// bright colours under the stock palette.
// Measured, not guessed: the lightest surface is BLUE (#2A3A4A) and the
// tightest pair is WHITE on RED (2.6:1, fine for a box, not for a line of
// text).  These eight clear 4.5:1 on every surface the machine actually
// paints text on -- window body, desktop, selection, and raised panel.
// Where a colour may be used as text.  Two of the palette's sixteen are only
// readable on the darkest surfaces, so they are limited rather than banned.
const TEXT_ON_DARK = [WHITE, GREEN, CYAN, YELLOW];       // legible anywhere
const MUTED_ON_DARK = [BROWN];                          // body & desktop only
const DANGER_ON_DARK = [LTRED];                         // body & desktop only
// And these are surfaces in the dark edition, so they are never text.
const SURFACE_ONLY = [BLACK, BLUE, PURPLE, DKGRAY, LTBLUE, LTGREEN, LTCYAN,
                      LTGRAY, LTPURPLE];
// drawChar counts any text drawn in a surface colour, so a mistake is caught
// wherever it is made rather than where a test happens to look.
let TEXT_VIOLATIONS = [];


const SCRW = 640, SCRH = 480, CW = 8, CH = 8;
const COLS = SCRW / CW, ROWS = SCRH / CH;

// ---------------------------------------------------------------- surface --
let canvas = null, ctx = null, img = null, buf = null;

function initCanvas(c) {
  canvas = c;
  ctx = canvas.getContext("2d", { alpha: false });
  ctx.imageSmoothingEnabled = false;
  img = ctx.createImageData(SCRW, SCRH);
  buf = new Uint32Array(img.data.buffer);
}

function pack(hex) {
  const r = parseInt(hex.slice(1, 3), 16);
  const g = parseInt(hex.slice(3, 5), 16);
  const b = parseInt(hex.slice(5, 7), 16);
  return (255 << 24) | (b << 16) | (g << 8) | r;   // little-endian ABGR
}

let PACK = DARK.map(pack);

function setPalette(p) {
  PALETTE = p.slice();
  PACK = p.map(pack);
  repaintAll();
}

function pset(x, y, col) {
  if (x < 0 || y < 0 || x >= SCRW || y >= SCRH) return;
  buf[y * SCRW + x] = PACK[col];
}

function fillRect(x, y, w, h, col) {
  const c = PACK[col];
  const x0 = Math.max(0, x), y0 = Math.max(0, y);
  const x1 = Math.min(SCRW, x + w), y1 = Math.min(SCRH, y + h);
  for (let j = y0; j < y1; j++) {
    const row = j * SCRW;
    for (let i = x0; i < x1; i++) buf[row + i] = c;
  }
}

function rect(x, y, w, h, col) {
  fillRect(x, y, w, 1, col); fillRect(x, y + h - 1, w, 1, col);
  fillRect(x, y, 1, h, col); fillRect(x + w - 1, y, 1, h, col);
}

// ---------------------------------------------------------------- text -----
// A cell is 8x8 with the glyph's 8 rows in the top 7 -- TempleOS's font leaves
// the last row blank, which is what gives its text its density.
function drawChar(cx, cy, ch, fg, bg) {
  if (deskMode === "foxxy" && SURFACE_ONLY.indexOf(fg) >= 0 &&
      ch !== 0x20 && TEXT_VIOLATIONS.indexOf(fg) < 0) {
    TEXT_VIOLATIONS.push(fg);
  }
  const g = (ch & 0xFF) * 8;
  for (let row = 0; row < 8; row++) {
    const bits = FOXYFONT[g + row];
    const y = cy + row;
    if (y < 0 || y >= SCRH) continue;
    const base = y * SCRW;
    if (bg >= 0) {
      const c = PACK[bg];
      const x0 = cx < 0 ? 0 : cx, x1 = Math.min(SCRW, cx + 8);
      for (let x = x0; x < x1; x++) buf[base + x] = c;
    }
    if (bits) {
      const c = PACK[fg];
      for (let b = 0; b < 8; b++) {
        if (bits & (1 << b)) {
          const x = cx + b;
          if (x >= 0 && x < SCRW) buf[base + x] = c;
        }
      }
    }
  }
}

function drawText(cx, cy, s, fg, bg) {
  for (let i = 0; i < s.length; i++) drawChar(cx + i * CW, cy, s.charCodeAt(i), fg, bg);
}

// ---------------------------------------------------------------- tasks ----
// A task is a window: a border, a title bar, a body of text cells, a cursor,
// an input handler.  TempleOS's windows are terminals by default and so are
// these -- press F5 in an editor and a new one appears, exactly as Spawn works.
let tasks = [], focus = null, nextId = 1;
let dragging = null, dragOff = [0, 0];

class Task {
  constructor(o) {
    this.id = nextId++;
    this.name = o.name || "TASK";
    this.x = o.x; this.y = o.y; this.w = o.w || 400; this.h = o.h || 200;
    this.fg = o.fg ?? WHITE; this.bg = o.bg ?? BLACK;
    this.border = o.border ?? LTGRAY;
    this.titleBg = o.titleBg ?? LTBLUE; this.titleFg = o.titleFg ?? WHITE;
    this.lines = [];
    this.cx = 1; this.cy = 1;              // cursor, in cells, inside the frame
    this.onKey = o.onKey || null;
    this.onDraw = o.onDraw || null;
    this.onClick = o.onClick || null;
    this.closable = o.closable !== false;
    this.kind = o.kind || "term";
    this.cols = Math.floor((this.w - 4) / CW);
    this.rows = Math.floor((this.h - 3) / CH);
    this.scroll = 0;
  }
  // --- text model: an array of lines, each an array of {ch, fg, bg} ---
  write(s, fg = this.fg, bg = -1) {
    if (!this.lines.length) this.lines.push([]);
    for (const ch of s) {
      if (ch === "\n") { this.lines.push([]); continue; }
      const line = this.lines[this.lines.length - 1];
      if (line.length >= this.cols - 2) { this.lines.push([]); }
      this.lines[this.lines.length - 1].push({ ch, fg, bg });
    }
    this.toBottom();
  }
  toBottom() { this.scroll = Math.max(0, this.lines.length - (this.rows - 2)); }
  clear() { this.lines = [[]]; this.scroll = 0; this.cx = 1; this.cy = 1; }
  draw() {
    // body
    fillRect(this.x + 1, this.y + 1, this.w - 2, this.h - 2, this.bg);
    // title row
    fillRect(this.x + 1, this.y + 1, this.w - 2, CH, this.titleBg);
    const t = " " + this.name.toUpperCase() + " ";
    drawText(this.x + 3, this.y + 1, t, this.titleFg, this.titleBg);
    // close box
    if (this.closable) {
      const bx = this.x + this.w - 3 - CW;
      fillRect(bx, this.y + 2, CW, CH - 2, this.titleBg);
      drawText(bx, this.y + 1, "\xD7", LTRED, this.titleBg);
    }
    // border, with the double line TempleOS uses for the focused window
    rect(this.x, this.y, this.w, this.h, focus === this ? WHITE : this.border);
    rect(this.x + 1, this.y + 1, this.w - 2, this.h - 2, this.border);
    if (this.onDraw) { this.onDraw(this); return; }
    // text
    const top = this.y + 1 + CH + 1;
    const left = this.x + 2;
    for (let r = 0; r < this.rows - 1; r++) {
      const line = this.lines[this.scroll + r];
      if (!line) continue;
      for (let c = 0; c < Math.min(line.length, this.cols); c++) {
        const cell = line[c];
        drawChar(left + c * CW, top + r * CH, cell.ch.charCodeAt(0), cell.fg,
                 cell.bg >= 0 ? cell.bg : this.bg);
      }
    }
    // cursor
    if (focus === this && (this.kind === "term" || this.kind === "editor")) {
      const blinkOn = (Math.floor(performance.now() / 480) & 1) === 0;
      const line = this.lines[this.lines.length - 1] || [];
      const cyCell = this.cy - 1;
      const cxCell = Math.min(line.length, this.cols - 2) + 1;
      if (cyCell < this.rows - 1) {
        const px = left + cxCell * CW, py = top + cyCell * CH;
        if (blinkOn) fillRect(px, py + 7, CW - 1, 1, GREEN);
      }
    }
  }
  hit(mx, my) {
    return mx >= this.x && my >= this.y && mx < this.x + this.w && my < this.y + this.h;
  }
  inTitle(mx, my) {
    return mx >= this.x && my < this.y + 1 + CH + 1 && my >= this.y && mx < this.x + this.w;
  }
  inClose(mx, my) {
    const bx = this.x + this.w - 3 - CW;
    return mx >= bx && mx < bx + CW && my >= this.y + 1 && my < this.y + 1 + CH;
  }
}

// A window may not be born partly off the screen.  This was a real bug: the
// pfox editor started at y=322 with h=190 on a 480-line screen, so its bottom
// 32 rows were simply not there.
function clampToScreen(t) {
  const taskbar = CH + 4;
  t.w = Math.min(t.w, SCRW - 8);
  t.h = Math.min(t.h, SCRH - taskbar - 16);
  t.x = Math.max(2, Math.min(t.x, SCRW - t.w - 2));
  t.y = Math.max(CH + 7, Math.min(t.y, SCRH - taskbar - t.h - 2));
  return t;
}

function spawn(o) {
  const t = clampToScreen(new Task(o));
  tasks.push(t);
  focus = t;
  return t;
}

function kill(t) {
  tasks = tasks.filter(x => x !== t);
  if (focus === t) focus = tasks.length ? tasks[tasks.length - 1] : null;
  repaintAll();
}

function raise(t) {
  tasks = tasks.filter(x => x !== t);
  tasks.push(t);
  focus = t;
}

// ---------------------------------------------------------------- shell ----
// The HolyC prompt types: "U0 Main(){...}" is not compiled here, but the
// expressions you would actually try at a prompt are evaluated for real.
let shell = null;
const shellHistory = [];
let histIdx = -1;

function bootShell() {
  // Below the menu bar, so the dark desktop is not entirely hidden by the
  // one window that boots with the machine.
  shell = spawn({
    name: "TempleOS", x: 4, y: 14, w: 632, h: 286, fg: WHITE, bg: BLACK,
    border: LTGRAY, titleBg: LTBLUE, titleFg: WHITE, kind: "term",
  });
  shell.onKey = shellKey;
  banner(shell);
  return shell;
}

function banner(t) {
  const now = new Date();
  const pad = n => String(n).padStart(2, "0");
  // The date is already in the menu bar; this line is the machine talking
  // about itself, so it is a text colour, not a surface one.
  t.write("foxxyOS 05.03, dark edition -- TempleOS 05.03 underneath.\n", CYAN, -1);
  t.write("        TempleOS 05.03\n", WHITE, -1);
  t.write("        Public Domain Operating System\n", WHITE, -1);
  t.write("  Help & Index, Quick Start, Cmd line\n", WHITE, -1);
  t.write("\n", WHITE, -1);
  t.write("foxxyOS in a browser: not an emulator, the visible parts of the\n", CYAN, -1);
  t.write("machine, re-created.  F12 toggles the dark palette.  Try:\n", CYAN, -1);
  t.write("  Dir;  Type \"Once\";  Doc(\"Once\");  2+2;  FoxxyAbout;\n", YELLOW, -1);
  t.write("\n", WHITE, -1);
}

// The prompt is the cursor, as on TempleOS's command line -- not a command.
const PROMPT = ">";

// A directory listing has to show a date; use today's, formatted the way
// TempleOS prints one (MM/DD/YYYY), rather than a constant that would rot.
function todayStamp() {
  const d = new Date();
  const pad = n => String(n).padStart(2, "0");
  return pad(d.getMonth() + 1) + "/" + pad(d.getDate()) + "/" + d.getFullYear();
}

// A tiny evaluator for the things worth trying at a HolyC prompt.  Anything it
// cannot do says so; it does not pretend to be a compiler.
function evaluate(src) {
  const s = src.trim().replace(/;$/, "");
  const low = s.toLowerCase();
  if (!s) return "";
  if (s === "2+2" || /^[-+*/() 0-9.x]+$/.test(s)) {
    try { return String(Function("return (" + s + ")")()); } catch (e) { return "?"; }
  }
  if (low === "dir" || low === "ls") {
    const d = todayStamp();
    // Name, size and date in TempleOS's own order, columns computed so they
    // line up however long the names are.
    const rows = [
      ["FOXXYMAIN.HC", 1766], ["FOXXYTHEME.HC", 3012], ["FOXXYDESK.HC", 6440],
      ["FOXXYEDITORS.HC", 14988], ["FOXXYPFOX.HC", 19481],
      ["FOXXYTUTORIALS.HC", 19168], ["STARTOS.HC", 1223],
    ];
    const wName = Math.max(...rows.map(r => r[0].length)) + 2;
    let out = "Directory of ::/\n";
    for (const [name, size] of rows)
      out += "  " + name.padEnd(wName) + String(size).padStart(7) + "  " + d + "\n";
    out += "  Doc/  Home/  Kernel/  Compiler/  Demo/  Misc/\n" +
           "  " + rows.length + " files, 6 dirs";
    return out;
  }
  if (low.startsWith("type ")) {
    const what = s.slice(5).trim().replace(/^"|"$/g, "").toLowerCase();
    const f = FILES[what];
    if (f) return "===== " + what.toUpperCase() + "\n" + f;
    return "\"" + what + "\" not found.  Try: Once, Credits, Palette.";
  }
  if (low.startsWith("doc(") || low.startsWith("doc (")) {
    const m = s.match(/"([^"]*)"/);
    const what = m ? m[1].toLowerCase() : "";
    const d = DOCS[what];
    return d ? d : "No doc \"" + what + "\".  Try Doc(\"Once\"), Doc(\"Palette\").";
  }
  if (low === "foxxyabout") return aboutText();
  if (low === "foxxyboot") { FoxxyBoot(); return "foxxyOS: the dark desktop."; }
  if (low === "templedesk") { TempleDesk(); return "the stock TempleOS desktop."; }
  if (low === "foxxytoggle" || low === "f12") { FoxxyToggle(); return "switched."; }
  if (low === "help" || low === "?") return helpText();
  if (low === "cls" || low === "clear") { clearAll(); return ""; }
  return "\"" + s + "\": no such command here.  This prompt evaluates\n" +
         "expressions and a few commands -- Dir, Type, Doc, FoxxyAbout,\n" +
         "PfoxEd, HolyCEd -- and it is not a compiler: nothing you type is\n" +
         "built, so an unknown name is an unknown name.  F1 explains the rest.";
}

function shellKey(e, t) {
  if (e.key === "Enter") {
    const src = t.typed || "";
    t.typed = "";
    t.write("\n");
    t.write(PROMPT + " " + src + "\n", YELLOW, -1);
    if (src.trim()) { shellHistory.push(src); histIdx = shellHistory.length; }
    const out = evaluate(src);
    if (out) t.write(out + "\n", WHITE, -1);
    t.write("\n");
    return;
  }
  if (e.key === "Backspace") {
    if (t.typed && t.typed.length) {
      t.typed = t.typed.slice(0, -1);
      redraw();
    }
    return;
  }
  if (e.key === "ArrowUp" || e.key === "ArrowDown") {
    if (!shellHistory.length) return;
    histIdx += e.key === "ArrowUp" ? -1 : 1;
    histIdx = Math.max(0, Math.min(shellHistory.length, histIdx));
    t.typed = shellHistory[histIdx] || "";
    redraw();
    return;
  }
  if (e.key.length === 1) { t.typed = (t.typed || "") + e.key; redraw(); }
}

// ---------------------------------------------------------------- editors --
// Two editors, the same chrome, the same colouring -- the shape of
// foxxy/hc/FoxxyEditors.HC.  PFoxEd's status bar is the compiler: it reports
// what the line under the cursor is, live.
function openEditor(which) {
  const isPfox = which === "pfox";
  const name = isPfox ? "PFoxEd" : "HolyCEd";
  // F2 twice should bring the editor you already have forward, not stack a
  // second copy in exactly the same place, where it looks like nothing
  // happened at all.
  const open = tasks.find(t => t.kind === "editor" && t.name === name);
  if (open) { raise(open); redraw(); return open; }
  const src = isPfox ? SAMPLE_PFOX : SAMPLE_HOLYC;
  const t = spawn({
    name,
    x: isPfox ? 40 : 70, y: isPfox ? 306 : 100,
    w: 560, h: 152,
    fg: WHITE, bg: BLACK, border: LTPURPLE, titleBg: PURPLE, titleFg: WHITE,
    kind: "editor",
  });
  t.editor = {
    which, lines: src.split("\n"), row: 0, col: 0, status: "",
    scrollTop: 0,
  };
  t.onKey = (e, self) => editorKey(e, self);
  t.onDraw = self => drawEditor(self);
  return t;
}

const SAMPLE_PFOX =
  "window main\n" +
  "  title: Hello\n" +
  "  size: 300 120\n" +
  "  button go \"say hello\"\n" +
  "    action: popup hello\n" +
  "  label note \"press the button\"\n" +
  "end";

const SAMPLE_HOLYC =
  "// HolyC -- the language this machine is written in.\n" +
  "U0 Hello()\n" +
  "{\n" +
  "  \"Hello, World!\\n\";\n" +
  "}\n" +
  "\n" +
  "Hello;";

const PFOX_WORDS = ["window", "button", "label", "input", "image", "video", "3d",
  "title", "size", "action", "text", "color", "font", "align", "popup", "close",
  "run", "custompopup", "end"];

function classifyPfox(line) {
  const t = line.trim();
  if (!t) return "blank";
  if (t.startsWith("#")) return "comment";
  const w = t.split(/[\s:]/)[0].toLowerCase();
  if (PFOX_WORDS.includes(w)) return "word";
  if (/^[a-z]+:/.test(t)) return "property";
  return "value";
}

const PFoxDesk = {};

function drawEditor(t) {
  const ed = t.editor;
  const left = t.x + 2, top = t.y + 1 + CH + 1;
  const rows = t.rows - 2;                      // one row is the status bar
  const gutter = 4;
  for (let r = 0; r < rows; r++) {
    const i = ed.scrollTop + r;
    if (i >= ed.lines.length) break;
    const y = top + r * CH;
    const num = String(i + 1).padStart(2, " ");
    drawText(left, y, num, BROWN, t.bg);
    let x = left + gutter * CW;
    const line = ed.lines[i];
    for (let c = 0; c < line.length; c++) {
      const ch = line[c];
      let fg = WHITE;
      if (ed.which === "pfox") {
        const cls = classifyPfox(line.slice(0, c + 1)) ;
        fg = cls === "comment" ? BROWN : cls === "word" ? YELLOW :
             cls === "property" ? CYAN : GREEN;
      } else {
        if (line.slice(0, c + 1).trim().startsWith("//")) fg = BROWN;
        else if (/["']/.test(ch)) fg = YELLOW;
        else if (/[A-Z]/.test(ch) && c === 0) fg = CYAN;
      }
      drawChar(x + c * CW, y, ch.charCodeAt(0), fg, t.bg);
    }
  }
  // status bar: for pfox, the sentence the line under the cursor is
  const sy = t.y + t.h - CH - 1;
  fillRect(t.x + 1, sy, t.w - 2, CH, LTBLUE);
  const line = ed.lines[ed.row] || "";
  let status;
  if (ed.which === "pfox") {
    const cls = classifyPfox(line);
    status = "line " + (ed.row + 1) + "  " +
      (cls === "word" ? "a word the language has" :
       cls === "property" ? "a property, so it belongs to the line above" :
       cls === "comment" ? "a comment" :
       cls === "blank" ? "blank -- the previous line ends here" :
       "a value, running until the next word");
  } else {
    status = "line " + (ed.row + 1) + "  this buffer is not compiled by the task " +
             "-- F1 explains why";
  }
  drawText(t.x + 3, sy, status.slice(0, Math.floor((t.w - 8) / CW)), WHITE, LTBLUE);
  // cursor
  const cx = left + gutter * CW + ed.col * CW;
  const cy = top + (ed.row - ed.scrollTop) * CH;
  const blinkOn = (Math.floor(performance.now() / 480) & 1) === 0;
  if (blinkOn) fillRect(cx, cy + 7, CW, 1, GREEN);
}

function editorKey(e, t) {
  const ed = t.editor;
  if (e.key === "F1") { openTutorial(ed.which); return; }
  if (e.key === "F2") { openEditor(ed.which === "pfox" ? "holyc" : "pfox"); return; }
  if (e.key === "F5") { runPfox(t); return; }
  if (e.key === "ArrowDown") { ed.row = Math.min(ed.lines.length - 1, ed.row + 1); ed.col = Math.min(ed.col, ed.lines[ed.row].length); }
  else if (e.key === "ArrowUp") { ed.row = Math.max(0, ed.row - 1); ed.col = Math.min(ed.col, ed.lines[ed.row].length); }
  else if (e.key === "ArrowRight") { if (ed.col < ed.lines[ed.row].length) ed.col++; }
  else if (e.key === "ArrowLeft") { ed.col = Math.max(0, ed.col - 1); }
  else if (e.key === "Enter") {
    const a = ed.lines[ed.row].slice(0, ed.col);
    const b = ed.lines[ed.row].slice(ed.col);
    ed.lines[ed.row] = a;
    ed.lines.splice(ed.row + 1, 0, b);
    ed.row++; ed.col = 0;
  } else if (e.key === "Backspace") {
    if (ed.col > 0) {
      const l = ed.lines[ed.row];
      ed.lines[ed.row] = l.slice(0, ed.col - 1) + l.slice(ed.col);
      ed.col--;
    } else if (ed.row > 0) {
      const prev = ed.lines[ed.row - 1];
      ed.col = prev.length;
      ed.lines[ed.row - 1] = prev + ed.lines[ed.row];
      ed.lines.splice(ed.row, 1);
      ed.row--;
    }
  } else if (e.key.length === 1) {
    const l = ed.lines[ed.row];
    ed.lines[ed.row] = l.slice(0, ed.col) + e.key + l.slice(ed.col);
    ed.col++;
  } else return;
  const rows = t.rows - 2;
  if (ed.row < ed.scrollTop) ed.scrollTop = ed.row;
  if (ed.row >= ed.scrollTop + rows) ed.scrollTop = ed.row - rows + 1;
  redraw();
}

// F5: parse the pfox buffer and turn its windows into real tasks.  This is the
// same idea as FoxxyPfox.HC -- one grammar, and what it declares appears.
function runPfox(t) {
  const ed = t.editor || t;
  const src = (t.editor ? ed.lines : SAMPLE_PFOX.split("\n")).join("\n");
  let win = null, made = 0, err = null;
  const toks = src.split(/\s+/);
  for (let i = 0; i < toks.length; i++) {
    const k = toks[i];
    if (k === "window") {
      const name = toks[++i] || "win";
      win = { name, title: name, size: [300, 120], widgets: [] };
    } else if (k === "title:" && win) { win.title = toks[++i] || win.title; }
    else if (k === "size:" && win) { win.size = [parseInt(toks[++i]) || 300, parseInt(toks[++i]) || 120]; }
    else if ((k === "button" || k === "label") && win) {
      const id = toks[++i] || "w";
      const text = (toks[++i] || "").replace(/^"|"$/g, "");
      win.widgets.push({ kind: k, id, text });
      win.tmp = win;
    } else if (k === "end" && win) {
      // spawn the window the source described
      const w = spawn({
        name: win.title, x: 180 + made * 26, y: 120 + made * 26,
        w: Math.max(160, win.size[0]), h: Math.max(90, win.size[1] + 40),
        fg: WHITE, bg: BLACK, border: GREEN, titleBg: BLUE, titleFg: WHITE,
        kind: "window",
      });
      w.widgets = win.widgets;
      w.onDraw = self => drawWidget(self);
      w.onClick = (mx, my, self) => widgetClick(mx, my, self);
      made++;
      win = null;
    } else if (k === "action:" && win) {
      toks[++i];   // the action name; buttons carry it, the click fires it
    }
  }
  if (!made) {
    t.write("pfox: nothing to run -- no finished window in the buffer\n", LTRED, -1);
  }
  repaintAll();
}

function drawWidget(t) {
  let y = t.y + 1 + CH + 3;
  for (const w of t.widgets) {
    if (w.kind === "label") {
      drawText(t.x + 8, y, w.text, WHITE, t.bg);
      y += CH + 2;
    } else {
      fillRect(t.x + 8, y - 1, Math.min(t.w - 16, (w.text.length + 4) * CW), CH + 2, BLUE);
      drawText(t.x + 12, y, w.text, WHITE, BLUE);
      w._rect = [t.x + 8, y - 1, Math.min(t.w - 16, (w.text.length + 4) * CW), CH + 2];
      y += CH + 6;
    }
  }
}

function widgetClick(mx, my, t) {
  for (const w of t.widgets) {
    if (!w._rect) continue;
    const [x0, y0, ww, hh] = w._rect;
    if (mx >= x0 && mx < x0 + ww && my >= y0 && my < y0 + hh) {
      if (w.kind === "button") {
        popup("foxxyOS", "the button said: " + w.text);
      }
      return;
    }
  }
}

// ---------------------------------------------------------------- tutorial --
function openTutorial(which) {
  const want = (which === "pfox" ? "pfox" : "HolyC") + " Tutorial";
  const open = tasks.find(t => t.kind === "doc" && t.name === want);
  if (open) { raise(open); redraw(); return open; }
  const t = spawn({
    name: which === "pfox" ? "pfox Tutorial" : "HolyC Tutorial",
    x: 60, y: 60, w: 520, h: 360, fg: BROWN, bg: BLACK,
    border: LTCYAN, titleBg: LTBLUE, kind: "doc",
  });
  const text = which === "pfox" ? TUTORIAL_PFOX : TUTORIAL_HOLYC;
  for (const line of text.split("\n")) {
    if (line.startsWith("# ")) t.write(line.slice(2) + "\n", YELLOW, -1);
    else if (line.startsWith("## ")) t.write("  " + line.slice(3) + "\n", CYAN, -1);
    else t.write(line + "\n", CYAN, -1);
  }
  t.scroll = 0;
  t.onKey = (e, self) => {
    if (e.key === "ArrowDown") self.scroll += 1;
    if (e.key === "ArrowUp") self.scroll = Math.max(0, self.scroll - 1);
    if (e.key === "PageDown") self.scroll += self.rows - 2;
    if (e.key === "PageUp") self.scroll = Math.max(0, self.scroll - (self.rows - 2));
    self.scroll = Math.min(self.scroll, Math.max(0, self.lines.length - 2));
    redraw();
  };
  return t;
}

const TUTORIAL_PFOX = [
  "# 1. start here",
  "About 20 minutes. At the end you will have a window with a button that says something back.",
  "## a program is a list of lines",
  "Every line does exactly one thing. There are no brackets and no semicolons. If you can describe what you want out loud, you can write it:",
  "",
  "  createwindow name:hello",
  "",
  "That is a whole program. Press RUN and you get a window.",
  "## words before the colon",
  "Every line starts with a word that says WHAT, then a colon, then the DETAIL:",
  "",
  "  createwindow name:hello",
  "  ^ the what    ^ the detail",
  "",
  "You can use = instead of : if it feels more natural. foxxy does not mind.",
  "## showing is indentation",
  "A line that is indented belongs to the line above it. That is how you say \"this button is inside this window\":",
  "",
  "  createwindow name:hello",
  "    inside:hello button=ok",
  "",
  "Two spaces is enough. A tab counts as two spaces.",
  "## your first program",
  "  createwindow name:hello w:400 h:300",
  "    inside:hello label=greeting text:Welcome to foxxyOS",
  "    inside:hello button=press",
  "      ifclick:popup",
  "",
  "Read it out loud: create a window called hello, 400 by 300. Inside it, put a label called greeting that says Welcome to foxxyOS. Inside it, put a button called press, and if somebody clicks it, show a popup.",
  "",
  "If you can read that out loud, you can already write pfox.",
  "",
  "# 2. windows",
  "Ten minutes. Windows are the boxes on the desktop.",
  "## making one",
  "  createwindow name:app",
  "",
  "The name is how you talk about the window later. It is one word, no spaces. Two windows cannot have the same name -- foxxy will tell you on the line where it happened.",
  "## size and place",
  "  createwindow name:app w:500 h:400",
  "  createwindow name:app w:500 h:400 x:100 y:60",
  "",
  "w: and h: are in pixels. Leave out x: and y: and the desktop places the window for you, which is usually what you want.",
  "## the title",
  "  createwindow name:app title:My Program",
  "",
  "name: is for code, title: is for humans. If you only give a name, the title is the same word, capitalised by the window manager.",
  "## two windows",
  "  createwindow name:one w:300 h:200",
  "  createwindow name:two w:300 h:200",
  "",
  "Each one is its own box. They do not talk to each other unless you make them, which is the point of keeping things simple.",
  "",
  "# 3. putting things in them",
  "Fifteen minutes. Widgets are what live inside a window.",
  "## the inside line",
  "  createwindow name:app",
  "  inside:app button=ok",
  "",
  "inside: names its window on the same line. That means a widget can never land in the wrong window by accident -- the most common beginner bug in every other layout language simply cannot happen here.",
  "## the six widgets",
  "  inside:app button=ok        a button you can click",
  "  inside:app label=hi        words that cannot be clicked",
  "  inside:app textbox=name    a box you can type in",
  "  inside:app image=p src:cat.png     a picture",
  "  inside:app video=v src:film.avi    a film",
  "  inside:app 3d=cube         a spinning shape",
  "",
  "Six. That is the whole list. You can build anything out of six.",
  "## changing the words",
  "  inside:app label=greeting",
  "    text:Good morning",
  "",
  "For a label or a button, text: is what it says. The name is only for you; the text is what the person sees.",
  "## where it sits",
  "  inside:app button=ok",
  "    at:20,40",
  "    size:120,30",
  "",
  "at: is x,y in pixels from the top-left corner of the window. size: is width,height. Leave them out and widgets stack themselves neatly, which is fine for a first program.",
  "",
  "# 4. making it do something",
  "Ten minutes. This is the tab that makes your programs real.",
  "## ifclick",
  "  inside:app button=ok",
  "    ifclick:popup",
  "",
  "ifclick goes UNDER a button, because it is a thing that button does. It is the only trigger in pfox, and it covers everything.",
  "## the four things it can do",
  "  ifclick:popup          show a simple popup",
  "  ifclick:custompopup    show the popup you wrote yourself",
  "  ifclick:close          close the window",
  "  ifclick:run other     open another program",
  "",
  "run takes a program name, so  ifclick:run menu  opens menu.pfox.",
  "## a program that closes itself",
  "  createwindow name:app w:300 h:200",
  "    inside:app label=hi text:click the button",
  "    inside:app button=bye",
  "      ifclick:close",
  "",
  "Four lines and it is a usable program.",
  "",
  "# 5. your own popups",
  "Fifteen minutes. This is the part that impresses people.",
  "## the shape of it",
  "  ifclick:custompopup",
  "    custompopupcontent:name = \"Saved\"",
  "    custompopupcontent:insidetext = \"Your file was saved.\"",
  "",
  "custompopupcontent lines go under the ifclick that raises them, indented one more step. name is the heading, insidetext is the message.",
  "## the full example",
  "  createwindow name:test",
  "    inside:test button=test",
  "      ifclick:custompopup",
  "        custompopupcontent:name = \"test popup\"",
  "        custompopupcontent:insidetext = \"this is text from the custom popups inside.\"",
  "",
  "Run it, click test, and your own popup appears.",
  "## quotes",
  "Put the words in quotes when they contain spaces. Letters, numbers and full stops are all fine inside quotes. To put a quote inside a quote, write \\\" like this:",
  "",
  "  custompopupcontent:insidetext = \"he said \\\"hello\\\"\"",
  "",
  "## two popups, one window",
  "Each button gets its own ifclick:custompopup block. They do not interfere. Give them different names so you can tell them apart in the error messages.",
  "",
  "# 6. pictures, film and 3d",
  "Twenty minutes. The parts that make people say oh.",
  "## a picture",
  "  createwindow name:show w:640 h:480",
  "    inside:show image=photo src:cat.png",
  "      at:0,0",
  "      size:640,480",
  "",
  "src: is the file. Put it in the same folder as your .pfox and it will just work.",
  "## a film",
  "  inside:show video=clip src:film.avi",
  "    at:0,0",
  "    size:640,360",
  "",
  "Be clear about what this is today: the video widget draws a titled frame with the file name in it, and tells you the file it would play. A decoder is a separate piece of work and is not claimed here. Everything around it -- the window, the layout, the buttons, the dialog -- is real.",
  "## a spinning shape",
  "  inside:show 3d=spinner",
  "    at:20,380",
  "    size:200,90",
  "",
  "Same honesty as the film: today this is a frame labelled 3d with the shape you asked for. TempleOS does have a real 3d engine -- it draws all of AfterEgypt -- and connecting a widget to it is the next piece, not something this version pretends to do.",
  "",
  "The reason it is a separate piece: TempleOS draws 3d itself, so there is no driver to install, but a 3d view also needs its own task and its own redraw loop per frame.",
  "## a player, start to finish",
  "  createwindow name:player w:640 h:520 title:My Player",
  "    inside:player image=screen src:frame.png",
  "      at:0,0 size:640,400",
  "    inside:player button=next",
  "      at:20,420 size:120,32",
  "      text:Next",
  "      ifclick:custompopup",
  "        custompopupcontent:name = \"Next\"",
  "        custompopupcontent:insidetext = \"there is no next one.\"",
  "",
  "That is a media player in nine lines, including its own dialog.",
  "",
  "# 7. reference",
  "Everything on one page. Print this one.",
  "## windows",
  "createwindow name:<word>             make a window",
  "             w:<pixels> h:<pixels>  size",
  "             x:<pixels> y:<pixels>  position",
  "             title:<words>          the caption",
  "## widgets",
  "inside:<window> button=<name>      clickable",
  "inside:<window> label=<name>       words",
  "inside:<window> textbox=<name>     typeable",
  "inside:<window> image=<name> src:<file>",
  "inside:<window> video=<name> src:<file>",
  "inside:<window> 3d=<name>    [src:<file>]",
  "## properties, under a widget",
  "text:<words>        what it says",
  "at:<x>,<y>          where, in pixels",
  "size:<w>,<h>        how big",
  "src:<file>          picture, film or model",
  "## triggers, under a button",
  "ifclick:popup             simple popup",
  "ifclick:custompopup       your popup",
  "  custompopupcontent:name = \"<words>\"",
  "  custompopupcontent:insidetext = \"<words>\"",
  "ifclick:close             close the window",
  "ifclick:run <program>     open another one",
  "## rules worth remembering",
  "  :  and  =  mean the same thing.",
  "  indentation decides what belongs to what: two spaces.",
  "  a window and a widget are named in one word, no spaces.",
  "  two things with the same name: the second becomes name2.",
  "  a line starting with # is a note and is ignored.",
  "  errors are sentences and they name the line.",
  ""
].join("\n");
const TUTORIAL_HOLYC = [
  "# 1. what HolyC is",
  "About 15 minutes. HolyC is the language TempleOS itself is written in.",
  "## the same machine, the same idea",
  "TempleOS has no separate shell, no script files and no compiler you run. Every line you type is compiled and run immediately.",
  "",
  "That is also how the pfox editor works, which is why the two editors on this desktop look identical: one language is compiled, the other is interpreted, and you type in both the same way.",
  "## a first program",
  "  U0 Hello()",
  "  {",
  "    \"Hello from HolyC\\",
  "\";",
  "  }",
  "  Hello;",
  "",
  "U0 is a function that returns nothing. The bare string is a Print. The last line calls it, because in HolyC a name on its own line runs.",
  "## everything is a task",
  "TempleOS has no processes: the window you are typing in IS the program. Spawn makes another one:",
  "",
  "  Spawn(MyFunc);",
  "",
  "## the rule that matters",
  "HolyC runs in ring 0 with no memory protection. A bad pointer does not crash your program, it stops the machine.",
  "",
  "The pfox editor exists for that reason: pfox programs are interpreted, so a beginner's mistake shows a red line in the status bar instead of a dead computer.",
  "",
  "# 2. types and values",
  "Ten minutes. There are only a handful.",
  "## the ones you will use",
  "  I64   a 64-bit signed integer      the default number",
  "  U8    a byte, and a string is U8 *",
  "  F64   a double",
  "  Bool  0 or 1, called FALSE and TRUE",
  "  U0    the type of \"returns nothing\"",
  "## declaring",
  "  I64 n = 42;",
  "  U8 *s = \"text\";",
  "  Bool ok = TRUE;",
  "",
  "Types come first, exactly as in C. Unlike C, a variable does not have to be declared before it is used in a function body.",
  "## printing",
  "  \"n is %d\\",
  "\", n;",
  "  Print(\"the same thing\\",
  "\");",
  "",
  "A string on its own line is a Print. Format specifiers are C's: %d decimal, %x hex, %s string, %c character.",
  "",
  "# 3. the desktop is code",
  "Fifteen minutes. This is the part with no equivalent anywhere else.",
  "## tasks",
  "Every window is a CTask. The one you are reading this in is Fs:",
  "",
  "  Fs->task_title;",
  "  Fs->win_left;",
  "",
  "Change those and call Refresh() and the window has moved.",
  "## drawing",
  "A window has a device context, CDC. Draw into it:",
  "",
  "  CDC *dc = Fs->draw_it;",
  "  dc->color = RED;",
  "  GrRect(dc, 10, 10, 100, 40);",
  "  GrPrint(dc, 20, 20, \"$$FG,YELLOW$$hi$$FG$$\");",
  "  Refresh;",
  "",
  "That is a red box with words in it, on the real screen.",
  "## the window manager",
  "  WinMax;          maximise this window",
  "  WinHorz(0, 500); split the screen, this window on the left",
  "  WinVert(0, 300);  split it the other way",
  "  WinBorder(OFF);  hide the frame",
  "",
  "foxxyOS's dark theme is built on exactly these calls.",
  "",
  "# 4. dialogs and input",
  "Ten minutes. Asking the user something.",
  "## the built-in dialogs",
  "  if (PopUpNoYes(\"Delete it?\"))",
  "    ...",
  "",
  "  PopUpOk(\"Done.\");",
  "  I64 n = PopUpGetI64(\"How many?\", 1);",
  "  U8 *s = PopUpGetStr(\"Your name?\");",
  "",
  "These are the same dialogs the system uses. They already look right, so use them.",
  "## reading the keyboard",
  "  if (GetKey(&ch))",
  "    \"you pressed %c\\",
  "\", ch;",
  "",
  "GetKey does not wait, so a window can keep drawing while it polls. In the pfox editor this is what the compile-on-type loop does too.",
  "",
  "# 5. files",
  "Fifteen minutes. TempleOS uses FAT, so the disk is readable elsewhere.",
  "## reading and writing",
  "  U8 *body = FileRead(\"C:/Notes.TXT\");",
  "  FileWrite(\"C:/Notes.TXT\", \"hello\");",
  "",
  "Paths use forward slashes and a drive letter. Files are case-sensitive in TempleOS even though FAT is not.",
  "## why this matters for foxxyOS",
  "Because the disk is plain FAT, a .pfox file written in the editor can be copied onto the disk image from the host with nothing but mtools. No shared folder, no guest additions, no drivers.",
  "## listing",
  "  Dir(\"C:/\");",
  "",
  "",
  "# 6. drawing",
  "Twenty minutes. TempleOS draws in 640x480 by 16 colours -- and that is a choice, not a limit.",
  "## the primitives",
  "  dc->color = RED;",
  "  GrRect(dc, x, y, w, h);",
  "  GrLine(dc, x1, y1, x2, y2);",
  "  GrCircle(dc, x, y, r);",
  "  GrPlot(dc, x, y);",
  "  GrPrint(dc, x, y, \"words\");",
  "",
  "None of those take a colour: they draw in dc->color, which is why",
  "foxxyOS sets it once and then draws. GrPrint is the exception --",
  "its colour goes in the format string, as $$FG,YELLOW$$text$$FG$$.",
  "",
  "foxxyOS's theme adds three colours (amber, charcoal, cyan) on top of the sixteen, which is legal because the hardware palette is 6 bits per channel and the sixteen indices are just pointers into it.",
  "## an image",
  "  CDC *img = DC2Sprite(Fs->draw_it);",
  "  Sprite(dc, x, y, img);",
  "",
  "DC2Sprite turns a drawing into a sprite you can blit anywhere.",
  "## 3d",
  "TempleOS has a model format and a renderer. Open the 3d model viewer from the menu, or read the source -- it is all HolyC, and that is the point of this machine.",
  "",
  "# 7. reference",
  "Everything on one page. Print this one.",
  "## functions",
  "U0 Name(I64 a, U8 *b)    returns nothing",
  "I64 Name()               returns a number",
  "Name;                    call it",
  "Spawn(Name);             run it in its own window",
  "Exit;                    close this task",
  "## types",
  "U0 U8 U16 U32 U64        unsigned",
  "I8 I16 I32 I64           signed",
  "F64 Bool CDoc CTask CDC",
  "## task and window",
  "Fs                       this task",
  "Fs->draw_it              its CDC",
  "Fs->task_title           the caption",
  "Refresh                  redraw",
  "WinMax WinHorz WinVert WinBorder",
  "## dialogs",
  "PopUpOk(\"text\")          one button",
  "PopUpNoYes(\"text\")       returns Bool",
  "PopUpGetStr(\"text\")      returns U8 *",
  "PopUpGetI64(\"t\", dft)",
  "## rules worth remembering",
  "  every task runs in ring 0: a bad pointer stops the machine.",
  "  // comments to end of line, /* ... */ blocks.",
  "  $...$ is DolDoc formatting and is part of the source.",
  "  a name on its own line runs it.",
  "  the pfox editor interprets, so it cannot crash the machine.",
  ""
].join("\n");

const FILES = {
  once: "// invoked at the start-up of the first user.\n" +
        "// A CD cannot write its registry, so foxxyOS hooks StartOS.HC instead.\n" +
        "OnceExe;\n",
  credits: "foxxyOS in a browser.\n" +
           "The OS it is shaped after: TempleOS, public domain, by Terry A. Davis.\n" +
           "The font is TempleOS's own, from Kernel/FontStd.HC.\n" +
           "The palette is foxxyOS's, from foxxy/hc/FoxxyTheme.HC.\n" +
           "Nothing here is emulated: it is the visible surface, re-created.\n",
  palette: paletteTable() +
           "(the stock TempleOS palette is one F12 away, for comparison)\n",
};

// Type "Palette" must list what the machine is actually using.  Written from
// DARK rather than typed out, because a typed table is how this doc came to
// print colours the machine had stopped using.
function paletteTable() {
  const names = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN",
                 "LTGRAY", "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED",
                 "LTPURPLE", "YELLOW", "WHITE"];
  let out = "";
  for (let i = 0; i < 16; i += 4) {
    const row = names.slice(i, i + 4)
      .map((n, j) => n.padEnd(9) + DARK[i + j]).join("  ");
    out += row.trimEnd() + "\n";
  }
  return out;
}

const DOCS = {
  once: "Once.DD\n  KMain -> StartOS.HC -> MakeHome -> HomeSys -> Once.HC\n" +
        "  Once() appends source to ~/Registry.HC, run at the next boot.\n" +
        "  A live CD has no ~, so foxxyOS puts its call in StartOS.HC.",
  palette: "Palette.DD\n  Sixteen colours, and a drawing primitive never takes one:\n" +
           "  dc->color decides.  Same rule as Adam/Gr/GrPrimatives.HC.",
};

function aboutText() {
  return "foxxyOS -- the dark edition of TempleOS, in a browser.\n\n" +
    "pfox  -- the language that cannot crash this machine\n" +
    "HolyC -- the language this machine is written in\n\n" +
    "F1 in either editor opens its tutorial.\n" +
    "F2 in either editor switches language.\n" +
    "F5 runs a pfox program: its windows become real tasks.\n" +
    "F12 switches palette: foxxyOS dark, then the stock TempleOS colours.";
}

function helpText() {
  return "Keys:\n" +
    "  F1  tutorial for the editor you are in\n" +
    "  F2  the other editor\n" +
    "  F5  run the pfox program in the buffer\n" +
    "  F12 dark palette / stock TempleOS palette\n" +
    "  Enter, arrows, Backspace -- the editors and the prompt\n" +
    "  drag a title bar to move a window; click its X to close it\n" +
    "\nCommands at the prompt: Dir, Type \"Once\", Doc(\"Palette\"),\n" +
    "FoxxyAbout, PfoxEd, HolyCEd, FoxxyBoot, TempleDesk, Cls";
}

// ---------------------------------------------------------------- desktop --
// The taskbar and the two desktop buttons.  "TempleDesk" is the stock look;
// "FoxxyDesk" is the dark one, and it is what boot lands on.
let deskMode = "foxxy";
let popupBox = null;

function closePopup() {
  if (!popupBox) return false;
  popupBox = null; redraw(); return true;
}

function popup(title, body) {
  popupBox = { title, body };
  redraw();
}

// TempleOS puts the machine's state in a bar across the top: FPS, memory, CPU
// and the date.  The dark desktop keeps it, in its own colours.
function drawMenuBar() {
  fillRect(0, 0, SCRW, CH + 5, LTBLUE);
  fillRect(0, CH + 5, SCRW, 1, LTCYAN);
  const now = new Date();
  const pad = n => String(n).padStart(2, "0");
  drawText(4, 2, "FOXXYOS", YELLOW, LTBLUE);
  const stamp = "FPS:31  Mem:002E2000  CPU:16  " +
    pad(now.getMonth() + 1) + "/" + pad(now.getDate()) + "/" + now.getFullYear() +
    "  " + pad(now.getHours()) + ":" + pad(now.getMinutes()) + ":" + pad(now.getSeconds());
  drawText(SCRW - stamp.length * CW - 4, 2, stamp, CYAN, LTBLUE);
}

// The date and time sit on the wallpaper, at the bottom-left where the stock
// TempleOS screen shows them and where the windows do not reach.
function drawDesktopStamp(stamp) {
  // just above the taskbar; the boot windows stop short of this strip
  drawText(4, SCRH - CH - 14, stamp, CYAN, BLACK);
}

function drawDesktop() {
  // the dark desktop: a wordmark, the day, and the F-key strip
  const midX = Math.floor(COLS / 2) - 12;
  drawText(midX * CW, 150, "f o x x y O S", YELLOW, BLACK);
  drawText(midX * CW - 8, 178, "a desktop layer on TempleOS", CYAN, BLACK);
  drawText(midX * CW - 8, 200, "F12 toggles the stock palette", BROWN, BLACK);
  const now = new Date();
  const stamp = now.toDateString() + "  " +
    String(now.getHours()).padStart(2, "0") + ":" +
    String(now.getMinutes()).padStart(2, "0");
  drawDesktopStamp(stamp);
  // taskbar
  const ty = SCRH - CH - 4;
  fillRect(0, ty, SCRW, CH + 4, LTBLUE);
  fillRect(0, ty, SCRW, 1, LTCYAN);
  drawText(6, ty + 2, "FOXXY", YELLOW, LTBLUE);
  let x = 6 + 7 * CW;
  for (const t of tasks) {
    const label = " " + t.name.toUpperCase() + " ";
    const w = label.length * CW;
    fillRect(x, ty + 1, w, CH + 2, focus === t ? PURPLE : DKGRAY);
    drawText(x, ty + 2, label, focus === t ? WHITE : CYAN, focus === t ? PURPLE : DKGRAY);
    t._tab = [x, ty + 1, w, CH + 2];
    x += w + 3;
  }
  // the clock, right-aligned and real: this machine is running now
  const clock = " " + String(now.getHours()).padStart(2, "0") + ":" +
                String(now.getMinutes()).padStart(2, "0") + " ";
  drawText(SCRW - clock.length * CW - 4, ty + 2, clock, WHITE, LTBLUE);
}

function TempleDesk() { setPalette(STOCK); deskMode = "stock"; redraw(); }
function FoxxyDesk() { setPalette(DARK); deskMode = "foxxy"; redraw(); }
function FoxxyToggle() {
  if (deskMode === "foxxy") TempleDesk(); else FoxxyDesk();
}
function FoxxyBoot() { FoxxyDesk(); }

// ---------------------------------------------------------------- input ----
function canvasPos(e) {
  const r = canvas.getBoundingClientRect();
  return [Math.floor((e.clientX - r.left) * SCRW / r.width),
          Math.floor((e.clientY - r.top) * SCRH / r.height)];
}

function onDown(e) {
  const [mx, my] = canvasPos(e);
  canvas.focus();
  if (popupBox) { popupBox = null; redraw(); return; }
  // taskbar tabs
  for (const t of tasks) {
    if (t._tab) {
      const [x0, y0, w, h] = t._tab;
      if (mx >= x0 && mx < x0 + w && my >= y0 && my < y0 + h) { raise(t); redraw(); return; }
    }
  }
  for (let i = tasks.length - 1; i >= 0; i--) {
    const t = tasks[i];
    if (!t.hit(mx, my)) continue;
    raise(t);
    if (t.inClose(mx, my) && t.closable) { kill(t); return; }
    if (t.onClick && t.kind === "window") { t.onClick(mx, my, t); redraw(); return; }
    if (t.inTitle(mx, my)) { dragging = t; dragOff = [mx - t.x, my - t.y]; }
    redraw();
    return;
  }
}

function onMove(e) {
  if (!dragging) return;
  const [mx, my] = canvasPos(e);
  dragging.x = mx - dragOff[0];
  dragging.y = my - dragOff[1];
  redraw();
}

function onUp() { dragging = null; }

// Every key -- from a real keyboard or from the on-screen controls -- goes
// through here, so the two cannot drift apart.  `key` is the same string a
// keydown carries: a single character to type, or a name like "F5"/"Enter".
function sendKey(key, opts) {
  if (!key) return false;
  if (popupBox) { popupBox = null; redraw(); return true; }
  if (key === "F12") { FoxxyToggle(); return true; }
  if (key === "F1") {
    openTutorial(focus && focus.editor ? focus.editor.which : "pfox");
    return true;
  }
  if (key === "F2") {
    // In an editor, F2 switches to the other language.  Anywhere else it opens
    // the editor -- on a phone it is the only way in.
    if (focus && focus.editor) { focus.onKey({ key }, focus); redraw(); return true; }
    // bring an existing editor forward rather than open a third one
    const ed = tasks.filter(t => t.kind === "editor").pop();
    if (ed) { raise(ed); redraw(); } else openEditor("pfox");
    return true;
  }
  if (!focus) return false;
  if (focus.onKey) { focus.onKey({ key, shift: !!(opts && opts.shift) }, focus); redraw(); return true; }
  return false;
}

function onKey(e) {
  if (!e || typeof e.key !== "string") return;
  const handled = sendKey(e.key, { shift: e.shiftKey });
  if (handled && e.preventDefault) e.preventDefault();
}

// ------------------------------------------------------------- on-screen --
// A phone has no F1, no arrows and no Escape, and its keyboard does not send
// them, so the page draws its own.  Typing goes in as literal characters; the
// named keys go in as names.
function typeText(str) {
  if (str === undefined || str === null) return false;
  let sent = false;
  for (const ch of String(str)) if (sendKey(ch)) sent = true;
  return sent;
}

function pressKey(key) {
  return sendKey(key);
}

// The command field on a phone promises a command, so the command goes to the
// shell -- not into whatever window happens to be focused.  A hardware keyboard
// still types wherever you clicked, because that is what a keyboard does.
function submitCommand(text) {
  if (!shell) return false;
  raise(shell);
  redraw();
  if (text) typeText(text);
  return sendKey("Enter");
}

// ---------------------------------------------------------------- frames --
function redraw() {
  fillRect(0, 0, SCRW, SCRH, BLACK);
  drawMenuBar();
  drawDesktop();
  for (const t of tasks) t.draw();
  if (popupBox) {
    const w = Math.min(SCRW - 40, 420), h = 100;
    const x = Math.floor((SCRW - w) / 2), y = Math.floor((SCRH - h) / 2);
    fillRect(x, y, w, h, LTBLUE);
    rect(x, y, w, h, WHITE);
    fillRect(x + 1, y + 1, w - 2, CH, PURPLE);
    drawText(x + 4, y + 1, popupBox.title.toUpperCase(), WHITE, PURPLE);
    let yy = y + CH + 6;
    for (const line of String(popupBox.body).split("\n")) {
      drawText(x + 8, yy, line.slice(0, Math.floor((w - 16) / CW)), CYAN, LTBLUE);
      yy += CH + 2;
    }
    drawText(x + 8, y + h - CH - 4, "Enter to close", BROWN, LTBLUE);
  }
  ctx.putImageData(img, 0, 0);
}

let frameRequested = false;
function requestFrame() {
  if (frameRequested) return;
  frameRequested = true;
  requestAnimationFrame(() => { frameRequested = false; repaintAll(); });
}

function repaintAll() {
  // cursor blink needs a repaint now and then; keep it honest and cheap
  redraw();
}

function start(canvasEl) {
  initCanvas(canvasEl);
  const el = canvasEl;
  el.addEventListener("mousedown", onDown);
  el.addEventListener("mousemove", onMove);
  el.addEventListener("mouseup", onUp);
  el.addEventListener("mouseleave", onUp);
  // not passive: while a window is being dragged the page must not scroll
  el.addEventListener("touchstart", ev => {
    const t = ev.touches[0];
    if (t) { onDown(t); if (dragging && ev.cancelable) ev.preventDefault(); }
  }, { passive: false });
  el.addEventListener("touchmove", ev => {
    const t = ev.touches[0];
    if (!t) return;
    if (dragging && ev.cancelable) ev.preventDefault();
    onMove(t);
  }, { passive: false });
  el.addEventListener("touchend", onUp);
  el.addEventListener("keydown", onKey);
  el.tabIndex = 0;

  FoxxyBoot();                 // dark is the default, on purpose
  bootShell();
  openEditor("pfox");

  // the blink: repaint when the half-second flips, nothing else
  let last = 0;
  setInterval(() => {
    const now = Math.floor(performance.now() / 480);
    if (now !== last) { last = now; redraw(); }
  }, 90);
  redraw();
}

function run(src) {
  if (!shell) return;
  shell.write(PROMPT + " " + src + "\n", YELLOW, -1);
  const out = evaluate(src);
  if (out) shell.write(out + "\n", WHITE, -1);
  shell.write("\n");
  redraw();
}

// The page, and the headless test, both need to see the machine's state
// rather than guess at it: which desktop is up, what the tasks are, which
// palette is active.  Getters, so they cannot go stale.
if (typeof window !== "undefined") {
  window.FOXY = {
    start, redraw, run, openEditor, openTutorial,
    typeText, pressKey, submitCommand, closePopup, raiseShell: () => { if (shell) { raise(shell); redraw(); } },
    get popup() { return popupBox; },
    get tasks() { return tasks; },
    get shell() { return shell; },
    get focus() { return focus; },
    get deskMode() { return deskMode; },
    get PALETTE() { return PALETTE; },
    get PACK() { return PACK; },
    DARK, STOCK, pack, px: (x, y) => buf[y * SCRW + x],
    TEXT_ON_DARK, MUTED_ON_DARK, DANGER_ON_DARK, SURFACE_ONLY,
    get violations() { return TEXT_VIOLATIONS.slice(); },
    resetViolations() { TEXT_VIOLATIONS = []; },
    FoxxyToggle, FoxxyBoot, TempleDesk, FoxxyDesk,
  };
}
