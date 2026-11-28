// ============================================================================
//  foxxy/pfox/pfox.h -- pfox, the language foxxyOS is written in.
//
//  Design rule: every line is one instruction the user could read out loud.
//  There are no braces, no semicolons, no types, and no build step. A block is
//  whatever is indented under the line above it.
//
//      createwindow name:test
//        inside:test button=test
//          ifclick:popup
//
//  The parser is intentionally forgiving about `:` versus `=` (both mean "is"),
//  and about how far a line is indented, because a beginner will get both wrong
//  and being told "wrong" is how you lose a beginner.
// ============================================================================
#pragma once

#include <string>
#include <vector>

namespace pfox
{
// ---- the model a program compiles into -------------------------------------
// This is deliberately a plain little scene graph: the renderer draws it, the
// editor introspects it, and the tests assert on it. Nothing hidden.

enum class ActionKind
{
    Popup,          // ifclick:popup          -- show a built-in popup
    CustomPopup,    // ifclick:custompopup    -- show the popup defined below
    Close,          // ifclick:close          -- close the window
    Run             // ifclick:run <file>     -- open another .pfox
};

struct Action
{
    ActionKind  kind = ActionKind::Popup;
    std::string label;          // for Run: the target file
    int         popup = -1;     // for CustomPopup: index into Program::popups
    int         line = 0;
};

struct Widget
{
    std::string          kind;      // button, label, textbox, image, video, 3d
    std::string          name;
    int                  x = 0, y = 0, w = 0, h = 0;
    std::string          text;      // a label's words, a textbox's default
    std::string          src;       // an image/video/3d source
    std::vector<Action>  actions;
    int                  line = 0;
};

struct Window
{
    std::string          name;
    std::string          title;
    int                  w = 320, h = 200;      // in screen pixels
    int                  x = -1, y = -1;        // -1 = let the desktop place it
    std::vector<Widget>  widgets;
    int                  line = 0;
};

struct Popup
{
    std::string title;
    std::string insideText;
    int         line = 0;
};

struct Program
{
    std::vector<Window> windows;
    std::vector<Popup>  popups;
    std::vector<Widget> loose;      // media placed outside any window
};

// ---- diagnostics -----------------------------------------------------------
struct Error
{
    int         line = 0;
    std::string message;            // already written the way a person speaks
};

struct Result
{
    Program             program;
    std::vector<Error>  errors;
    bool ok() const { return errors.empty(); }
};

// ---- the two entry points --------------------------------------------------
Result compile(const std::string& source);
std::string toJson(const Program& p);

// the text the editor's tutorial tab shows; generated from the same table the
// parser uses, so the docs cannot drift away from the language
std::string languageReference();

// ---- running it ------------------------------------------------------------
// A click on one widget. This is the same code path the real OS takes, so a
// program that works in the tests works on screen.
struct ClickResult
{
    bool        handled = false;
    std::string window;
    std::string widget;
    std::string what;           // a sentence the UI can show
    std::string popupTitle;     // set when a popup is raised
    std::string popupText;
    std::string runTarget;      // set for ifclick:run
};

ClickResult click(const Program& p, const std::string& window,
                  const std::string& widget);

// ---- the tutorial ----------------------------------------------------------
struct TutorialEntry
{
    std::string title;
    bool        isReference = false;    // monospace, no prose
    std::string body;
};

struct TutorialTab
{
    std::string                  name;
    std::string                  intro;
    std::vector<TutorialEntry>   entries;
};

// seven tabs, ordered the way a person learns; see tutorial.cpp
const std::vector<TutorialTab>& tutorial();

} // namespace pfox
