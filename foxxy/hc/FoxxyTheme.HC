// ============================================================================
//  foxxyOS / FoxxyTheme.HC -- the dark edition, on top of TempleOS.
//
//  TempleOS's palette is 16 indices into a 6-bit-per-channel VGA DAC, so a new
//  colour is literally three bytes written to the hardware. Nothing here
//  changes the window manager, the keyboard, the mouse, the filesystem or the
//  3d renderer: they already exist and they already work.
//
//  Load with:   #include "::/Home/FoxxyTheme.HC"
//  Apply with:  FoxxyThemeOn;
//  Revert:      FoxxyThemeOff;      (the original desktop, unchanged)
// ============================================================================
#help_index "foxxy/Theme"

// A colour in TempleOS is a CBGR48: three 16-bit channels, six bytes. The VGA
// DAC is 6 bits per channel, so GrPaletteColorSet shifts right by ten. 0xFF is
// therefore full brightness and 0x63 is a 6-bit 24, which is what the mock UI
// was rendered with.
U0 FoxxySet(I64 idx,I64 r,I64 g,I64 b)
{
  CBGR48 c;
  c.r=r<<8|r;      // 8 bits -> 16 bits, so 0xFF is full
  c.g=g<<8|g;
  c.b=b<<8|b;
  GrPaletteColorSet(idx,c);
}

// The sixteen indices the system draws with. Only the ones a window actually
// uses are changed; the rest keep values that still look deliberate.
U0 FoxxyPalette()
{
  FoxxySet(BLACK,   0x14,0x16,0x1A);      // window body, charcoal
  FoxxySet(LTBLUE,  0x0B,0x0D,0x10);      // desktop, almost black
  FoxxySet(LTGREEN, 0x10,0x12,0x16);      // desktop gradient
  FoxxySet(LTCYAN,  0x33,0x38,0x3F);      // borders
  FoxxySet(LTPURPLE,0x4A,0x2A,0x5E);      // purple, lifted
  FoxxySet(PURPLE,  0x2A,0x1A,0x3A);
  FoxxySet(BROWN,   0xC0,0x70,0x20);      // amber, dim
  FoxxySet(LTGRAY,  0x8A,0x91,0x9C);
  FoxxySet(DKGRAY,  0x27,0x2B,0x33);      // raised surfaces
  FoxxySet(BLUE,    0x2A,0x3A,0x4A);      // selection
  FoxxySet(GREEN,   0x9B,0xD3,0x7F);      // "ok" in the status bar
  FoxxySet(CYAN,    0x63,0xD8,0xE8);      // the accent, and pfox properties
  FoxxySet(RED,     0xE8,0x6A,0x5C);      // errors
  FoxxySet(LTRED,   0xFF,0x6A,0x5A);
  FoxxySet(YELLOW,  0xFF,0x9E,0x3D);      // amber, full -- the brand colour
  FoxxySet(WHITE,   0xE6,0xE9,0xEF);      // body text, not pure white
}

// Remember the original sixteen so the toggle can be honest about reverting.
CBGR48 fox_saved_pal[16];
Bool fox_theme_on=FALSE;

U0 FoxxyThemeSave()
{
  I64 i;
  for (i=0;i<16;i++)
    fox_saved_pal[i]=GrPaletteColorGet(i);
}

public U0 FoxxyThemeOn()
{//Switch the desktop to the foxxyOS dark theme.
  if (!fox_theme_on) {
    FoxxyThemeSave;
    fox_theme_on=TRUE;
  }
  FoxxyPalette;
  Refresh;
}

public U0 FoxxyThemeOff()
{//Put the original TempleOS colours back exactly.
  I64 i;
  for (i=0;i<16;i++)
    GrPaletteColorSet(i,fox_saved_pal[i]);
  fox_theme_on=FALSE;
  Refresh;
}

public U0 FoxxyThemeToggle()
{//The toggle the user asked for: dark edition, or the normal desktop.
  if (fox_theme_on)
    FoxxyThemeOff;
  else
    FoxxyThemeOn;
}

FoxxyThemeOn;
