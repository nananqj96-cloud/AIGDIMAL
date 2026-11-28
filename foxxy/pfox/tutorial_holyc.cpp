// ============================================================================
//  foxxy/pfox/tutorial_holyc.cpp -- the HolyC editor's tutorial.
//
//  Same seven-tab shape as the pfox one on purpose: a person who has learned
//  one language should recognise the other's help on sight. The chrome, the
//  tab strip and the reference page are identical; only the words change.
//
//  The examples here are real TempleOS code -- U0, I64, CDoc, Gr.. -- because a
//  tutorial that teaches a dialect nobody's compiler accepts is worse than none.
// ============================================================================
#include "editor.h"

namespace pfox
{

const std::vector<TutorialTab>& tutorialHolyC()
{
    static const std::vector<TutorialTab> tabs = {
    {
        "1. what HolyC is",
        "About 15 minutes. HolyC is the language TempleOS itself is written in.",
        {
            { "the same machine, the same idea", false,
              "TempleOS has no separate shell, no script files and no compiler "
              "you run. Every line you type is compiled and run immediately.\n"
              "\n"
              "That is also how the pfox editor works, which is why the two "
              "editors on this desktop look identical: one language is "
              "compiled, the other is interpreted, and you type in both the "
              "same way." },
            { "a first program", false,
              "  U0 Hello()\n"
              "  {\n"
              "    \"Hello from HolyC\\\\n\";\n"
              "  }\n"
              "  Hello;\n"
              "\n"
              "U0 is a function that returns nothing. The bare string is a "
              "Print. The last line calls it, because in HolyC a name on its "
              "own line runs." },
            { "everything is a task", false,
              "TempleOS has no processes: the window you are typing in IS the "
              "program. Spawn makes another one:\n"
              "\n"
              "  Spawn(MyFunc);\n" },
            { "the rule that matters", false,
              "HolyC runs in ring 0 with no memory protection. A bad pointer "
              "does not crash your program, it stops the machine.\n"
              "\n"
              "The pfox editor exists for that reason: pfox programs are "
              "interpreted, so a beginner's mistake shows a red line in the "
              "status bar instead of a dead computer." }
        }
    },
    {
        "2. types and values",
        "Ten minutes. There are only a handful.",
        {
            { "the ones you will use", false,
              "  I64   a 64-bit signed integer      the default number\n"
              "  U8    a byte, and a string is U8 *\n"
              "  F64   a double\n"
              "  Bool  0 or 1, called FALSE and TRUE\n"
              "  U0    the type of \"returns nothing\"" },
            { "declaring", false,
              "  I64 n = 42;\n"
              "  U8 *s = \"text\";\n"
              "  Bool ok = TRUE;\n"
              "\n"
              "Types come first, exactly as in C. Unlike C, a variable does not "
              "have to be declared before it is used in a function body." },
            { "printing", false,
              "  \"n is %d\\\\n\", n;\n"
              "  Print(\"the same thing\\\\n\");\n"
              "\n"
              "A string on its own line is a Print. Format specifiers are C's: "
              "%d decimal, %x hex, %s string, %c character." }
        }
    },
    {
        "3. the desktop is code",
        "Fifteen minutes. This is the part with no equivalent anywhere else.",
        {
            { "tasks", false,
              "Every window is a CTask. The one you are reading this in is Fs:\n"
              "\n"
              "  Fs->task_title;\n"
              "  Fs->win_left;\n"
              "\n"
              "Change those and call Refresh() and the window has moved." },
            { "drawing", false,
              "A window has a device context, CDC. Draw into it:\n"
              "\n"
              "  CDC *dc = Fs->draw_it;\n"
              "  dc->color = RED;\n"
              "  GrRect(dc, 10, 10, 100, 40);\n"
              "  GrPrint(dc, 20, 20, \"$$FG,YELLOW$$hi$$FG$$\");\n"
              "  Refresh;\n"
              "\n"
              "That is a red box with words in it, on the real screen." },
            { "the window manager", false,
              "  WinMax;          maximise this window\n"
              "  WinHorz(0, 500); split the screen, this window on the left\n"
              "  WinVert(0, 300);  split it the other way\n"
              "  WinBorder(OFF);  hide the frame\n"
              "\n"
              "foxxyOS's dark theme is built on exactly these calls." }
        }
    },
    {
        "4. dialogs and input",
        "Ten minutes. Asking the user something.",
        {
            { "the built-in dialogs", false,
              "  if (PopUpNoYes(\"Delete it?\"))\n"
              "    ...\n"
              "\n"
              "  PopUpOk(\"Done.\");\n"
              "  I64 n = PopUpGetI64(\"How many?\", 1);\n"
              "  U8 *s = PopUpGetStr(\"Your name?\");\n"
              "\n"
              "These are the same dialogs the system uses. They already look "
              "right, so use them." },
            { "reading the keyboard", false,
              "  if (GetKey(&ch))\n"
              "    \"you pressed %c\\\\n\", ch;\n"
              "\n"
              "GetKey does not wait, so a window can keep drawing while it "
              "polls. In the pfox editor this is what the compile-on-type loop "
              "does too." }
        }
    },
    {
        "5. files",
        "Fifteen minutes. TempleOS uses FAT, so the disk is readable elsewhere.",
        {
            { "reading and writing", false,
              "  U8 *body = FileRead(\"C:/Notes.TXT\");\n"
              "  FileWrite(\"C:/Notes.TXT\", \"hello\");\n"
              "\n"
              "Paths use forward slashes and a drive letter. Files are "
              "case-sensitive in TempleOS even though FAT is not." },
            { "why this matters for foxxyOS", false,
              "Because the disk is plain FAT, a .pfox file written in the "
              "editor can be copied onto the disk image from the host with "
              "nothing but mtools. No shared folder, no guest additions, no "
              "drivers." },
            { "listing", false,
              "  Dir(\"C:/\");\n" }
        }
    },
    {
        "6. drawing",
        "Twenty minutes. TempleOS draws in 640x480 by 16 colours -- and that is a choice, not a limit.",
        {
            { "the primitives", false,
              "  dc->color = RED;\n"
              "  GrRect(dc, x, y, w, h);\n"
              "  GrLine(dc, x1, y1, x2, y2);\n"
              "  GrCircle(dc, x, y, r);\n"
              "  GrPlot(dc, x, y);\n"
              "  GrPrint(dc, x, y, \"words\");\n"
              "\n"
              "None of those take a colour: they draw in dc->color, which is why\n"
              "foxxyOS sets it once and then draws. GrPrint is the exception --\n"
              "its colour goes in the format string, as $$FG,YELLOW$$text$$FG$$.\n"
              "\n"
              "foxxyOS's theme adds three colours (amber, charcoal, cyan) on "
              "top of the sixteen, which is legal because the hardware palette "
              "is 6 bits per channel and the sixteen indices are just pointers "
              "into it." },
            { "an image", false,
              "  CDC *img = DC2Sprite(Fs->draw_it);\n"
              "  Sprite(dc, x, y, img);\n"
              "\n"
              "DC2Sprite turns a drawing into a sprite you can blit anywhere." },
            { "3d", false,
              "TempleOS has a model format and a renderer. Open the 3d model "
              "viewer from the menu, or read the source -- it is all HolyC, and "
              "that is the point of this machine." }
        }
    },
    {
        "7. reference",
        "Everything on one page. Print this one.",
        {
            { "functions", true,
              "U0 Name(I64 a, U8 *b)    returns nothing\n"
              "I64 Name()               returns a number\n"
              "Name;                    call it\n"
              "Spawn(Name);             run it in its own window\n"
              "Exit;                    close this task" },
            { "types", true,
              "U0 U8 U16 U32 U64        unsigned\n"
              "I8 I16 I32 I64           signed\n"
              "F64 Bool CDoc CTask CDC" },
            { "task and window", true,
              "Fs                       this task\n"
              "Fs->draw_it              its CDC\n"
              "Fs->task_title           the caption\n"
              "Refresh                  redraw\n"
              "WinMax WinHorz WinVert WinBorder" },
            { "dialogs", true,
              "PopUpOk(\"text\")          one button\n"
              "PopUpNoYes(\"text\")       returns Bool\n"
              "PopUpGetStr(\"text\")      returns U8 *\n"
              "PopUpGetI64(\"t\", dft)" },
            { "rules worth remembering", true,
              "  every task runs in ring 0: a bad pointer stops the machine.\n"
              "  // comments to end of line, /* ... */ blocks.\n"
              "  $...$ is DolDoc formatting and is part of the source.\n"
              "  a name on its own line runs it.\n"
              "  the pfox editor interprets, so it cannot crash the machine." }
        }
    }
    };
    return tabs;
}

} // namespace pfox
