# foxxyOS — the pfox tutorial
The text below is the same text the F1 key shows inside foxxyOS, printed from the table the build verifies. If a command appears here, it is a command the language really has.
**How to read it.** Tab 1 gets you a window with a button in twenty minutes. Tabs 2 to 5 are the whole language. Tab 6 is pictures, film and 3d. Tab 7 is the reference you print.
The claim: one day of reading gets you to *intermediate* — you can build any window with buttons, labels and your own popups. Three or four evenings gets you to *master* — which for pfox means you have run out of language to learn and are limited only by what you want to make.
---

## 1. start here
*About 20 minutes. At the end you will have a window with a button that says something back.*

### a program is a list of lines
Every line does exactly one thing. There are no brackets and no semicolons. If you can describe what you want out loud, you can write it:

  createwindow name:hello

That is a whole program. Press RUN and you get a window.

### words before the colon
```
Every line starts with a word that says WHAT, then a colon, then the DETAIL:

  createwindow name:hello
  ^ the what    ^ the detail

You can use = instead of : if it feels more natural. foxxy does not mind.
```

### showing is indentation
```
A line that is indented belongs to the line above it. That is how you say "this button is inside this window":

  createwindow name:hello
    inside:hello button=ok

Two spaces is enough. A tab counts as two spaces.
```

### your first program
```
  createwindow name:hello w:400 h:300
    inside:hello label=greeting text:Welcome to foxxyOS
    inside:hello button=press
      ifclick:popup

Read it out loud: create a window called hello, 400 by 300. Inside it, put a label called greeting that says Welcome to foxxyOS. Inside it, put a button called press, and if somebody clicks it, show a popup.

If you can read that out loud, you can already write pfox.
```

## 2. windows
*Ten minutes. Windows are the boxes on the desktop.*

### making one
```
  createwindow name:app

The name is how you talk about the window later. It is one word, no spaces. Two windows cannot have the same name -- foxxy will tell you on the line where it happened.
```

### size and place
```
  createwindow name:app w:500 h:400
  createwindow name:app w:500 h:400 x:100 y:60

w: and h: are in pixels. Leave out x: and y: and the desktop places the window for you, which is usually what you want.
```

### the title
```
  createwindow name:app title:My Program

name: is for code, title: is for humans. If you only give a name, the title is the same word, capitalised by the window manager.
```

### two windows
```
  createwindow name:one w:300 h:200
  createwindow name:two w:300 h:200

Each one is its own box. They do not talk to each other unless you make them, which is the point of keeping things simple.
```

## 3. putting things in them
*Fifteen minutes. Widgets are what live inside a window.*

### the inside line
```
  createwindow name:app
  inside:app button=ok

inside: names its window on the same line. That means a widget can never land in the wrong window by accident -- the most common beginner bug in every other layout language simply cannot happen here.
```

### the six widgets
```
  inside:app button=ok        a button you can click
  inside:app label=hi        words that cannot be clicked
  inside:app textbox=name    a box you can type in
  inside:app image=p src:cat.png     a picture
  inside:app video=v src:film.avi    a film
  inside:app 3d=cube         a spinning shape

Six. That is the whole list. You can build anything out of six.
```

### changing the words
```
  inside:app label=greeting
    text:Good morning

For a label or a button, text: is what it says. The name is only for you; the text is what the person sees.
```

### where it sits
```
  inside:app button=ok
    at:20,40
    size:120,30

at: is x,y in pixels from the top-left corner of the window. size: is width,height. Leave them out and widgets stack themselves neatly, which is fine for a first program.
```

## 4. making it do something
*Ten minutes. This is the tab that makes your programs real.*

### ifclick
```
  inside:app button=ok
    ifclick:popup

ifclick goes UNDER a button, because it is a thing that button does. It is the only trigger in pfox, and it covers everything.
```

### the four things it can do
```
  ifclick:popup          show a simple popup
  ifclick:custompopup    show the popup you wrote yourself
  ifclick:close          close the window
  ifclick:run other     open another program

run takes a program name, so  ifclick:run menu  opens menu.pfox.
```

### a program that closes itself
```
  createwindow name:app w:300 h:200
    inside:app label=hi text:click the button
    inside:app button=bye
      ifclick:close

Four lines and it is a usable program.
```

## 5. your own popups
*Fifteen minutes. This is the part that impresses people.*

### the shape of it
```
  ifclick:custompopup
    custompopupcontent:name = "Saved"
    custompopupcontent:insidetext = "Your file was saved."

custompopupcontent lines go under the ifclick that raises them, indented one more step. name is the heading, insidetext is the message.
```

### the full example
```
  createwindow name:test
    inside:test button=test
      ifclick:custompopup
        custompopupcontent:name = "test popup"
        custompopupcontent:insidetext = "this is text from the custom popups inside."

Run it, click test, and your own popup appears.
```

### quotes
```
Put the words in quotes when they contain spaces. Letters, numbers and full stops are all fine inside quotes. To put a quote inside a quote, write \" like this:

  custompopupcontent:insidetext = "he said \"hello\""
```

### two popups, one window
Each button gets its own ifclick:custompopup block. They do not interfere. Give them different names so you can tell them apart in the error messages.

## 6. pictures, film and 3d
*Twenty minutes. The parts that make people say oh.*

### a picture
```
  createwindow name:show w:640 h:480
    inside:show image=photo src:cat.png
      at:0,0
      size:640,480

src: is the file. Put it in the same folder as your .pfox and it will just work.
```

### a film
```
  inside:show video=clip src:film.avi
    at:0,0
    size:640,360

Be clear about what this is today: the video widget draws a titled frame with the file name in it, and tells you the file it would play. A decoder is a separate piece of work and is not claimed here. Everything around it -- the window, the layout, the buttons, the dialog -- is real.
```

### a spinning shape
```
  inside:show 3d=spinner
    at:20,380
    size:200,90

Same honesty as the film: today this is a frame labelled 3d with the shape you asked for. TempleOS does have a real 3d engine -- it draws all of AfterEgypt -- and connecting a widget to it is the next piece, not something this version pretends to do.

The reason it is a separate piece: TempleOS draws 3d itself, so there is no driver to install, but a 3d view also needs its own task and its own redraw loop per frame.
```

### a player, start to finish
```
  createwindow name:player w:640 h:520 title:My Player
    inside:player image=screen src:frame.png
      at:0,0 size:640,400
    inside:player button=next
      at:20,420 size:120,32
      text:Next
      ifclick:custompopup
        custompopupcontent:name = "Next"
        custompopupcontent:insidetext = "there is no next one."

That is a media player in nine lines, including its own dialog.
```

## 7. reference
*Everything on one page. Print this one.*

### windows
```
createwindow name:<word>             make a window
             w:<pixels> h:<pixels>  size
             x:<pixels> y:<pixels>  position
             title:<words>          the caption
```

### widgets
inside:<window> button=<name>      clickable
inside:<window> label=<name>       words
inside:<window> textbox=<name>     typeable
inside:<window> image=<name> src:<file>
inside:<window> video=<name> src:<file>
inside:<window> 3d=<name>    [src:<file>]

### properties, under a widget
text:<words>        what it says
at:<x>,<y>          where, in pixels
size:<w>,<h>        how big
src:<file>          picture, film or model

### triggers, under a button
ifclick:popup             simple popup
ifclick:custompopup       your popup
  custompopupcontent:name = "<words>"
  custompopupcontent:insidetext = "<words>"
ifclick:close             close the window
ifclick:run <program>     open another one

### rules worth remembering
```
  :  and  =  mean the same thing.
  indentation decides what belongs to what: two spaces.
  a window and a widget are named in one word, no spaces.
  two things with the same name: the second becomes name2.
  a line starting with # is a note and is ignored.
  errors are sentences and they name the line.
```

---

# The whole language on one page
- **the four words that open a line:** `createwindow inside ifclick custompopupcontent`
- **the six widgets:** `button  label  textbox  image  video  3d`
- **the eleven properties:** `text  at  size  src  w  h  x  y  name  title  insidetext`
- **the four actions:** `popup  custompopup  close  run`

That is 25 words, and it is the entire language. Everything else is indentation, a colon, and your idea.

---

# HolyC, for when pfox is not enough
HolyC is the language TempleOS is written in, and it is still here, in the other editor. Same window, same colouring, same F1.

## 1. what HolyC is
*About 15 minutes. HolyC is the language TempleOS itself is written in.*

### the same machine, the same idea
TempleOS has no separate shell, no script files and no compiler you run. Every line you type is compiled and run immediately.

That is also how the pfox editor works, which is why the two editors on this desktop look identical: one language is compiled, the other is interpreted, and you type in both the same way.

### a first program
```
  U0 Hello()
  {
    "Hello from HolyC\
";
  }
  Hello;

U0 is a function that returns nothing. The bare string is a Print. The last line calls it, because in HolyC a name on its own line runs.
```

### everything is a task
```
TempleOS has no processes: the window you are typing in IS the program. Spawn makes another one:

  Spawn(MyFunc);
```

### the rule that matters
HolyC runs in ring 0 with no memory protection. A bad pointer does not crash your program, it stops the machine.

The pfox editor exists for that reason: pfox programs are interpreted, so a beginner's mistake shows a red line in the status bar instead of a dead computer.

## 2. types and values
*Ten minutes. There are only a handful.*

### the ones you will use
```
  I64   a 64-bit signed integer      the default number
  U8    a byte, and a string is U8 *
  F64   a double
  Bool  0 or 1, called FALSE and TRUE
  U0    the type of "returns nothing"
```

### declaring
```
  I64 n = 42;
  U8 *s = "text";
  Bool ok = TRUE;

Types come first, exactly as in C. Unlike C, a variable does not have to be declared before it is used in a function body.
```

### printing
  "n is %d\
", n;
  Print("the same thing\
");

A string on its own line is a Print. Format specifiers are C's: %d decimal, %x hex, %s string, %c character.

## 3. the desktop is code
*Fifteen minutes. This is the part with no equivalent anywhere else.*

### tasks
```
Every window is a CTask. The one you are reading this in is Fs:

  Fs->task_title;
  Fs->win_left;

Change those and call Refresh() and the window has moved.
```

### drawing
```
A window has a device context, CDC. Draw into it:

  CDC *dc = Fs->draw_it;
  dc->color = RED;
  GrRect(dc, 10, 10, 100, 40);
  GrPrint(dc, 20, 20, "$$FG,YELLOW$$hi$$FG$$");
  Refresh;

That is a red box with words in it, on the real screen.
```

### the window manager
```
  WinMax;          maximise this window
  WinHorz(0, 500); split the screen, this window on the left
  WinVert(0, 300);  split it the other way
  WinBorder(OFF);  hide the frame

foxxyOS's dark theme is built on exactly these calls.
```

## 4. dialogs and input
*Ten minutes. Asking the user something.*

### the built-in dialogs
```
  if (PopUpNoYes("Delete it?"))
    ...

  PopUpOk("Done.");
  I64 n = PopUpGetI64("How many?", 1);
  U8 *s = PopUpGetStr("Your name?");

These are the same dialogs the system uses. They already look right, so use them.
```

### reading the keyboard
  if (GetKey(&ch))
    "you pressed %c\
", ch;

GetKey does not wait, so a window can keep drawing while it polls. In the pfox editor this is what the compile-on-type loop does too.

## 5. files
*Fifteen minutes. TempleOS uses FAT, so the disk is readable elsewhere.*

### reading and writing
```
  U8 *body = FileRead("C:/Notes.TXT");
  FileWrite("C:/Notes.TXT", "hello");

Paths use forward slashes and a drive letter. Files are case-sensitive in TempleOS even though FAT is not.
```

### why this matters for foxxyOS
Because the disk is plain FAT, a .pfox file written in the editor can be copied onto the disk image from the host with nothing but mtools. No shared folder, no guest additions, no drivers.

### listing
```
  Dir("C:/");
```

## 6. drawing
*Twenty minutes. TempleOS draws in 640x480 by 16 colours -- and that is a choice, not a limit.*

### the primitives
```
  dc->color = RED;
  GrRect(dc, x, y, w, h);
  GrLine(dc, x1, y1, x2, y2);
  GrCircle(dc, x, y, r);
  GrPlot(dc, x, y);
  GrPrint(dc, x, y, "words");

None of those take a colour: they draw in dc->color, which is why
foxxyOS sets it once and then draws. GrPrint is the exception --
its colour goes in the format string, as $$FG,YELLOW$$text$$FG$$.

foxxyOS's theme adds three colours (amber, charcoal, cyan) on top of the sixteen, which is legal because the hardware palette is 6 bits per channel and the sixteen indices are just pointers into it.
```

### an image
```
  CDC *img = DC2Sprite(Fs->draw_it);
  Sprite(dc, x, y, img);

DC2Sprite turns a drawing into a sprite you can blit anywhere.
```

### 3d
TempleOS has a model format and a renderer. Open the 3d model viewer from the menu, or read the source -- it is all HolyC, and that is the point of this machine.

---

## What is honest about the media widgets
`image`, `video` and `3d` draw a titled frame naming the file you gave them. They are not decoders yet, and the tutorial says so on the tab that teaches them, because a tutorial that lies is worse than a small language.
