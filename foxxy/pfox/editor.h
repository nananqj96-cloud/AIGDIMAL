// ============================================================================
//  foxxy/pfox/editor.h -- the pfox editor.
//
//  Three panes: the code on the left, the running program on the right, and the
//  tutorial behind F1. The colouring is a function of one line, deliberately --
//  it is the same function the OS's own syntax highlighter uses, so the editor
//  and the desktop agree about what a keyword looks like.
// ============================================================================
#pragma once

#include "pfox.h"

#include <string>
#include <vector>

namespace pfox
{

// ---- syntax colouring ------------------------------------------------------
enum class TokKind
{
    Plain,      // a value: a name, some words
    Keyword,    // createwindow, inside, ifclick
    Property,   // text:, at:, size:, src:
    Action,     // popup, custompopup, close, run
    Widget,     // button, label, textbox, image, video, 3d
    Punct,      // the colon or equals
    Comment,    // # a note
    Number
};

struct Token
{
    int         start = 0;      // byte offset in the line
    int         len = 0;
    TokKind     kind = TokKind::Plain;
    std::string text;
};

// Which language a pane is editing. The chrome, the gutter, the status bar and
// the tutorial pane are identical for both -- only the colouring rules and the
// help text change. That is the requirement: two editors, one UI.
enum class Lang { Pf, HolyC };

// Colour one line. No state is carried between lines: pfox has no multi-line
// constructs, so a plain function is correct. HolyC does have block comments,
// and the caller passes the state in and gets it back for that reason.
std::vector<Token> colourLine(const std::string& line);

std::vector<Token> colourLineHolyC(const std::string& line, bool& inBlockComment);
bool               hasBlockComment(const std::string& line);

std::vector<Token> colourLineFor(Lang lang, const std::string& line,
                                 bool& inBlockComment);

// The colour for a token kind, as 0xRRGGBB, so the caller can hand it to any
// renderer -- the OS's or the preview tool's.
unsigned colourOf(TokKind k);

// ---- the editor document ---------------------------------------------------
struct EditorDoc
{
    std::vector<std::string> lines;
    std::string              path;          // empty means untitled
    bool                     dirty = false;
    int                      caretLine = 0;
    int                      caretCol = 0;

    static EditorDoc fromText(const std::string& text);
    std::string       text() const;

    void insert(char c);
    void newline();
    void remove();                          // backspace
    void moveUp();
    void moveDown();
    void moveLeft();
    void moveRight();
};

// ---- compile-on-type -------------------------------------------------------
// What the status bar shows. Compiling on every keystroke is fine: the whole
// language is one pass and the largest sensible program is a few hundred lines.
struct Status
{
    bool        ok = true;
    int         errorLine = 0;              // 1-based, 0 when ok
    std::string message;                    // "" when ok
    int         windows = 0;
    int         widgets = 0;
    std::string json;                       // for the running pane
};

Status compileStatus(const EditorDoc& doc);

// ---- the HolyC editor's own tutorial --------------------------------------
// Same seven-tab shape as the pfox one: a person who learned one language
// should recognise the other's help on sight.
const std::vector<TutorialTab>& tutorialHolyC();

// ---- the tutorial pane -----------------------------------------------------
struct TutorialView
{
    int tab = 0;
    int scroll = 0;                         // in pixels
};

// What a rendered tutorial line IS, so the renderer never has to guess from
// the text. Guessing produced exactly the wrong heading colours once already.
enum class LineKind
{
    Blank,
    Intro,      // the tab's opening sentence
    Heading,    // an entry title
    Code,       // an example, drawn monospace and indented
    Prose       // an explanation
};

struct RichLine
{
    std::string text;
    LineKind    kind = LineKind::Prose;
    int         indent = 0;     // in characters, for Code
};

// wraps the visible tab into lines that fit `width` characters
std::vector<RichLine> tutorialRender(const TutorialTab& tab, int width);

} // namespace pfox
