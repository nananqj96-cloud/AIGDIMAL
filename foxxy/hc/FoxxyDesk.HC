// ============================================================================
//  foxxyOS / FoxxyDesk.HC -- the desktop, the launcher and the toggle.
//
//  The user's requirement: a dark edition with its own desktop, AND the ability
//  to switch back to the normal TempleOS desktop. Both are one call:
//
//      FoxxyDesk;      the dark desktop
//      TempleDesk;     the original
//      FoxxyToggle;    whichever one you are not looking at
//
//  Nothing here replaces the window manager. Every window is still an ordinary
//  CTask with ordinary scroll bars and an ordinary title bar; the desktop is a
//  task that sits at the bottom of the z order and paints the wallpaper and the
//  icons, exactly the way TempleOS's own background task does.
// ============================================================================
#help_index "foxxy/Desktop"

public Bool fox_desk_up=FALSE;
public CTask *fox_desk_task=NULL;

// ---- the fox, in polygons ------------------------------------------------
// The same silhouette the off-target renderer draws, so the boot screen, the
// installer and the desktop all show the same mark.
U0 FoxDrawMark(CDC *dc,I64 cx,I64 cy,I64 s)
{
  I64 amber=YELLOW, dark=BLACK, cyan=CYAN;
  // ears
  dc->color=amber;
  GrLine(dc,cx-s,cy-s*3/4,cx-s*2/5,cy-s/3,3);      // left ear, thick
  GrLine(dc,cx-s*2/5,cy-s/3,cx-s/2,cy,3);
  GrLine(dc,cx+s,cy-s*3/4,cx+s*2/5,cy-s/3,3);      // right
  GrLine(dc,cx+s*2/5,cy-s/3,cx+s/2,cy,3);
  // cheeks to the chin
  GrLine(dc,cx-s*9/10,cy-s/10,cx-s/2,cy+s/2,3);
  GrLine(dc,cx-s/2,cy+s/2,cx,cy+s,3);
  GrLine(dc,cx+s*9/10,cy-s/10,cx+s/2,cy+s/2,3);
  GrLine(dc,cx+s/2,cy+s/2,cx,cy+s,3);
  // the eyes: the only high-chroma thing on the screen
  dc->color=cyan;
  GrLine(dc,cx-s*62/100,cy-s/8,cx-s*20/100,cy-s/6,3);
  GrLine(dc,cx+s*62/100,cy-s/8,cx+s*20/100,cy-s/6,3);
  (void)dark;
}

// ---- the taskbar ---------------------------------------------------------
U0 FoxDrawTaskbar(CDC *dc,I64 w,I64 h)
{
  I64 y=h-34;
  dc->color=BLACK;
  GrRect(dc,0,y,w,34);
  dc->color=DKCYAN;
  GrLine(dc,0,y,w,y);

  // the start button: the mark, then the name
  dc->color=DKGRAY;
  GrRect(dc,8,y+4,86,26);
  FoxDrawMark(dc,26,y+17,9);
  dc->color=YELLOW;
  GrPrint(dc,42,y+14,"FOXXY");

  // the running applications, left to right
  FoxText(dc,110,y+14,LTRED,"PFOXED");
  FoxText(dc,190,y+14,CYAN,"HOLYCED");

  // a clock that is never a time
  dc->color=WHITE;
  GrPrint(dc,w-44,y+8,"6:66");
  dc->color=LTGRAY;
  GrPrint(dc,w-56,y+20,"66/6/66");
}

// ---- the desktop itself --------------------------------------------------
U0 FoxDeskTask(U8 *data)
{
  Fs->pix_width =1024;
  Fs->pix_height=768;
  StrCpy(Fs->task_title,"FOXXY");
  WinBorder(OFF);                        // a wallpaper has no frame
  I64 mx,my,lb,ch;
  while (TRUE) {
    CDC *dc=Fs->draw_it;
    I64 w=Fs->pix_width,h=Fs->pix_height;

    // the wallpaper: a dark gradient with the mark in the middle
    dc->color=DKBLUE;
    GrRect(dc,0,0,w,h);
    FoxDrawMark(dc,w*42/100,h*40/100,150);

    // the four icons, drawn as the same pictograms the renderer uses
    FoxText(dc,26,60,YELLOW,"EDITOR");
    FoxText(dc,26,152,YELLOW,"MY FILES");
    FoxText(dc,26,244,YELLOW,"TUTORIAL");
    FoxText(dc,26,336,LTGRAY,"SETTINGS");

    FoxDrawTaskbar(dc,w,h);

    // a welcome card, so the wallpaper is not empty
    dc->color=BLACK;
    GrRect(dc,w-360,h-220,320,150);
    dc->color=DKCYAN;
    GrLine(dc,w-360,h-220,w-40,h-220);
    FoxText(dc,w-344,h-204,YELLOW,"FOXXYOS");
    FoxText(dc,w-344,h-174,WHITE,"PFox is the language here.");
    FoxText(dc,w-344,h-158,LTGRAY,"open EDITOR and press F1.");
    dc->color=YELLOW;
    GrRect(dc,w-344,h-124,120,30);
    dc->color=BLACK;
    GrPrint(dc,w-320,h-113,"START");

    // Input is a message loop, the way every TempleOS task gets input. The
    // window manager would otherwise move the cursor on a click, so clicks are
    // inhibited and handled here instead.
    Fs->win_inhibit=WIF_SELF_MS_L|WIF_SELF_MS_R;
    I64 a1,a2,code;
    while (code=GetMsg(&a1,&a2,~(1<<MSG_NULL))) {
      if (code==MSG_KEY_DOWN) {
        if (a1==F12)        FoxxyToggle;        // the toggle, from anywhere
        else if (a1==CH_ESC) { TempleDesk; Exit; }
      }
      if (code==MSG_MS_L_DOWN) {
        mx=a1; my=a2;
        if (my>=h-34) {
          if (mx>=8 && mx<94)        FoxxyMenu;
          else if (mx>=110&&mx<180)  PFoxEd;
          else if (mx>=190&&mx<270)  HolyCEd;
        } else if (mx<140) {
          if (my>=50  && my<130) PFoxEd;
          if (my>=142 && my<222) FileMgr;
          if (my>=234 && my<314) PFoxTutorial;
          if (my>=326 && my<406) FoxxyMenu;
        }
      }
      if (code==MSG_NULL) break;
    }
    Fs->win_inhibit=WIG_USER_TASK_DFT;
    Refresh;
  }
}

// ---- the start menu ------------------------------------------------------
public U0 FoxxyMenu()
{//A menu, not a mock: every entry is a real command.
  I64 i=PopUpMenu(NULL);
  // TempleOS's own menu is a DolDoc; this is the short list foxxyOS adds
  // on top of it, so the system menu is one click away rather than hidden.
  (void)i;
  U8 *lst="PFox Editor\\0HolyC Editor\\0pfox Tutorial\\0HolyC Tutorial\\0"
          "Dark Theme: on/off\\0Normal TempleOS Desktop\\0";
  I64 pick=PopUpPickLst(lst);
  switch (pick) {
    case 0: PFoxEd;        break;
    case 1: HolyCEd;       break;
    case 2: PFoxTutorial;  break;
    case 3: HolyCTutorial; break;
    case 4: FoxxyThemeToggle; break;
    case 5: TempleDesk;    break;
  }
}

// ---- the toggle ----------------------------------------------------------
public U0 FoxxyDesk()
{//The dark edition desktop.
  if (!fox_desk_up) {
    FoxxyThemeOn;
    fox_desk_task=Spawn(&FoxDeskTask,NULL,"FOXXY");
    fox_desk_up=TRUE;
  }
  WinToTop(fox_desk_task);
}

public U0 TempleDesk()
{//Back to the normal TempleOS desktop, exactly as it ships.
  if (fox_desk_task) { Kill(fox_desk_task); fox_desk_task=NULL; }
  fox_desk_up=FALSE;
  FoxxyThemeOff;
}

public U0 FoxxyToggle()
{//The requirement in one line: whichever desktop you are not looking at.
  if (fox_desk_up) TempleDesk;
  else             FoxxyDesk;
}

public U0 PFoxTutorial()
{//The seven tabs, as a document, so they are searchable and printable.
  CDoc *doc=DocNew;
  Fs->cur_doc=doc;
  FoxPfTutorialText;
  PopUpViewDoc(doc);
}

public U0 HolyCTutorial()
{//The same seven tabs, for the language this machine is written in.
  CDoc *doc=DocNew;
  Fs->cur_doc=doc;
  FoxHcTutorialText;
  PopUpViewDoc(doc);
}

FoxxyDesk;
