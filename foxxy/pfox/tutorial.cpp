// ============================================================================
//  foxxy/pfox/tutorial.cpp -- the tutorial the editor's F1 button opens.
//
//  Requirement: "if read the full tutorial in 1 day the user can become an
//  intermediate, in 3-4 days they can master it." That means seven short tabs
//  in the order a person actually learns, not a reference dump.
//
//  Every keyword the parser accepts must appear here. tools/test_pfox_tutorial
//  fails the build if one does not, so a new feature cannot ship undocumented.
// ============================================================================
#include "pfox.h"

#include <string>
#include <vector>

namespace pfox
{

const std::vector<TutorialTab>& tutorial()
{
    static const std::vector<TutorialTab> tabs = {
    {
        "1. start here",
        "About 20 minutes. At the end you will have a window with a button "
        "that says something back.",
        {
            { "a program is a list of lines", false,
              "Every line does exactly one thing. There are no brackets and no "
              "semicolons. If you can describe what you want out loud, you can "
              "write it:\n"
              "\n"
              "  createwindow name:hello\n"
              "\n"
              "That is a whole program. Press RUN and you get a window." },
            { "words before the colon", false,
              "Every line starts with a word that says WHAT, then a colon, then "
              "the DETAIL:\n"
              "\n"
              "  createwindow name:hello\n"
              "  ^ the what    ^ the detail\n"
              "\n"
              "You can use = instead of : if it feels more natural. foxxy does "
              "not mind." },
            { "showing is indentation", false,
              "A line that is indented belongs to the line above it. That is how "
              "you say \"this button is inside this window\":\n"
              "\n"
              "  createwindow name:hello\n"
              "    inside:hello button=ok\n"
              "\n"
              "Two spaces is enough. A tab counts as two spaces." },
            { "your first program", false,
              "  createwindow name:hello w:400 h:300\n"
              "    inside:hello label=greeting text:Welcome to foxxyOS\n"
              "    inside:hello button=press\n"
              "      ifclick:popup\n"
              "\n"
              "Read it out loud: create a window called hello, 400 by 300. "
              "Inside it, put a label called greeting that says Welcome to "
              "foxxyOS. Inside it, put a button called press, and if somebody "
              "clicks it, show a popup.\n"
              "\n"
              "If you can read that out loud, you can already write pfox." }
        }
    },
    {
        "2. windows",
        "Ten minutes. Windows are the boxes on the desktop.",
        {
            { "making one", false,
              "  createwindow name:app\n"
              "\n"
              "The name is how you talk about the window later. It is one word, "
              "no spaces. Two windows cannot have the same name -- foxxy will "
              "tell you on the line where it happened." },
            { "size and place", false,
              "  createwindow name:app w:500 h:400\n"
              "  createwindow name:app w:500 h:400 x:100 y:60\n"
              "\n"
              "w: and h: are in pixels. Leave out x: and y: and the desktop "
              "places the window for you, which is usually what you want." },
            { "the title", false,
              "  createwindow name:app title:My Program\n"
              "\n"
              "name: is for code, title: is for humans. If you only give a name, "
              "the title is the same word, capitalised by the window manager." },
            { "two windows", false,
              "  createwindow name:one w:300 h:200\n"
              "  createwindow name:two w:300 h:200\n"
              "\n"
              "Each one is its own box. They do not talk to each other unless you "
              "make them, which is the point of keeping things simple." }
        }
    },
    {
        "3. putting things in them",
        "Fifteen minutes. Widgets are what live inside a window.",
        {
            { "the inside line", false,
              "  createwindow name:app\n"
              "  inside:app button=ok\n"
              "\n"
              "inside: names its window on the same line. That means a widget can "
              "never land in the wrong window by accident -- the most common "
              "beginner bug in every other layout language simply cannot happen "
              "here." },
            { "the six widgets", false,
              "  inside:app button=ok        a button you can click\n"
              "  inside:app label=hi        words that cannot be clicked\n"
              "  inside:app textbox=name    a box you can type in\n"
              "  inside:app image=p src:cat.png     a picture\n"
              "  inside:app video=v src:film.avi    a film\n"
              "  inside:app 3d=cube         a spinning shape\n"
              "\n"
              "Six. That is the whole list. You can build anything out of six." },
            { "changing the words", false,
              "  inside:app label=greeting\n"
              "    text:Good morning\n"
              "\n"
              "For a label or a button, text: is what it says. The name is only "
              "for you; the text is what the person sees." },
            { "where it sits", false,
              "  inside:app button=ok\n"
              "    at:20,40\n"
              "    size:120,30\n"
              "\n"
              "at: is x,y in pixels from the top-left corner of the window. "
              "size: is width,height. Leave them out and widgets stack "
              "themselves neatly, which is fine for a first program." }
        }
    },
    {
        "4. making it do something",
        "Ten minutes. This is the tab that makes your programs real.",
        {
            { "ifclick", false,
              "  inside:app button=ok\n"
              "    ifclick:popup\n"
              "\n"
              "ifclick goes UNDER a button, because it is a thing that button "
              "does. It is the only trigger in pfox, and it covers everything." },
            { "the four things it can do", false,
              "  ifclick:popup          show a simple popup\n"
              "  ifclick:custompopup    show the popup you wrote yourself\n"
              "  ifclick:close          close the window\n"
              "  ifclick:run other     open another program\n"
              "\n"
              "run takes a program name, so  ifclick:run menu  opens menu.pfox." },
            { "a program that closes itself", false,
              "  createwindow name:app w:300 h:200\n"
              "    inside:app label=hi text:click the button\n"
              "    inside:app button=bye\n"
              "      ifclick:close\n"
              "\n"
              "Four lines and it is a usable program." }
        }
    },
    {
        "5. your own popups",
        "Fifteen minutes. This is the part that impresses people.",
        {
            { "the shape of it", false,
              "  ifclick:custompopup\n"
              "    custompopupcontent:name = \"Saved\"\n"
              "    custompopupcontent:insidetext = \"Your file was saved.\"\n"
              "\n"
              "custompopupcontent lines go under the ifclick that raises them, "
              "indented one more step. name is the heading, insidetext is the "
              "message." },
            { "the full example", false,
              "  createwindow name:test\n"
              "    inside:test button=test\n"
              "      ifclick:custompopup\n"
              "        custompopupcontent:name = \"test popup\"\n"
              "        custompopupcontent:insidetext = \"this is text from the "
              "custom popups inside.\"\n"
              "\n"
              "Run it, click test, and your own popup appears." },
            { "quotes", false,
              "Put the words in quotes when they contain spaces. Letters, "
              "numbers and full stops are all fine inside quotes. To put a quote "
              "inside a quote, write \\\" like this:\n"
              "\n"
              "  custompopupcontent:insidetext = \"he said \\\"hello\\\"\"\n" },
            { "two popups, one window", false,
              "Each button gets its own ifclick:custompopup block. They do not "
              "interfere. Give them different names so you can tell them apart "
              "in the error messages." }
        }
    },
    {
        "6. pictures, film and 3d",
        "Twenty minutes. The parts that make people say oh.",
        {
            { "a picture", false,
              "  createwindow name:show w:640 h:480\n"
              "    inside:show image=photo src:cat.png\n"
              "      at:0,0\n"
              "      size:640,480\n"
              "\n"
              "src: is the file. Put it in the same folder as your .pfox and it "
              "will just work." },
            { "a film", false,
              "  inside:show video=clip src:film.avi\n"
              "    at:0,0\n"
              "    size:640,360\n"
              "\n"
              "Be clear about what this is today: the video widget draws a titled "
              "frame with the file name in it, and tells you the file it would "
              "play. A decoder is a separate piece of work and is not claimed "
              "here. Everything around it -- the window, the layout, the "
              "buttons, the dialog -- is real." },
            { "a spinning shape", false,
              "  inside:show 3d=spinner\n"
              "    at:20,380\n"
              "    size:200,90\n"
              "\n"
              "Same honesty as the film: today this is a frame labelled 3d with "
              "the shape you asked for. TempleOS does have a real 3d engine -- "
              "it draws all of AfterEgypt -- and connecting a widget to it is "
              "the next piece, not something this version pretends to do.\n"
              "\n"
              "The reason it is a separate piece: TempleOS draws 3d itself, so "
              "there is no driver to install, but a 3d view also needs its own "
              "task and its own redraw loop per frame." },
            { "a player, start to finish", false,
              "  createwindow name:player w:640 h:520 title:My Player\n"
              "    inside:player image=screen src:frame.png\n"
              "      at:0,0 size:640,400\n"
              "    inside:player button=next\n"
              "      at:20,420 size:120,32\n"
              "      text:Next\n"
              "      ifclick:custompopup\n"
              "        custompopupcontent:name = \"Next\"\n"
              "        custompopupcontent:insidetext = \"there is no next one.\"\n"
              "\n"
              "That is a media player in nine lines, including its own dialog." }
        }
    },
    {
        "7. reference",
        "Everything on one page. Print this one.",
        {
            { "windows", true,
              "createwindow name:<word>             make a window\n"
              "             w:<pixels> h:<pixels>  size\n"
              "             x:<pixels> y:<pixels>  position\n"
              "             title:<words>          the caption" },
            { "widgets", true,
              "inside:<window> button=<name>      clickable\n"
              "inside:<window> label=<name>       words\n"
              "inside:<window> textbox=<name>     typeable\n"
              "inside:<window> image=<name> src:<file>\n"
              "inside:<window> video=<name> src:<file>\n"
              "inside:<window> 3d=<name>    [src:<file>]" },
            { "properties, under a widget", true,
              "text:<words>        what it says\n"
              "at:<x>,<y>          where, in pixels\n"
              "size:<w>,<h>        how big\n"
              "src:<file>          picture, film or model" },
            { "triggers, under a button", true,
              "ifclick:popup             simple popup\n"
              "ifclick:custompopup       your popup\n"
              "  custompopupcontent:name = \"<words>\"\n"
              "  custompopupcontent:insidetext = \"<words>\"\n"
              "ifclick:close             close the window\n"
              "ifclick:run <program>     open another one" },
            { "rules worth remembering", true,
              "  :  and  =  mean the same thing.\n"
              "  indentation decides what belongs to what: two spaces.\n"
              "  a window and a widget are named in one word, no spaces.\n"
              "  two things with the same name: the second becomes name2.\n"
              "  a line starting with # is a note and is ignored.\n"
              "  errors are sentences and they name the line." }
        }
    }
    };
    return tabs;
}

} // namespace pfox
