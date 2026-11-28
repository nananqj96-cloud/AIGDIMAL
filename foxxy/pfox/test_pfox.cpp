// ============================================================================
//  foxxy/pfox/test_pfox.cpp -- the language test.
//
//  Every program here is one the user would actually type, including the exact
//  examples from the brief. If the parser stops accepting any of them, the build
//  fails. No Windows, no OS, no display: this is the language on its own.
// ============================================================================
#include "pfox.h"

#include <cstdio>
#include <string>

static int g_fail = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static void expectWindow(const pfox::Program& p, const char* name, const char* title)
{
    for (const auto& w : p.windows)
        if (w.name == name)
        {
            if (title) check(w.title == title, "window title matches");
            return;
        }
    check(false, "window exists");
}

int main()
{
    // ---- 1. the simplest window -------------------------------------------
    {
        pfox::Result r = pfox::compile("createwindow name:test\n");
        check(r.ok(), "createwindow name:test compiles");
        check(r.program.windows.size() == 1, "one window");
        expectWindow(r.program, "test", "test");
    }

    // ---- 2. the brief's example, exactly as written -----------------------
    {
        const char* src =
            "createwindow name:test\n"
            " inside:test button=test\n";
        pfox::Result r = pfox::compile(src);
        check(r.ok(), "inside:test button=test compiles");
        check(r.program.windows.size() == 1, "still one window");
        check(r.program.windows[0].widgets.size() == 1, "the button landed in the window");
        if (!r.program.windows[0].widgets.empty())
        {
            const pfox::Widget& g = r.program.windows[0].widgets[0];
            check(g.kind == "button", "it is a button");
            check(g.name == "test", "it is called test");
        }
    }

    // ---- 3. triggers -------------------------------------------------------
    {
        const char* src =
            "createwindow name:test\n"
            " inside:test button=test\n"
            "  ifclick:popup\n";
        pfox::Result r = pfox::compile(src);
        check(r.ok(), "ifclick:popup compiles");
        const auto& w = r.program.windows[0].widgets[0];
        check(w.actions.size() == 1, "the button has one trigger");
        check(w.actions[0].kind == pfox::ActionKind::Popup, "the trigger is a popup");

        pfox::ClickResult c = pfox::click(r.program, "test", "test");
        check(c.handled, "clicking the button is handled");
        check(!c.popupTitle.empty(), "the click raised a popup");
    }

    // ---- 4. custom popups, exactly as written -----------------------------
    {
        const char* src =
            "createwindow name:test\n"
            " inside:test button=test\n"
            "  ifclick:custompopup\n"
            "   custompopupcontent:name = \"test popup\"\n"
            "   custompopupcontent:insidetext = \"this is text from the custom popups inside.\"\n";
        pfox::Result r = pfox::compile(src);
        check(r.ok(), "the custom popup example compiles");
        check(r.program.popups.size() == 1, "one popup was defined");
        if (!r.program.popups.empty())
        {
            check(r.program.popups[0].title == "test popup", "popup name is right");
            check(r.program.popups[0].insideText ==
                  "this is text from the custom popups inside.",
                  "popup insidetext is right");
        }
        pfox::ClickResult c = pfox::click(r.program, "test", "test");
        check(c.popupTitle == "test popup", "the click shows the custom popup");
        check(c.popupText == "this is text from the custom popups inside.",
              "with the custom text");
    }

    // ---- 5. forgiving about = and : and indentation -----------------------
    {
        pfox::Result r = pfox::compile(
            "createwindow name:box\n"
            "inside:box button=go\n"
            "   ifclick = popup\n");
        check(r.ok(), "= instead of : and odd indentation still compiles");
    }

    // ---- 6. two windows, buttons placed by name ---------------------------
    {
        pfox::Result r = pfox::compile(
            "createwindow name:first\n"
            "  inside:first button=a\n"
            "createwindow name:second w:500 h:400\n"
            "  inside:second label=b text:hi\n");
        check(r.ok(), "two windows compile");
        check(r.program.windows.size() == 2, "both exist");
        check(r.program.windows[1].w == 500 && r.program.windows[1].h == 400,
              "w: and h: are read");
        check(r.program.windows[0].widgets.size() == 1 &&
              r.program.windows[1].widgets.size() == 1,
              "each window got exactly its own widget");
    }

    // ---- 7. duplicate button names do not break the program ---------------
    {
        pfox::Result r = pfox::compile(
            "createwindow name:w\n"
            "  inside:w button=ok\n"
            "  inside:w button=ok\n");
        check(r.ok(), "two buttons with the same name still compile");
        check(r.program.windows[0].widgets.size() == 2, "both buttons exist");
        check(r.program.windows[0].widgets[1].name == "ok2",
              "the second was renamed ok2");
    }

    // ---- 8. media widgets -------------------------------------------------
    {
        pfox::Result r = pfox::compile(
            "createwindow name:media\n"
            "  inside:media image=cat src:cat.png\n"
            "  inside:media video=film src:film.avi\n"
            "  inside:media 3d=cube\n");
        check(r.ok(), "image, video and 3d widgets compile");
        check(r.program.windows[0].widgets.size() == 3, "all three landed");
        check(r.program.windows[0].widgets[0].src == "cat.png", "the image kept its src");
    }

    // ---- 9. errors are sentences, not codes -------------------------------
    {
        pfox::Result r = pfox::compile("createwindow name:a\n  inside:nope button=x\n");
        check(!r.ok(), "a widget for a window that does not exist is an error");
        if (!r.errors.empty())
        {
            const std::string& m = r.errors[0].message;
            check(m.find("no window") != std::string::npos,
                  "the error names the problem in words");
            check(r.errors[0].line == 2, "the error has a line number");
        }
    }
    {
        pfox::Result r = pfox::compile("createwindow name:a\n  inside:a button=b\n    ifclick:explode\n");
        check(!r.ok(), "an unknown ifclick is an error");
        if (!r.errors.empty())
            check(r.errors[0].message.find("ifclick can be") != std::string::npos,
                  "the error lists what is allowed");
    }
    {
        pfox::Result r = pfox::compile("createwindow\n");
        check(!r.ok(), "a window with no name is an error");
    }
    {
        pfox::Result r = pfox::compile("");
        check(!r.ok(), "an empty program says how to start");
        if (!r.errors.empty())
            check(r.errors[0].message.find("createwindow") != std::string::npos,
                  "the empty-program hint shows the first line to type");
    }

    // ---- 10. clicks with no trigger explain themselves --------------------
    {
        pfox::Result r = pfox::compile("createwindow name:w\n  inside:w button=b\n");
        pfox::ClickResult c = pfox::click(r.program, "w", "b");
        check(c.handled, "a button with no trigger is still clickable");
        check(c.what.find("ifclick") != std::string::npos,
              "and it tells you how to add one");
    }

    // ---- 11. JSON is well formed enough to feed the editor ----------------
    {
        pfox::Result r = pfox::compile(
            "createwindow name:q\n  inside:q button=b\n    ifclick:close\n");
        std::string j = pfox::toJson(r.program);
        check(j.front() == '{' && j.back() == '}', "the JSON is braced");
        check(j.find("\"kind\":\"button\"") != std::string::npos, "the widget is in it");
        check(j.find("\"kind\":\"close\"") != std::string::npos, "the action is in it");
        // a quote in the text must not break it
        pfox::Result r2 = pfox::compile(
            "createwindow name:q\n  inside:q button=b\n    ifclick:custompopup\n"
            "      custompopupcontent:insidetext = \"a \\\"quote\\\" inside\"\n");
        std::string j2 = pfox::toJson(r2.program);
        int quotes = 0;
        for (size_t i = 0; i + 1 < j2.size(); ++i)
            if (j2[i] == '\\' && j2[i + 1] == '"') { ++quotes; break; }
        check(quotes == 1, "a quote inside a popup is escaped");
    }

    // ---- 12. the tutorial exists and covers every keyword ----------------
    {
        std::string ref = pfox::languageReference();
        const char* must[] = { "createwindow", "inside:", "ifclick:", "popup",
                               "custompopup", "custompopupcontent", "close",
                               "run", "text", "at:", "size:", "image", "video", "3d" };
        for (const char* m : must)
            check(ref.find(m) != std::string::npos, m);
    }

    std::printf("\n%s\n", g_fail ? "FAILURES" : "all pfox language checks passed");
    return g_fail ? 1 : 0;
}
