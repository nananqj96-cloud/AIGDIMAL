// ============================================================================
//  foxxyOS / FoxxyMain.HC -- the one file to load.
//
//      #include "::/Home/FoxxyMain.HC"
//
//  Loads the dark theme, the desktop, the two editors and both tutorials, then
//  puts you on the dark desktop. Everything it replaces is reversible:
//
//      FoxxyToggle;   the other desktop
//      TempleDesk;    the normal TempleOS desktop, colours and all
//      FoxxyDesk;     back to the dark one
// ============================================================================
#help_index "foxxy"

#include "FoxxyTutorials"      // generated from the tested tables
#include "FoxxyTheme"
#include "FoxxyEditors"
#include "FoxxyDesk"

// Two aliases so the menu, the taskbar and the tutorials all agree on names.
public U0 FoxxyAbout()
{
  PopUpOk("foxxyOS\n"
          "the dark edition of TempleOS\n\n"
          "pfox  -- the language that cannot crash this machine\n"
          "HolyC -- the language this machine is written in\n\n"
          "F1 in either editor opens its tutorial.\n"
          "F2 in either editor switches language.\n"
          "F12 anywhere switches desktop.");
}

FoxxyDesk;
