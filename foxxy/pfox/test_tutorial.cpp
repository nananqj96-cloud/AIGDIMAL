// ============================================================================
//  foxxy/pfox/test_tutorial.cpp -- the tutorial must not lie.
//
//  Requirement: every command in the language is documented, and every example
//  in the tutorial actually compiles. Both are checked here, so a future change
//  to the parser cannot ship an editor whose help text is wrong.
// ============================================================================
#include "pfox.h"
#include <cstdio>
#include <string>

static int g_fail = 0;
static void check(bool ok, const std::string& what)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++g_fail;
}

// Compile every program a tutorial body shows. Two things are handled because
// the tutorial legitimately contains them: a diagram line with ^ markers under
// the code (not pfox, so it is dropped), and a block that offers two
// alternatives (`createwindow name:app w:500` then `createwindow name:app
// w:500 x:100`), which are separate programs and are compiled separately.
static void compileBlocks(const std::string& body, const std::string& where)
{
    std::string block;
    auto compileOne = [&](std::string prog) {
        if (prog.find("createwindow") == std::string::npos) return;
        pfox::Result r = pfox::compile(prog);
        check(r.ok(), where + ": example compiles");
        if (!r.ok())
            std::printf("      %s (line %d)\n", r.errors[0].message.c_str(),
                        r.errors[0].line);
    };
    auto flush = [&]() {
        if (block.find("createwindow") == std::string::npos) { block.clear(); return; }
        // split at each `createwindow` line: each chunk is its own program
        std::string chunk;
        size_t i = 0;
        while (i <= block.size())
        {
            size_t e = block.find('\n', i);
            std::string line = block.substr(i, e == std::string::npos ? std::string::npos : e - i);
            if (line.find("createwindow") == 0 && !chunk.empty())
            {
                compileOne(chunk);
                chunk.clear();
            }
            chunk += line;
            chunk += '\n';
            if (e == std::string::npos) break;
            i = e + 1;
        }
        compileOne(chunk);
        block.clear();
    };
    size_t i = 0;
    while (i < body.size())
    {
        size_t e = body.find('\n', i);
        std::string line = body.substr(i, e == std::string::npos ? std::string::npos : e - i);
        bool indented = line.size() > 1 && line[0] == ' ' && line[1] == ' ';
        if (indented && line.find('^') == std::string::npos)
        {
            block += line.substr(2);
            block += '\n';
        }
        else flush();
        if (e == std::string::npos) break;
        i = e + 1;
    }
    flush();
}

int main()
{
    const auto& tabs = pfox::tutorial();
    check(tabs.size() == 7, "there are seven tabs");

    std::string all;
    for (const auto& t : tabs)
    {
        check(!t.name.empty(), "tab has a name: " + t.name);
        check(!t.intro.empty(), "tab has an intro: " + t.name);
        check(!t.entries.empty(), "tab has content: " + t.name);
        for (const auto& e : t.entries)
        {
            all += e.title + "\n" + e.body + "\n";
            compileBlocks(e.body, t.name + " / " + e.title);
        }
    }

    // every keyword the parser understands
    const char* keywords[] = {
        "createwindow", "name", "title", "w:", "h:", "x:", "y:",
        "inside:", "button", "label", "textbox", "image", "video", "3d",
        "text:", "at:", "size:", "src:",
        "ifclick:", "popup", "custompopup", "custompopupcontent",
        "insidetext", "close", "run"
    };
    for (const char* k : keywords)
        check(all.find(k) != std::string::npos,
              std::string("the tutorial documents ") + k);

    // the first tab must teach the very first line
    check(tabs[0].name.find("start") != std::string::npos, "tab one is the start");
    std::string first;
    for (const auto& e : tabs[0].entries) first += e.body;
    check(first.find("createwindow name:") != std::string::npos,
          "tab one shows createwindow name:...");

    // the last tab is the dense reference someone can print
    bool hasRef = false;
    for (const auto& e : tabs.back().entries) if (e.isReference) hasRef = true;
    check(hasRef, "the last tab is a reference page");

    std::printf("\n%s\n", g_fail ? "FAILURES" : "the tutorial is complete and every example compiles");
    return g_fail ? 1 : 0;
}
