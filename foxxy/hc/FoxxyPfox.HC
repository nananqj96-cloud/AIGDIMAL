// ============================================================================
//  foxxyOS / FoxxyPfox.HC -- the pfox interpreter, in HolyC.
//
//  This is the piece that makes PFoxEd a real editor instead of a shell. It is
//  the same language the C++ tests prove (58 checks) and the same error
//  sentences, because the words come from pfox/words.h via the generated table
//  -- if the OS ever disagreed with the compiler, the build would fail.
//
//  Design, and why it differs from HolyC:
//
//    pfox programs are HELD IN A STRUCT and DRAWN, not compiled to machine
//    code and jumped into. A beginner's mistake is therefore a sentence in the
//    status bar, not a dead machine. That is the whole reason pfox exists next
//    to HolyC, and it is enforced here by construction: there is no call to a
//    program's own code anywhere in this file.
// ============================================================================
#help_index "foxxy/pfox"

#define PFOX_MAXWIN  16
#define PFOX_MAXWID  24
#define PFOX_MAXPOP   8
#define PFOX_MAXTXT 128

public class CPfoxAction
{
  I64 kind;                     // 0 popup, 1 custompopup, 2 close, 3 run
  I64 popup;
  U8  label[64];
};
public class CPfoxWidget
{
  U8  kind[12];
  U8  name[32];
  U8  text[PFOX_MAXTXT];
  U8  src[64];
  I64 x,y,w,h;
  I64 line;
  I64 act_n;
  CPfoxAction acts[4];
};
public class CPfoxWindow
{
  U8  name[32];
  U8  title[64];
  I64 w,h,x,y;
  I64 line;
  I64 wid_n;
  CPfoxWidget wids[PFOX_MAXWID];
};
public class CPfoxPopup
{
  U8  title[64];
  U8  text[PFOX_MAXTXT];
  I64 line;
};
public class CPfoxProg
{
  I64 ok;                       // 0 = has errors
  I64 err_line;
  U8  err_msg[PFOX_MAXTXT];
  I64 win_n;
  CPfoxWindow wins[PFOX_MAXWIN];
  I64 pop_n;
  CPfoxPopup pops[PFOX_MAXPOP];
};

// ---- character classes -----------------------------------------------------
// TempleOS has ToUpper but no Letter() or Digit(), so pfox brings its own.
// Self-contained on purpose: nothing here assumes a C library.
U0 PfoxIsLetter(I64 c)
{
  return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';
}
U0 PfoxIsDigit(I64 c)
{
  return c>='0' && c<='9';
}

// ---- small string helpers --------------------------------------------------
U0 PfoxCopy(U8 *dst,I64 cap,U8 *src,I64 n=-1)
{//A bounded copy. Every field in the model has a fixed size, so an over-long
 //line in a program truncates instead of walking off the heap.
  I64 i=0;
  if (n<0) while (src[i] && i<cap-1) { dst[i]=src[i]; i++; }
  else     while (src[i] && i<cap-1 && i<n) { dst[i]=src[i]; i++; }
  dst[i]=0;
}

I64 PfoxFindWord(U8 *list,I64 count,U8 *w,I64 n)
{//Index of w in a \0 separated list, or -1.
  I64 i=0,k,j;
  for (k=0;k<count;k++) {
    for (j=0;j<n && w[j] && list[i+j];j++)
      if (ToUpper(w[j])!=ToUpper(list[i+j])) break;
    if (j==n && !list[i+j]) return k;
    while (list[i]) i++;
    i++;
  }
  return -1;
}

I64 PfoxNum(U8 *s)
{//Digits only, optionally negative. "abc" is 0, which is what a layout wants.
  I64 neg=0,n=0;
  if (*s=='-') { neg=1; s++; }
  while (PfoxIsDigit(*s)) { n=n*10+(*s-'0'); s++; }
  return neg ? -n : n;
}

I64 PfoxStrcmp(U8 *a,U8 *b)
{
  while (*a && *a==*b) { a++; b++; }
  return *a-*b;
}

// ---- the parser ------------------------------------------------------------
// One pass, line by line, exactly like the C++ compiler. The frame stack is an
// array rather than a linked list so there is no allocation at all: a program
// cannot make the interpreter run out of memory.
public I64 pfox_ind[16],pfox_win[16],pfox_wid[16],pfox_pop[16],pfox_depth;

U0 PfoxErr(CPfoxProg *p,I64 line,U8 *fmt,...)
{//The first error wins, because that is the one the user has to fix.
  U8 *s=StrPrintJoin(NULL,fmt,argc,argv);
  if (p->ok) {
    p->ok=0;
    p->err_line=line;
    PfoxCopy(p->err_msg,PFOX_MAXTXT,s);
  }
  Free(s);
}

I64 PfoxLineIndent(U8 *l)
{//A tab counts as two spaces, because a beginner will use both.
  I64 n=0;
  while (*l==' ' || *l=='\t') { n += (*l++=='\t') ? 2 : 1; }
  return n;
}

U8 *PfoxTrim(U8 *s)
{
  while (*s==' ' || *s=='\t') s++;
  return s;
}

I64 PfoxWordLen(U8 *s)
{//length of the run of letters/digits/underscore/dash
  I64 n=0;
  while (s[n] && (PfoxIsLetter(s[n]) || PfoxIsDigit(s[n]) || s[n]=='-')) n++;
  return n;
}

I64 PfoxFindWin(CPfoxProg *p,U8 *name,I64 n)
{
  I64 i;
  for (i=0;i<p->win_n;i++) {
    if (!StrNCmp(p->wins[i].name,name,n) && !p->wins[i].name[n]) return i;
  }
  return -1;
}

U0 PfoxParse(CPfoxProg *p,U8 *src)
{//Compile the whole document. Called on every keystroke by PFoxEd.
  MemSet(p,0,sizeof(CPfoxProg));
  p->ok=1;
  pfox_depth=0;
  if (!src || !*src) {
    PfoxErr(p,1,"this program is empty. start with   createwindow name:hello");
    return;
  }

  I64 line=0;
  U8 *cur=src;
  U8 buf[256];
  while (*cur) {
    line++;
    // one line, without its newline
    I64 n=0;
    while (cur[n] && cur[n]!='\n' && n<250) { buf[n]=cur[n]; n++; }
    buf[n]=0;
    U8 *raw=buf;
    U8 *s=PfoxTrim(raw);
    I64 ind=PfoxLineIndent(raw);

    if (!*s || *s=='#') goto next;

    // pop frames this line has dedented out of
    while (pfox_depth && ind<=pfox_ind[pfox_depth-1]) pfox_depth--;

    {
      I64 win = pfox_depth ? pfox_win[pfox_depth-1] : -1;
      I64 wid = pfox_depth ? pfox_wid[pfox_depth-1] : -1;
      I64 pop = pfox_depth ? pfox_pop[pfox_depth-1] : -1;

      I64 wl=PfoxWordLen(s);
      U8 word[32];
      PfoxCopy(word,sizeof(word),s,wl);
      U8 *rest=PfoxTrim(s+wl);
      if (*rest==':' || *rest=='=') rest=PfoxTrim(rest+1);

      // ---- custompopupcontent:name = "..." ---------------------------
      if (!PfoxStrcmp(word,"custompopupcontent")) {
        if (pop<0) { PfoxErr(p,line,"custompopupcontent goes under   ifclick:custompopup"); goto next; }
        I64 kl=PfoxWordLen(rest);
        if (!kl) { PfoxErr(p,line,"write   custompopupcontent:name = \"my popup\""); goto next; }
        U8 key[32];
        PfoxCopy(key,sizeof(key),rest,kl);
        U8 *val=PfoxTrim(rest+kl);
        if (*val==':' || *val=='=') val=PfoxTrim(val+1);
        // strip the quotes
        if (*val=='"') {
          val++;
          I64 vl=0; while (val[vl] && val[vl]!='"') vl++;
          if (!PfoxStrcmp(key,"name") || !PfoxStrcmp(key,"title"))
            PfoxCopy(p->pops[pop].title,sizeof(p->pops[pop].title),val,vl);
          else if (!PfoxStrcmp(key,"insidetext") || !PfoxStrcmp(key,"text"))
            PfoxCopy(p->pops[pop].text,sizeof(p->pops[pop].text),val,vl);
          else
            PfoxErr(p,line,"custom popups can have name and insidetext, not \"%s\"",key);
        }
        goto next;
      }

      // ---- createwindow name:x [w:n h:n] -----------------------------
      if (!PfoxStrcmp(word,"createwindow")) {
        if (p->win_n>=PFOX_MAXWIN) { PfoxErr(p,line,"too many windows (the limit is 16)"); goto next; }
        CPfoxWindow *w=&p->wins[p->win_n];
        w->line=line; w->w=320; w->h=200; w->x=-1; w->y=-1;
        I64 named=0;
        // walk the attribute pairs
        U8 *a=rest;
        while (*a) {
          I64 kl=PfoxWordLen(a);
          if (!kl) { a++; continue; }
          U8 key[32]; PfoxCopy(key,sizeof(key),a,kl);
          U8 *v=PfoxTrim(a+kl);
          if (*v==':' || *v=='=') v=PfoxTrim(v+1);
          I64 vl=0;
          if (*v=='"') { v++; while (v[vl] && v[vl]!='"') vl++; }
          else vl=PfoxWordLen(v);
          if (!PfoxStrcmp(key,"name")) { PfoxCopy(w->name,sizeof(w->name),v,vl); PfoxCopy(w->title,sizeof(w->title),v,vl); named=1; }
          else if (!PfoxStrcmp(key,"title"))  PfoxCopy(w->title,sizeof(w->title),v,vl);
          else if (!PfoxStrcmp(key,"w"))      w->w=PfoxNum(v);
          else if (!PfoxStrcmp(key,"h"))      w->h=PfoxNum(v);
          else if (!PfoxStrcmp(key,"x"))      w->x=PfoxNum(v);
          else if (!PfoxStrcmp(key,"y"))      w->y=PfoxNum(v);
          a = v+vl;
          if (*a=='"') a++;
          while (*a && *a!=' ' && *a!='\t') a++;
        }
        if (!named) { PfoxErr(p,line,"a window needs a name -- write   createwindow name:test"); goto next; }
        if (PfoxFindWin(p,w->name,StrLen(w->name))>=0) {
          PfoxErr(p,line,"there is already a window called \"%s\"",w->name); goto next;
        }
        if (w->w<120) w->w=120;
        if (w->h<60)  w->h=60;
        p->win_n++;
        pfox_ind[pfox_depth]=ind;
        pfox_win[pfox_depth]=p->win_n-1;
        pfox_wid[pfox_depth]=-1;
        pfox_pop[pfox_depth]=-1;
        pfox_depth++;
        goto next;
      }

      // ---- inside:<window> [kind=name] -------------------------------
      if (!PfoxStrcmp(word,"inside")) {
        if (!*rest) { PfoxErr(p,line,"write   inside:<window name> <kind>=<name>"); goto next; }
        I64 nl=0;
        while (rest[nl] && rest[nl]!=' ' && rest[nl]!='\t') nl++;
        U8 wname[32]; PfoxCopy(wname,sizeof(wname),rest,nl);
        I64 wi=PfoxFindWin(p,wname,nl);
        if (wi<0) { PfoxErr(p,line,"there is no window called \"%s\" yet -- create it on the line above",wname); goto next; }
        U8 *spec=PfoxTrim(rest+nl);
        if (!*spec) {
          pfox_ind[pfox_depth]=ind; pfox_win[pfox_depth]=wi;
          pfox_wid[pfox_depth]=-1; pfox_pop[pfox_depth]=-1; pfox_depth++;
          goto next;
        }
        // the widget spec, and any properties after it on the same line
        CPfoxWindow *w=&p->wins[wi];
        if (w->wid_n>=PFOX_MAXWID) { PfoxErr(p,line,"too many widgets in \"%s\"",wname); goto next; }
        CPfoxWidget *g=&w->wids[w->wid_n];
        MemSet(g,0,sizeof(CPfoxWidget));
        g->line=line;
        I64 kl=PfoxWordLen(spec);
        U8 kind[12]; PfoxCopy(kind,sizeof(kind),spec,kl);
        U8 *v=PfoxTrim(spec+kl);
        if (*v==':' || *v=='=') v=PfoxTrim(v+1);
        I64 vl=PfoxWordLen(v);
        I64 kidx=PfoxFindWord(pfox_wid,pfox_wid_n,kind,kl);
        if (kidx<0) {
          PfoxErr(p,line,"\"%s\" is not a thing you can put in a window. try button, label, textbox, image, video or 3d",kind);
          goto next;
        }
        PfoxCopy(g->kind,sizeof(g->kind),kind,kl);
        PfoxCopy(g->name,sizeof(g->name),v,vl);
        PfoxCopy(g->text,sizeof(g->text),v,vl);
        if (kidx>=3) PfoxCopy(g->src,sizeof(g->src),v,vl);      // image, video, 3d
        if (!g->name[0]) { PfoxErr(p,line,"give it a name -- write   %s=test",kind); goto next; }
        w->wid_n++;
        pfox_ind[pfox_depth]=ind; pfox_win[pfox_depth]=wi;
        pfox_wid[pfox_depth]=w->wid_n-1; pfox_pop[pfox_depth]=-1; pfox_depth++;
        goto next;
      }

      // ---- ifclick:popup|custompopup|close|run ------------------------
      if (!PfoxStrcmp(word,"ifclick")) {
        if (wid<0) { PfoxErr(p,line,"ifclick goes under a button, so:  button=test then ifclick:popup"); goto next; }
        CPfoxWindow *w=&p->wins[win];
        CPfoxWidget *g=&w->wids[wid];
        if (g->act_n>=4) goto next;
        CPfoxAction *act=&g->acts[g->act_n];
        if (!PfoxStrcmp(rest,"popup"))            { act->kind=0; }
        else if (!PfoxStrcmp(rest,"custompopup") ||
                 !PfoxStrcmp(rest,"custom"))      {
          if (p->pop_n>=PFOX_MAXPOP) { PfoxErr(p,line,"too many popups (the limit is 8)"); goto next; }
          act->kind=1;
          act->popup=p->pop_n;
          p->pops[p->pop_n].line=line;
          PfoxCopy(p->pops[p->pop_n].title,sizeof(p->pops[p->pop_n].title),g->name);
          p->pop_n++;
          g->act_n++;
          pfox_ind[pfox_depth]=ind; pfox_win[pfox_depth]=win;
          pfox_wid[pfox_depth]=wid; pfox_pop[pfox_depth]=act->popup; pfox_depth++;
          goto next;
        }
        else if (!PfoxStrcmp(rest,"close"))       { act->kind=2; }
        else if (!StrNCmp(rest,"run",3))          {
          act->kind=3;
          PfoxCopy(act->label,sizeof(act->label),PfoxTrim(rest+3));
        }
        else {
          PfoxErr(p,line,"ifclick can be popup, custompopup, close or run <file> -- not \"%s\"",rest);
          goto next;
        }
        g->act_n++;
        goto next;
      }

      // ---- a bare property line under a widget -----------------------
      {
        I64 pi=PfoxFindWord(pfox_prop,pfox_prop_n,word,wl);
        if (pi>=0 && wid>=0) {
          CPfoxWidget *g=&p->wins[win].wids[wid];
          if (!PfoxStrcmp(word,"text"))      PfoxCopy(g->text,sizeof(g->text),rest);
          else if (!PfoxStrcmp(word,"src"))  PfoxCopy(g->src,sizeof(g->src),rest);
          else if (!PfoxStrcmp(word,"at"))   g->x=PfoxNum(rest), g->y=Str2I64(StrFind(rest,',') ? StrFind(rest,',')+1 : rest);
          else if (!PfoxStrcmp(word,"size")) g->w=PfoxNum(rest), g->h=Str2I64(StrFind(rest,',') ? StrFind(rest,',')+1 : rest);
          else if (!PfoxStrcmp(word,"w"))    g->w=PfoxNum(rest);
          else if (!PfoxStrcmp(word,"h"))    g->h=PfoxNum(rest);
          else if (!PfoxStrcmp(word,"x"))    g->x=PfoxNum(rest);
          else if (!PfoxStrcmp(word,"y"))    g->y=PfoxNum(rest);
          else if (!PfoxStrcmp(word,"name") || !PfoxStrcmp(word,"title") ||
                   !PfoxStrcmp(word,"insidetext"))
            PfoxErr(p,line,"%s: is for a window or a popup, not a widget",word);
          goto next;
        }
      }

      // ---- nothing else is a word we know ----------------------------
      if (win>=0 && wid<0 && *s!=' ')
        PfoxErr(p,line,"foxxy does not know the word \"%s\".  press F1 in the editor for the whole list.",s);
      else
        PfoxErr(p,line,"foxxy does not know the word \"%s\"",s);
    }
next:
    cur += n;
    while (*cur=='\r') cur++;
    if (*cur=='\n') cur++;
  }
}

// ---- what a click does -----------------------------------------------------
// The same four actions the C++ tests assert, driving the system's real dialogs.
public U0 PfoxClick(CPfoxProg *p,I64 win,I64 wid)
{
  if (win<0 || win>=p->win_n) return;
  CPfoxWindow *w=&p->wins[win];
  if (wid<0 || wid>=w->wid_n) return;
  CPfoxWidget *g=&w->wids[wid];
  if (!g->act_n) {
    PopUpOk("you clicked \"%s\", and nothing happens yet --\n\n"
            "put   ifclick:popup   under it.",g->name);
    return;
  }
  CPfoxAction *a=&g->acts[0];
  switch (a->kind) {
    case 0: PopUpOk("you clicked \"%s\".",g->name); break;
    case 1:
      if (a->popup>=0 && a->popup<p->pop_n)
        PopUpOk("%s\n\n%s",p->pops[a->popup].title,p->pops[a->popup].text);
      break;
    case 2:
      // "close" is handled by the caller, which owns the window task
      break;
    case 3:
      PFoxEd(a->label);
      break;
  }
}

public I64 PfoxWantsClose(CPfoxProg *p,I64 win,I64 wid)
{//TRUE if the clicked widget's action is close. Kept separate from PfoxClick
 //because only the editor knows which task to kill.
  if (win<0 || win>=p->win_n) return FALSE;
  CPfoxWindow *w=&p->wins[win];
  if (wid<0 || wid>=w->wid_n) return FALSE;
  CPfoxWidget *g=&w->wids[wid];
  return g->act_n && g->acts[0].kind==2;
}

// ---- compiling a document for the status bar -------------------------------
// PFoxEd calls this on every keystroke. One pass over a few hundred lines is
// nothing, so there is no need for a timer or a dirty flag.
public CPfoxProg pfox_prog;

public I64 PFoxCompile(U8 *src)
{//Returns TRUE and fills pfox_prog. The status bar reads pfox_prog.
  PfoxParse(&pfox_prog,src);
  return pfox_prog.ok;
}

public U8 *PFoxStatus()
{//One sentence, ready to draw, exactly like the C++ editor's status bar.
  if (!pfox_prog.ok) {
    U8 *s0=MStrPrint("LINE %d   %s",pfox_prog.err_line,pfox_prog.err_msg);
    U8 *res=StrNew(s0);
    Free(s0);
    return res;
  }
  I64 wid=0,i;
  for (i=0;i<pfox_prog.win_n;i++) wid+=pfox_prog.wins[i].wid_n;
  return MStrPrint("OK  %d WINDOW%s  %d WIDGET%s",
                   pfox_prog.win_n,pfox_prog.win_n==1?"":"S",
                   wid,wid==1?"":"S");
}

// ---- running a program -----------------------------------------------------
// PFoxEd's F5 calls this. Every window the program declares becomes an ordinary
// TempleOS task; the widgets are drawn from the parsed data and a click is
// matched back to a widget by geometry. No pfox code is ever executed, which is
// why the parity checker can assert that this file contains no indirect call.

U0 PfoxWinTask(U8 *data)
{//data is one window of one program, packed by PfoxRun.
  I64 win=data[0],wid;
  U8 *src=MStrPrint("%s",data+1);
  CPfoxProg p;
  Free(data);
  PfoxParse(&p,src);
  Free(src);
  if (!p.ok) Exit;                     // it compiled to run, so this cannot fire
  if (win<0 || win>=p.win_n) Exit;
  CPfoxWindow *w=&p.wins[win];
  Fs->pix_width =w->w>0?w->w:320;
  Fs->pix_height=w->h>0?w->h:200;
  StrCpy(Fs->task_title,w->title[0]?w->title:w->name);

  U8  *label[PFOX_MAXWID];
  I64  lx[PFOX_MAXWID],ly[PFOX_MAXWID],lw[PFOX_MAXWID],lh[PFOX_MAXWID];
  U8  *kind[PFOX_MAXWID];
  // lay the widgets out once: declared positions, or a column of rows
  for (wid=0;wid<w->wid_n;wid++) {
    CPfoxWidget *g=&w->wids[wid];
    kind[wid]=g->kind;
    label[wid]=g->text;
    lx[wid]=g->x<=0 ? 8 : g->x;
    ly[wid]=g->y<=0 ? 10+wid*32 : g->y;
    lw[wid]=g->w>0 ? g->w : Fs->pix_width-16;
    lh[wid]=g->h>0 ? g->h : 22;
  }

  // clicks belong to the widgets, not to the window manager
  Fs->win_inhibit=WIF_SELF_MS_L|WIF_SELF_MS_R;
  I64 a1,a2,code;
  while (TRUE) {
    CDC *dc=Fs->draw_it;
    dc->color=BLACK;
    GrRect(dc,0,0,Fs->pix_width,Fs->pix_height);
    for (wid=0;wid<w->wid_n;wid++) {
      CPfoxWidget *g=&w->wids[wid];
      if (!PfoxStrcmp(kind[wid],"button")) {
        dc->color=DKGRAY;
        GrRect(dc,lx[wid],ly[wid],lw[wid],lh[wid]);
        FoxText(dc,lx[wid]+6,ly[wid]+7,YELLOW,"%s",label[wid]);
      } else if (!PfoxStrcmp(kind[wid],"label") ||
                 !PfoxStrcmp(kind[wid],"text")) {
        FoxText(dc,lx[wid],ly[wid],WHITE,"%s",label[wid]);
      } else if (!PfoxStrcmp(kind[wid],"textbox")) {
        dc->color=LTCYAN;
        GrRect(dc,lx[wid],ly[wid],lw[wid],lh[wid]);
        FoxText(dc,lx[wid]+4,ly[wid]+6,LTCYAN,"%s",label[wid]);
      } else if (!PfoxStrcmp(kind[wid],"image")) {
        FoxText(dc,lx[wid],ly[wid]+4,GREEN,"[image] %s",label[wid]);
      } else if (!PfoxStrcmp(kind[wid],"video")) {
        FoxText(dc,lx[wid],ly[wid]+4,GREEN,"[video] %s",label[wid]);
      } else if (!PfoxStrcmp(kind[wid],"3d")) {
        FoxText(dc,lx[wid],ly[wid]+4,GREEN,"[3d] %s",label[wid]);
      }
      if (!g->act_n)
        FoxText(dc,lx[wid]+lw[wid]-10,ly[wid]+7,LTCYAN,">");
    }
    Refresh;

    // the mask drops MSG_NULL, so this waits: there is nothing else to do
    code=GetMsg(&a1,&a2,~(1<<MSG_NULL));
    if (code==MSG_MS_L_DOWN) {
      for (wid=0;wid<w->wid_n;wid++)
        if (a1>=lx[wid] && a1<lx[wid]+lw[wid] &&
            a2>=ly[wid] && a2<ly[wid]+lh[wid]) {
          if (PfoxWantsClose(&p,win,wid)) Exit;
          PfoxClick(&p,win,wid);
          break;
        }
    }
    if (code==MSG_KEY_DOWN && (a1==CH_ESC || a1==SC_F2)) Exit;
  }
}

public U0 PFoxRun(U8 *src)
{//Draw every window the program declares. Refuses to run a program with errors.
  CPfoxProg p;
  PfoxParse(&p,src);
  if (!p.ok) { PopUpOk("fix line %d first:\n\n%s",p.err_line,p.err_msg); return; }
  if (!p.win_n) { PopUpOk("this program has no windows:\n\n"
                          "add   createwindow name:test"); return; }
  I64 i;
  for (i=0;i<p.win_n;i++) {
    U8 *packed=MAlloc(StrLen(src)+2);
    packed[0]=i;                     // which window this task draws
    StrCpy(packed+1,src);            // the whole program, so actions work
    Spawn(&PfoxWinTask,packed,p.wins[i].name);
  }
}
