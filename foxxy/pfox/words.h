// ============================================================================
//  foxxy/pfox/words.h -- the words pfox understands, in one place.
//
//  Three things need this list and they must never disagree:
//
//    1. the compiler        (pfox/compile.cpp)  accepts them
//    2. the editor          (pfox/editor.cpp)   colours them
//    3. the OS              (hc/FoxxyPfox.HC)   interprets them
//
//  The first two include this header. The third cannot -- it is HolyC -- so its
//  tables are generated from this file by tools/gen_pfoxwords.py, and CI fails
//  if the generated copy is stale. Adding a word here therefore breaks the
//  build until the OS knows about it, which is the point.
// ============================================================================
#pragma once

namespace pfox
{
namespace words
{

// openers: the thing a line starts with
inline const char* const kCreateWindow   = "createwindow";
inline const char* const kInside         = "inside";
inline const char* const kIfClick        = "ifclick";
inline const char* const kCustomPopupC   = "custompopupcontent";

// widgets, in the order the tutorial lists them
inline const char* const kWid[] = {
    "button", "label", "textbox", "image", "video", "3d"
};

// properties that can sit under a widget (or on its own line)
inline const char* const kProp[] = {
    "text", "at", "size", "src", "w", "h", "x", "y", "name", "title", "insidetext"
};

// what ifclick: can be set to
inline const char* const kAct[] = {
    "popup", "custompopup", "close", "run"
};

} // namespace words
} // namespace pfox
