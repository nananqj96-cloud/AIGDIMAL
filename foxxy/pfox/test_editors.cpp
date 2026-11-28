// ============================================================================
//  foxxy/pfox/test_editors.cpp -- two editors, one UI.
//
//  The requirement is pfox editor + HolyC editor, same UI, different language.
//  "Same UI" is only true if it is the same structure, so that is what is
//  asserted: two seven-tab tutorials, the same five token colours, one editor
//  document type, one status bar.
// ============================================================================
#include "editor.h"

#include <cstdio>
#include <string>

static int g_fail = 0;
static void check(bool ok, const std::string& what)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++g_fail;
}

static bool hasKind(const std::vector<pfox::Token>& ts, pfox::TokKind k,
                    const std::string& text = "")
{
    for (const auto& t : ts)
        if (t.kind == k && (text.empty() || t.text == text)) return true;
    return false;
}

int main()
{
    // ---- both tutorials exist and are the same shape ----------------------
    const auto& p = pfox::tutorial();
    const auto& h = pfox::tutorialHolyC();
    check(p.size() == 7, "the pfox tutorial has seven tabs");
    check(h.size() == 7, "the HolyC tutorial has seven tabs");
    check(p.size() == h.size(), "both tutorials are the same length");

    bool sameShape = true;
    for (size_t i = 0; i < p.size() && i < h.size(); ++i)
    {
        if (p[i].entries.empty() || h[i].entries.empty()) sameShape = false;
        if (p[i].intro.empty() || h[i].intro.empty()) sameShape = false;
    }
    check(sameShape, "every tab in both has an intro and content");

    // both end on a reference page
    auto endsWithRef = [](const std::vector<pfox::TutorialTab>& t) {
        for (const auto& e : t.back().entries) if (e.isReference) return true;
        return false;
    };
    check(endsWithRef(p), "the pfox tutorial ends on a reference");
    check(endsWithRef(h), "the HolyC tutorial ends on a reference");

    // the titles are different, which is the whole point
    // the last tab is called "7. reference" in both on purpose: the same
    // printable page, one per language. Every other tab must differ.
    bool allDifferent = true;
    for (size_t i = 0; i + 1 < p.size() && i + 1 < h.size(); ++i)
        if (p[i].name == h[i].name) allDifferent = false;
    check(allDifferent, "every teaching tab differs between the two languages");
    check(p.back().name == h.back().name, "both end on a tab called reference");

    // ---- HolyC documents mention the things that make it HolyC -----------
    std::string all;
    for (const auto& t : h)
        for (const auto& e : t.entries) all += e.title + "\n" + e.body + "\n";
    const char* must[] = { "U0", "I64", "U8", "CTask", "CDC", "Spawn",
                           "PopUpNoYes", "PopUpOk", "Refresh", "ring 0",
                           "DolDoc", "FAT" };
    for (const char* m : must)
        check(all.find(m) != std::string::npos,
              std::string("the HolyC tutorial covers ") + m);

    // ---- the same five token kinds are used by both colourers ------------
    {
        auto pt = pfox::colourLine("createwindow name:app w:400");
        check(hasKind(pt, pfox::TokKind::Keyword, "createwindow"),
              "pfox: createwindow is a keyword");
        check(hasKind(pt, pfox::TokKind::Property, "name"),
              "pfox: name is a property");

        bool blk = false;
        auto ht = pfox::colourLineHolyC("U0 Hello(I64 n)", blk);
        check(hasKind(ht, pfox::TokKind::Property, "U0"), "holyc: U0 is a type");
        check(hasKind(ht, pfox::TokKind::Property, "I64"), "holyc: I64 is a type");
        check(hasKind(ht, pfox::TokKind::Action, "Hello"),
              "holyc: a name before ( reads as a call");
        check(!blk, "holyc: a plain line does not open a comment");
    }

    // ---- HolyC block comments span lines, pfox has none -------------------
    {
        bool blk = false;
        auto t1 = pfox::colourLineHolyC("/* a comment", blk);
        check(blk, "an unterminated /* leaves the colourer in a comment");
        check(hasKind(t1, pfox::TokKind::Comment), "and the line is coloured as one");
        auto t2 = pfox::colourLineHolyC("still inside */ U0 x", blk);
        check(!blk, "and */ closes it");
        check(hasKind(t2, pfox::TokKind::Property, "U0"),
              "code after */ is coloured normally");
    }

    // ---- DolDoc stays visible as its own thing ---------------------------
    {
        bool blk = false;
        auto t = pfox::colourLineHolyC("$FG,5$Title$FG$", blk);
        check(hasKind(t, pfox::TokKind::Widget), "DolDoc $...$ gets its own colour");
    }

    // ---- one document type serves both -----------------------------------
    {
        pfox::EditorDoc d = pfox::EditorDoc::fromText("U0 A()\n{\n}\n");
        check(d.lines.size() == 4, "the HolyC editor uses the same document type");
        pfox::EditorDoc ind = pfox::EditorDoc::fromText("    U0 A()\n");
        ind.caretLine = 0; ind.caretCol = 10;
        ind.newline();
        check(ind.lines[1].find("    ") == 0 && ind.lines[1].size() == 4,
              "and the same auto-indent");
    }

    // ---- the status bar is a pfox compile; HolyC says so honestly --------
    {
        pfox::EditorDoc d = pfox::EditorDoc::fromText("createwindow name:a\n");
        pfox::Status st = pfox::compileStatus(d);
        check(st.ok && st.windows == 1, "pfox documents produce a status");
    }

    std::printf("\n%s\n", g_fail ? "FAILURES" : "both editors are the same UI");
    return g_fail ? 1 : 0;
}
