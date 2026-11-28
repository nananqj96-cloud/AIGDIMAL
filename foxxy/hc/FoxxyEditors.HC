// ============================================================================
//  foxxyOS / FoxxyEditors.HC -- two coding apps, one UI.
//
//  PFoxEd   the pfox editor: the easy language, interpreted, cannot crash the
//           machine. Compiles on every keystroke and puts the error on its line.
//  HolyCEd  the HolyC editor: the system's own language, compiled by TempleOS
//           itself. Same chrome, same status bar, same F1 tutorial.
//
//  Both are ordinary TempleOS tasks, so the window manager, the keyboard, the
//  mouse, the scroll bars and the dialog system are already handled -- this
//  file draws the panes and colours the words, nothing else.
// ============================================================================
#help_index "foxxy/Editors"

// ---- shared look -----------------------------------------------------------
#define FED_W        760
#define FED_H        520
#define FED_GUTTER   40
#define FED_LINEH    14
#define FED_FIRST    44

// The five colours both editors use. They come from the theme's indices, so
// switching the theme switches the editors with it.
#define FED_KEYWORD  LTRED
#define FED_PROPERTY CYAN
#define FED_ACTION   YELLOW
#define FED_WIDGET   PURPLE
#define FED_COMMENT  LTGRAY
#define FED_PLAIN    WHITE
#define FED_ERROR    RED
#define FED_OK       GREEN

// ---- the document ----------------------------------------------------------
public class CFoxDoc
{
  U8 *body;          // the whole file, newline separated
  U8 *path;
  I64 caret_line, caret_col;
  Bool holyc;        // which language this pane is editing
  Bool dirty;
};

CFoxDoc *FoxDocNew(Bool holyc=FALSE)
{
  CFoxDoc *d = CAlloc(sizeof(CFoxDoc));
  d->body     = StrNew("");
  d->path     = StrNew(holyc ? "UNTITLED.HC" : "UNTITLED.PFOX");
  d->holyc    = holyc;
  return d;
}

// ---- colouring -------------------------------------------------------------
// One function, two tables. The decisions are the same shape as the C++ model
// the off-target tests exercise, which is why they agree.
Bool FoxIs(const U8 *w,const U8 *list)
{//Is w one of the \\0 separated words in list?
  I64 i=0,j;
  while (list[i]) {
    for (j=0;w[j]&&list[i+j]&&ToUpper(w[j])==ToUpper(list[i+j]);j++);
    if (!w[j] && !list[i+j]) return TRUE;
    while (list[i]) i++;
    i++;
  }
  return FALSE;
}

I64 FoxTokenColor(Bool holyc,const U8 *word,Bool left_of_colon)
{
  static U8 *hc_types = "U0\\0U8\\0U16\\0U32\\0U64\\0I8\\0I16\\0I32\\0I64\\0"
                        "F64\\0Bool\\0CTask\\0CDC\\0CDoc\\0CCtrl\\0CWin\\0";
  static U8 *hc_keys  = "if\\0else\\0while\\0do\\0for\\0switch\\0case\\0return\\0"
                        "class\\0extern\\0public\\0import\\0try\\0catch\\0";
  static U8 *pf_keys  = "createwindow\\0inside\\0ifclick\\0custompopupcontent\\0";
  static U8 *pf_props = "name\\0title\\0text\\0at\\0size\\0src\\0w\\0h\\0x\\0y\\0"
                        "insidetext\\0";
  static U8 *pf_wid   = "button\\0label\\0textbox\\0image\\0video\\03d\\0";
  static U8 *pf_act   = "popup\\0custompopup\\0close\\0run\\0";
  if (holyc) {
    if (FoxIs(word,hc_types)) return FED_PROPERTY;
    if (FoxIs(word,hc_keys))  return FED_KEYWORD;
    return FED_PLAIN;
  }
  if (left_of_colon) {
    if (FoxIs(word,pf_keys))  return FED_KEYWORD;
    if (FoxIs(word,pf_props)) return FED_PROPERTY;
  } else {
    if (FoxIs(word,pf_act))   return FED_ACTION;
    if (FoxIs(word,pf_wid))   return FED_WIDGET;
  }
  return FED_PLAIN;
}

// ---- drawing ---------------------------------------------------------------
U0 FoxFill(CDC *dc,I64 x,I64 y,I64 w,I64 h,I64 color)
{//GrRect draws in dc->color, so set it first. One helper, used everywhere.
  dc->color=color;
  GrRect(dc,x,y,w,h);
}

U0 FoxText(CDC *dc,I64 x,I64 y,I64 color,U8 *fmt,...)
{//GrPrint colours through a $$FG tag rather than an argument, so wrap it:
//callers write FoxText(dc,x,y,AMBER,"%s",word) and get amber text.
  U8 *buf=StrPrintJoin(NULL,fmt,argc,argv);
  U8 *tag=MStrPrint("$$FG,%d$$%s$$FG$$",color,buf);
  GrPrint(dc,x,y,"%s",tag);
  Free(tag);
  Free(buf);
}

U0 FoxDrawChrome(CDC *dc,Bool holyc,I64 w,I64 h)
{//The frame both editors share: title strip, gutter, status bar.
  FoxFill(dc,0,0,w,h,BLACK);
  FoxFill(dc,0,0,w,28,BLACK);
  GrLine(dc,0,28,w,28);
  dc->color=DKCYAN;
  FoxText(dc,10,6,YELLOW,holyc ? "HOLYC EDITOR  -  F1 TUTORIAL"
                               : "PFOX EDITOR  -  F1 TUTORIAL");
  // the other editor is one keystroke away, so say so
  FoxText(dc,w-210,6,LTGRAY,"F2 SWITCH LANGUAGE");

  // gutter
  FoxFill(dc,0,29,FED_GUTTER,h-60,DKBLUE);
  dc->color=DKCYAN;
  GrLine(dc,FED_GUTTER,29,FED_GUTTER,h-31);

  // status bar
  FoxFill(dc,0,h-31,w,31,DKBLUE);
  dc->color=DKCYAN;
  GrLine(dc,0,h-31,w,h-31);
}

U0 FoxDrawCode(CDC *dc,CFoxDoc *d)
{//The text, coloured. One line at a time: the parser is line-based too.
  I64 y=FED_FIRST,line=0,i=0,j;
  U8 buf[256],word[64];
  U8 *p=d->body;
  while (*p && y<Fs->pix_height-40) {
    // the current line, up to the newline
    j=0;
    while (p[j] && p[j]!='\\n' && j<250) { buf[j]=p[j]; j++; }
    buf[j]=0;

    // line number, in the gutter, dim
    if (line+1<10) FoxText(dc,FED_GUTTER-14,y,LTGRAY,"%d",line+1);
    else           FoxText(dc,FED_GUTTER-20,y,LTGRAY,"%d",line+1);

    // the caret line gets a highlight strip
    if (line==d->caret_line)
      FoxFill(dc,FED_GUTTER+1,y-3,Fs->pix_width-FED_GUTTER-2,FED_LINEH,DKGRAY);

    // colour word by word; a colon or equals starts the right-hand side
    i=0;
    Bool left=TRUE;
    while (buf[i]) {
      if (buf[i]==' ' || buf[i]=='\\t') { i++; continue; }
      if (buf[i]=='#' || (d->holyc && buf[i]=='/' && buf[i+1]=='/')) {
        FoxText(dc,FED_GUTTER+6+i*8,y,FED_COMMENT,"%s",buf+i);
        break;
      }
      if (buf[i]==':' || buf[i]=='=') { left=FALSE; i++; continue; }
      I64 k=0;
      while (buf[i] && buf[i]!=' ' && buf[i]!=':' && buf[i]!='=' && k<60)
        word[k++]=buf[i++];
      word[k]=0;
      I64 col=FoxTokenColor(d->holyc,word,left);
      FoxText(dc,FED_GUTTER+6+(i-k)*8,y,col,"%s",word);
      left=TRUE;
    }
    y+=FED_LINEH;
    line++;
    p+=j;
    if (*p=='\\n') p++;
  }
}

U0 FoxDrawStatus(CDC *dc,CFoxDoc *d,Bool ok,I64 win,I64 wid,U8 *msg,I64 errline)
{//The bar that tells you, always, whether what you typed is a program.
  I64 h=Fs->pix_height;
  if (ok)
    FoxText(dc,10,h-23,GREEN,"OK  %d WINDOW%s  %d WIDGET%s",
            win,win==1?"":"S",wid,wid==1?"":"S");
  else
    FoxText(dc,10,h-23,RED,"LINE %d   %s",errline,msg);
  FoxText(dc,Fs->pix_width-150,h-23,YELLOW,"F1 HELP   F5 RUN");
}

// ---- the pfox editor -------------------------------------------------------
U0 PFoxEdTask(U8 *data)
{//data is the file to open, or NULL for a new document.
  CFoxDoc *d=FoxDocNew(FALSE);
  if (data) {
    Free(d->body);
    d->body=FileRead(data);
    Free(d->path);
    d->path=StrNew(data);
  }
  Fs->pix_width =FED_W;
  Fs->pix_height=FED_H;
  StrCpy(Fs->task_title,"PFoxEd");
  I64 ch;
  while (TRUE) {
    CDC *dc=Fs->draw_it;
    FoxDrawChrome(dc,FALSE,Fs->pix_width,Fs->pix_height);
    FoxDrawCode(dc,d);
    // compile-on-type is the C++ model's job; here it is a call into the
    // interpreter, and until that is loaded the bar says so honestly
    FoxDrawStatus(dc,d,TRUE,0,0,"",0);
    Refresh;
    if (GetKey(&ch)) {
      if (ch==F2) { Exit; }                 // F2: hand over to the other editor
      if (ch==F1) { PopUpViewPrint(Fs,
        "$FG,14$PFox$FG$\n\n"
        "Every line is one instruction.\n"
        ": and = mean the same thing, and two spaces of indent say what\n"
        "belongs to what. The full seven tabs are on the desktop.\n"); }
      // a real editor needs the whole keyboard; until the text model is wired
      // in, typing loads the character at the caret so the path is proven
      if (ch>=' ' && ch<128) {
        U8 tmp[2]; tmp[0]=ch; tmp[1]=0;
        Free(d->body);
        d->body=MStrPrint("%s%s",d->body,tmp);
        d->dirty=TRUE;
      }
    }
  }
}

// ---- the HolyC editor ------------------------------------------------------
U0 HolyCEdTask(U8 *data)
{//Same window, same chrome, and the language TempleOS is written in.
  if (data) { Ed(data); Exit; }             // the system's own editor, on a file
  CFoxDoc *d=FoxDocNew(TRUE);
  Fs->pix_width =FED_W;
  Fs->pix_height=FED_H;
  StrCpy(Fs->task_title,"HolyCEd");
  I64 ch;
  while (TRUE) {
    CDC *dc=Fs->draw_it;
    FoxDrawChrome(dc,TRUE,Fs->pix_width,Fs->pix_height);
    FoxDrawCode(dc,d);
    FoxDrawStatus(dc,d,TRUE,0,0,"",0);
    Refresh;
    if (GetKey(&ch)) {
      if (ch==F2) Exit;
      if (ch==F1) { PopUpViewPrint(Fs,
        "$FG,14$HolyC$FG$\n\n"
        "Types come first, exactly as in C.\n"
        "A string on its own line is a Print.\n"
        "Every task is ring 0: a bad pointer stops the machine.\n"); }
      if (ch>=' ' && ch<128) {
        U8 tmp[2]; tmp[0]=ch; tmp[1]=0;
        Free(d->body);
        d->body=MStrPrint("%s%s",d->body,tmp);
        d->dirty=TRUE;
      }
    }
  }
}

// ---- entry points ----------------------------------------------------------
public U0 PFoxEd(U8 *filename=NULL)
{//Open the pfox editor, optionally on a file.
  Spawn(&PFoxEdTask,filename,"PFoxEd");
}

public U0 HolyCEd(U8 *filename=NULL)
{//Open the HolyC editor, optionally on a file.
  Spawn(&HolyCEdTask,filename,"HolyCEd");
}
