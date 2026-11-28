// ============================================================================
//  foxxy/pfox/editor.cpp -- the editor's model half: colouring, the document,
//  and compile-on-type. No drawing here, so it is all testable.
// ============================================================================
#include "editor.h"

#include <algorithm>
#include <cctype>

namespace pfox
{
namespace
{

bool isWordChar(char c)
{
    return std::isalnum((unsigned char)c) || c == '_' || c == '-';
}

bool iequal(const std::string& a, const char* b)
{
    size_t i = 0;
    for (; i < a.size() && b[i]; ++i)
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
            return false;
    return i == a.size() && b[i] == 0;
}

bool isKeyword(const std::string& w)
{
    return iequal(w, "createwindow") || iequal(w, "inside") ||
           iequal(w, "ifclick")      || iequal(w, "custompopupcontent");
}

bool isWidget(const std::string& w)
{
    return iequal(w, "button") || iequal(w, "label") || iequal(w, "textbox") ||
           iequal(w, "image")  || iequal(w, "video") || iequal(w, "3d");
}

bool isProperty(const std::string& w)
{
    return iequal(w, "text") || iequal(w, "at") || iequal(w, "size") ||
           iequal(w, "src")  || iequal(w, "w")  || iequal(w, "h") ||
           iequal(w, "x")    || iequal(w, "y")  || iequal(w, "name") ||
           iequal(w, "title") || iequal(w, "insidetext");
}

bool isAction(const std::string& w)
{
    return iequal(w, "popup") || iequal(w, "custompopup") || iequal(w, "close") ||
           iequal(w, "run")   || iequal(w, "custom");
}

} // namespace

std::vector<Token> colourLine(const std::string& line)
{
    std::vector<Token> out;

    size_t i = 0;
    bool expectLeft = true;         // before the colon: a keyword or property
    while (i < line.size())
    {
        char c = line[i];
        if (std::isspace((unsigned char)c)) { ++i; continue; }

        // a # anywhere starts a note that runs to the end of the line
        if (c == '#')
        {
            Token t; t.start = (int)i; t.len = (int)(line.size() - i);
            t.kind = TokKind::Comment; t.text = line.substr(i);
            out.push_back(t);
            return out;
        }

        if (c == ':' || c == '=')
        {
            Token t; t.start = (int)i; t.len = 1; t.kind = TokKind::Punct; t.text = ":";
            out.push_back(t);
            ++i;
            expectLeft = false;
            continue;
        }

        if (c == '"')
        {
            size_t j = i + 1;
            while (j < line.size() && !(line[j] == '"' && line[j - 1] != '\\')) ++j;
            if (j < line.size()) ++j;
            Token t; t.start = (int)i; t.len = (int)(j - i);
            t.kind = TokKind::Plain; t.text = line.substr(i, j - i);
            out.push_back(t);
            i = j;
            continue;
        }

        if (isWordChar(c))
        {
            size_t j = i;
            while (j < line.size() && isWordChar(line[j])) ++j;
            std::string w = line.substr(i, j - i);
            TokKind k = TokKind::Plain;
            if (expectLeft)
            {
                if (isKeyword(w))      k = TokKind::Keyword;
                else if (isProperty(w)) k = TokKind::Property;
            }
            else
            {
                if (isAction(w))      k = TokKind::Action;
                else if (isWidget(w)) k = TokKind::Widget;
            }
            // a widget or action word can also appear on the right of a bare
            // `inside:app button=ok`, where it is the left of the next pair
            if (k == TokKind::Plain && (isWidget(w) || isAction(w)))
                k = isWidget(w) ? TokKind::Widget : TokKind::Action;
            Token t; t.start = (int)i; t.len = (int)(j - i); t.kind = k; t.text = w;
            out.push_back(t);
            i = j;
            expectLeft = true;
            continue;
        }

        if (std::isdigit((unsigned char)c))
        {
            size_t j = i;
            while (j < line.size() && (std::isdigit((unsigned char)line[j]) || line[j] == ',')) ++j;
            Token t; t.start = (int)i; t.len = (int)(j - i);
            t.kind = TokKind::Number; t.text = line.substr(i, j - i);
            out.push_back(t);
            i = j;
            continue;
        }

        Token t; t.start = (int)i; t.len = 1; t.kind = TokKind::Plain;
        t.text = std::string(1, c);
        out.push_back(t);
        ++i;
    }
    return out;
}

unsigned colourOf(TokKind k)
{
    switch (k)
    {
    case TokKind::Keyword:  return 0xFF9E3D;   // amber -- the OS colour
    case TokKind::Property: return 0x7FD1E8;   // cyan
    case TokKind::Action:   return 0xE86A5C;   // red
    case TokKind::Widget:   return 0xC79BF0;   // violet
    case TokKind::Punct:    return 0x7A828E;   // dim
    case TokKind::Comment:  return 0x5A636E;   // dimmer, and it stays dim
    case TokKind::Number:   return 0x9BD37F;   // green
    case TokKind::Plain:    break;
    }
    return 0xD8DCE4;
}

// ---- HolyC colouring -------------------------------------------------------
// TempleOS's own language. Keywords, the built-in types, DolDoc's $...$
// escapes (which are a real part of any HolyC source on disk), // comments and
// /* ... */ block comments, which is the one thing pfox does not have.
static bool hcKeyword(const std::string& w)
{
    static const char* kw[] = {
        "if","else","while","do","for","switch","case","default","break",
        "continue","return","goto","class","extern","public","define","import",
        "try","catch","throw","lock","no_warn","interrupt","argpop","haser",
        "union","lastclass","sizeof","offset","sub_switch","switch",
    };
    for (const char* k : kw) if (iequal(w, k)) return true;
    return false;
}

static bool hcType(const std::string& w)
{
    // the primitives, then the four structures a beginner actually touches
    static const char* ty[] = {
        "U0","U8","U16","U32","U64","I8","I16","I32","I64","F64","Bool","U1",
        "CTask","CDC","CDoc","CDocEntry","CCtrl","CWin","CMenu","CBinFile",
        "CColor","CTaskSettings","CHeapCtrl"
    };
    for (const char* k : ty) if (iequal(w, k)) return true;
    return false;
}

static bool hcBuiltin(const std::string& w)
{
    static const char* bn[] = {
        "Print","DocPrint","MStrPrint","StrNew","Free","MAlloc","CAlloc",
        "PopUpOk","PopUpNoYes","PopUpGetStr","PopUpGetI64","Spawn","Kill",
        "Exit","GrRect","GrLine","GrPrint","GrText","DCFill","DCRect",
        "GrPlot","DocPut","DocNew","Ed","View","Refresh","RegWrite","Cd",
        "TempStr","StrCpy","StrCmp","MemCpy","MemSet","Now","GetCurTime"
    };
    for (const char* k : bn) if (iequal(w, k)) return true;
    return false;
}

std::vector<Token> colourLineFor(Lang lang, const std::string& line,
                                 bool& inBlockComment)
{
    if (lang == Lang::Pf) return colourLine(line);
    return colourLineHolyC(line, inBlockComment);
}

std::vector<Token> colourLineHolyC(const std::string& line, bool& inBlock)
{
    std::vector<Token> out;
    size_t i = 0;

    // continuation of a /* ... */ that started on an earlier line
    if (inBlock)
    {
        size_t e = line.find("*/");
        size_t n = (e == std::string::npos) ? line.size() : e + 2;
        Token t; t.start = 0; t.len = (int)n; t.kind = TokKind::Comment;
        t.text = line.substr(0, n);
        out.push_back(t);
        if (e == std::string::npos) return out;
        inBlock = false;
        i = n;
    }

    while (i < line.size())
    {
        char c = line[i];
        if (std::isspace((unsigned char)c)) { ++i; continue; }

        if (c == '/' && i + 1 < line.size() && line[i + 1] == '/')
        {
            Token t; t.start = (int)i; t.len = (int)(line.size() - i);
            t.kind = TokKind::Comment; t.text = line.substr(i);
            out.push_back(t);
            return out;
        }
        if (c == '/' && i + 1 < line.size() && line[i + 1] == '*')
        {
            size_t e = line.find("*/", i + 2);
            size_t n = (e == std::string::npos) ? line.size() : e + 2;
            Token t; t.start = (int)i; t.len = (int)(n - i);
            t.kind = TokKind::Comment; t.text = line.substr(i, n - i);
            out.push_back(t);
            if (e == std::string::npos) { inBlock = true; return out; }
            i = n;
            continue;
        }
        // DolDoc: $...$ is a formatting escape and is part of the source
        if (c == '$')
        {
            size_t j = line.find('$', i + 1);
            size_t n = (j == std::string::npos) ? line.size() : j + 1;
            Token t; t.start = (int)i; t.len = (int)(n - i);
            t.kind = TokKind::Widget; t.text = line.substr(i, n - i);
            out.push_back(t);
            i = n;
            continue;
        }
        if (c == '"')
        {
            size_t j = i + 1;
            while (j < line.size() && !(line[j] == '"' && line[j - 1] != '\\')) ++j;
            if (j < line.size()) ++j;
            Token t; t.start = (int)i; t.len = (int)(j - i);
            t.kind = TokKind::Number; t.text = line.substr(i, j - i);
            out.push_back(t);
            i = j;
            continue;
        }
        if (isWordChar(c))
        {
            size_t j = i;
            while (j < line.size() && isWordChar(line[j])) ++j;
            std::string w = line.substr(i, j - i);
            TokKind k = TokKind::Plain;
            // a name followed by ( is a call, and calls read as actions
            size_t k2 = j;
            while (k2 < line.size() && line[k2] == ' ') ++k2;
            if (hcType(w))         k = TokKind::Property;
            else if (hcKeyword(w)) k = TokKind::Keyword;
            else if (hcBuiltin(w)) k = TokKind::Action;
            else if (k2 < line.size() && line[k2] == '(') k = TokKind::Action;
            Token t; t.start = (int)i; t.len = (int)(j - i); t.kind = k; t.text = w;
            out.push_back(t);
            i = j;
            continue;
        }
        if (std::isdigit((unsigned char)c))
        {
            size_t j = i;
            while (j < line.size() && (std::isalnum((unsigned char)line[j]) || line[j] == '.'))
                ++j;
            Token t; t.start = (int)i; t.len = (int)(j - i);
            t.kind = TokKind::Number; t.text = line.substr(i, j - i);
            out.push_back(t);
            i = j;
            continue;
        }
        Token t; t.start = (int)i; t.len = 1; t.kind = TokKind::Punct;
        t.text = std::string(1, c);
        out.push_back(t);
        ++i;
    }
    return out;
}

bool hasBlockComment(const std::string& line)
{
    return line.find("/*") != std::string::npos;
}

// ---- the document ----------------------------------------------------------
EditorDoc EditorDoc::fromText(const std::string& text)
{
    EditorDoc d;
    std::string cur;
    for (char c : text)
    {
        if (c == '\n') { d.lines.push_back(cur); cur.clear(); }
        else if (c != '\r') cur += c;
    }
    d.lines.push_back(cur);
    if (d.lines.empty()) d.lines.push_back("");
    return d;
}

std::string EditorDoc::text() const
{
    std::string o;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        o += lines[i];
        if (i + 1 < lines.size()) o += '\n';
    }
    return o;
}

void EditorDoc::insert(char c)
{
    if (caretLine < 0 || caretLine >= (int)lines.size()) return;
    std::string& l = lines[caretLine];
    if (caretCol < 0) caretCol = 0;
    if (caretCol > (int)l.size()) caretCol = (int)l.size();
    l.insert(l.begin() + caretCol, c);
    ++caretCol;
    dirty = true;
}

void EditorDoc::newline()
{
    if (caretLine < 0 || caretLine >= (int)lines.size()) return;
    std::string& l = lines[caretLine];
    if (caretCol > (int)l.size()) caretCol = (int)l.size();
    std::string rest = l.substr(caretCol);
    l = l.substr(0, caretCol);

    // keep the indentation of the line above: the one thing every pfox program
    // depends on, so the editor should not make you retype it
    std::string ind;
    for (char c : l) { if (c == ' ') ind += ' '; else break; }
    lines.insert(lines.begin() + caretLine + 1, ind + rest);
    ++caretLine;
    caretCol = (int)ind.size();
    dirty = true;
}

void EditorDoc::remove()
{
    if (caretLine < 0 || caretLine >= (int)lines.size()) return;
    std::string& l = lines[caretLine];
    if (caretCol > 0 && caretCol <= (int)l.size())
    {
        l.erase(l.begin() + caretCol - 1);
        --caretCol;
    }
    else if (caretCol == 0 && caretLine > 0)
    {
        // join with the line above
        int prev = caretLine - 1;
        caretCol = (int)lines[prev].size();
        lines[prev] += l;
        lines.erase(lines.begin() + caretLine);
        caretLine = prev;
    }
    dirty = true;
}

void EditorDoc::moveUp()
{
    if (caretLine > 0) --caretLine;
    caretCol = std::min(caretCol, (int)lines[caretLine].size());
}
void EditorDoc::moveDown()
{
    if (caretLine + 1 < (int)lines.size()) ++caretLine;
    caretCol = std::min(caretCol, (int)lines[caretLine].size());
}
void EditorDoc::moveLeft()
{
    if (caretCol > 0) --caretCol;
    else if (caretLine > 0) { --caretLine; caretCol = (int)lines[caretLine].size(); }
}
void EditorDoc::moveRight()
{
    if (caretCol < (int)lines[caretLine].size()) ++caretCol;
    else if (caretLine + 1 < (int)lines.size()) { ++caretLine; caretCol = 0; }
}

// ---- compile-on-type -------------------------------------------------------
Status compileStatus(const EditorDoc& doc)
{
    Status s;
    Result r = compile(doc.text());
    s.json = toJson(r.program);
    s.windows = (int)r.program.windows.size();
    for (const auto& w : r.program.windows) s.widgets += (int)w.widgets.size();
    if (!r.ok())
    {
        s.ok = false;
        s.errorLine = r.errors.front().line;
        s.message = r.errors.front().message;
    }
    return s;
}

// ---- the tutorial pane -----------------------------------------------------
static void wrapInto(const std::string& text, int width, std::vector<std::string>& out)
{
    if (width < 20) width = 20;
    std::string line;
    std::string word;
    for (size_t i = 0; i <= text.size(); ++i)
    {
        char c = i < text.size() ? text[i] : '\n';
        if (c == '\n' || c == ' ')
        {
            if (!word.empty())
            {
                if ((int)(line.size() + word.size()) > width && !line.empty())
                {
                    out.push_back(line);
                    line.clear();
                }
                line += word;
                word.clear();
            }
            if (c == '\n')
            {
                out.push_back(line);
                line.clear();
            }
            else if (!line.empty() && line.back() != ' ')
                line += ' ';
        }
        else word += c;
    }
    if (!line.empty()) out.push_back(line);
}

std::vector<RichLine> tutorialRender(const TutorialTab& tab, int width)
{
    std::vector<RichLine> out;
    auto add = [&](const std::string& t, LineKind k, int ind = 0)
    {
        RichLine r; r.text = t; r.kind = k; r.indent = ind;
        out.push_back(r);
    };
    auto wrapAs = [&](const std::string& body, LineKind k, int ind, bool wrap)
    {
        if (!wrap)
        {
            // reference content is monospace and keeps its own columns
            std::string cur;
            for (char c : body)
            {
                if (c == '\n') { add(cur, k, ind); cur.clear(); }
                else cur += c;
            }
            if (!cur.empty()) add(cur, k, ind);
            return;
        }
        std::vector<std::string> w;
        wrapInto(body, width - ind, w);
        for (auto& l : w) add(l, k, ind);
    };

    if (!tab.intro.empty())
    {
        add("", LineKind::Blank);
        wrapAs(tab.intro, LineKind::Intro, 2, true);
        add("", LineKind::Blank);
    }
    for (const auto& e : tab.entries)
    {
        add(e.title, LineKind::Heading);
        add("", LineKind::Blank);
        wrapAs(e.body, e.isReference ? LineKind::Code : LineKind::Prose,
               e.isReference ? 0 : 2, !e.isReference);
        add("", LineKind::Blank);
    }
    return out;
}

} // namespace pfox
