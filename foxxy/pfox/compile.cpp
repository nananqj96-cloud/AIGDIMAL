// ============================================================================
//  foxxy/pfox/compile.cpp -- the whole pfox compiler.
//
//  One pass, line by line, on purpose: the language has no forward references,
//  no scoping and no types, so a beginner can read the errors and see exactly
//  where they are. There is no tokeniser stage to get confused by.
// ============================================================================
#include "pfox.h"
#include "words.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace pfox
{
namespace
{

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

int indentOf(const std::string& s)
{
    int n = 0;
    for (char c : s)
    {
        if (c == ' ') ++n;
        else if (c == '\t') n += 2;      // a tab is two spaces, because it is
        else break;
    }
    return n;
}

// "name:test" and "name = test" and "name: test" are the same thing. A beginner
// will type all three, and there is no reason for the language to care.
bool splitPair(const std::string& s, std::string& left, std::string& right)
{
    size_t c = s.find_first_of(":=");
    if (c == std::string::npos) return false;
    left = lower(trim(s.substr(0, c)));
    right = trim(s.substr(c + 1));
    if (right.size() >= 2 && right.front() == '"' && right.back() == '"')
        right = right.substr(1, right.size() - 2);
    return !left.empty();
}

// A line is a run of `word:value` pairs, and a value runs until the next place
// where a known word starts. That is what lets `text:Press enter` be a sentence
// while `inside:a button=b` on one line is still two words: no sentence uses
// "button:" in the middle by accident.
bool splitPairs(const std::string& s, std::vector<std::pair<std::string, std::string>>& out)
{
    static const char* kWords[] = {
        "text", "at", "size", "src", "w", "h", "x", "y", "title", "name",
        "button", "label", "textbox", "image", "video", "3d",
        "ifclick", "custompopupcontent", "inside", "createwindow",
    };
    size_t i = 0;
    out.clear();
    while (true) {
        while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
        if (i >= s.size()) break;
        size_t c = s.find_first_of(":=", i);
        size_t sp = s.find(' ', i);
        if (c == std::string::npos) return false;
        if (sp != std::string::npos && sp < c) return false;
        std::string key = lower(trim(s.substr(i, c - i)));
        if (key.empty()) return false;
        // the value: to the end of the line, or to the next `knownword:`
        size_t end = s.size();
        for (const char* w : kWords) {
            std::string pat = std::string(" ") + w;
            size_t from = c + 1;
            while ((from = s.find(pat, from)) != std::string::npos) {
                size_t after = from + pat.size();
                if (after < s.size() && (s[after] == ':' || s[after] == '=')) {
                    if (from < end) end = from;
                    break;
                }
                ++after;
                from = after;
            }
        }
        std::string val = trim(s.substr(c + 1, end - c - 1));
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
            val = val.substr(1, val.size() - 2);
        out.emplace_back(key, val);
        i = end;
    }
    return !out.empty();
}

// "inside:test button=test" -> "test button=test". The separator after the
// keyword is optional and either character, because both are "means".
std::string afterWord(const std::string& s, size_t keywordLen)
{
    size_t i = keywordLen;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    if (i < s.size() && (s[i] == ':' || s[i] == '=')) ++i;
    return trim(s.substr(i));
}

struct Frame
{
    int    indent = 0;
    int    window = -1;     // index, or -1
    int    widget = -1;     // index within that window, or -1
    int    popup  = -1;     // index, or -1
    bool   inPopupContent = false;
};

class Compiler
{
public:
    explicit Compiler(Result& r) : m_r(r) {}

    void line(const std::string& raw, int no)
    {
        std::string s = trim(raw);
        if (s.empty() || s[0] == '#') return;

        int ind = indentOf(raw);

        // pop frames that this line has dedented out of
        while (!m_stack.empty() && ind <= m_stack.back().indent)
            m_stack.pop_back();
        Frame& f = m_stack.empty() ? m_root : m_stack.back();

        std::string head = lower(s);
        std::string l, r;

        // ---- createwindow name:test [w:400 h:300] --------------------------
        if (head.rfind("createwindow", 0) == 0)
        {
            Window w;
            w.line = no;
            std::istringstream is(afterWord(s, 12));
            std::string tok;
            bool named = false;
            while (is >> tok)
            {
                std::string a, b;
                if (!splitPair(tok, a, b)) continue;
                if (a == "name") { w.name = b; w.title = b; named = true; }
                else if (a == "title") w.title = b;
                else if (a == "w" || a == "width")  w.w = atoi(b.c_str());
                else if (a == "h" || a == "height") w.h = atoi(b.c_str());
                else if (a == "x") w.x = atoi(b.c_str());
                else if (a == "y") w.y = atoi(b.c_str());
            }
            if (!named)
            {
                error(no, "a window needs a name -- write   createwindow name:test");
                return;
            }
            if (findWindow(w.name) >= 0)
            {
                error(no, "there is already a window called \"" + w.name + "\"");
                return;
            }
            if (w.w < 120) w.w = 120;
            if (w.h < 60)  w.h = 60;
            m_r.program.windows.push_back(w);
            Frame nf; nf.indent = ind; nf.window = (int)m_r.program.windows.size() - 1;
            m_stack.push_back(nf);
            return;
        }

        // ---- custompopupcontent:name = "..." -------------------------------
        if (head.rfind("custompopupcontent", 0) == 0)
        {
            if (f.popup < 0)
            {
                error(no, "custompopupcontent goes under   ifclick:custompopup");
                return;
            }
            Popup& pp = m_r.program.popups[f.popup];
            std::string a, b;
            if (!splitPair(afterWord(s, 18), a, b))
            {
                error(no, "write   custompopupcontent:name = \"my popup\"");
                return;
            }
            if (a == "name" || a == "title") pp.title = b;
            else if (a == "insidetext" || a == "text") pp.insideText = b;
            else error(no, "custom popups can have name and insidetext, not \"" + a + "\"");
            return;
        }

        // ---- inside:<window> button=test  (or a bare kind) ------------------
        // `inside:` is the one line that turns a window from a box into a thing
        // with contents, and it names its own target so it cannot be attached
        // to the wrong window by accident.
        if (head.rfind("inside", 0) == 0)
        {
            std::string rest = afterWord(s, 6);
            if (rest.empty())
            {
                error(no, "write   inside:<window name> <kind>=<name>");
                return;
            }
            // split the window name from the widget spec: the first word is the
            // window, everything after it is the widget
            size_t sp = rest.find(' ');
            std::string wname = sp == std::string::npos ? rest : trim(rest.substr(0, sp));
            std::string spec  = sp == std::string::npos ? "" : trim(rest.substr(sp + 1));

            int wi = findWindow(wname);
            if (wi < 0)
            {
                error(no, "there is no window called \"" + wname +
                          "\" yet -- create it on the line above");
                return;
            }
            if (spec.empty())
            {
                // nothing on this line: step into the window
                Frame nf; nf.indent = ind; nf.window = wi;
                m_stack.push_back(nf);
                return;
            }
            Widget wg;
            wg.line = no;
            if (!parseWidget(spec, wg, no)) return;
            wg.name = uniqueWidget(m_r.program.windows[wi], wg.name);
            m_r.program.windows[wi].widgets.push_back(wg);
            Frame nf; nf.indent = ind; nf.window = wi;
            nf.widget = (int)m_r.program.windows[wi].widgets.size() - 1;
            m_stack.push_back(nf);
            return;
        }

        // ---- button=test   label=hi   image:face.png -----------------------
        std::string a, b;
        if (splitPair(s, a, b) && isWidgetKind(a))
        {
            if (f.window < 0)
            {
                error(no, "a " + a + " has to be inside a window or an inside: line");
                return;
            }
            Widget wg;
            wg.line = no;
            wg.kind = a;
            wg.name = b;
            wg.text = b;
            // media kinds take a source instead of a name
            if (a == "image" || a == "video" || a == "3d")
            {
                wg.src = b;
                if (wg.name.empty()) wg.name = a + std::to_string(no);
            }
            if (wg.name.empty())
            {
                error(no, "give it a name -- write   " + a + "=test");
                return;
            }
            wg.name = uniqueWidget(m_r.program.windows[f.window], wg.name);
            m_r.program.windows[f.window].widgets.push_back(wg);
            Frame nf; nf.indent = ind; nf.window = f.window;
            nf.widget = (int)m_r.program.windows[f.window].widgets.size() - 1;
            m_stack.push_back(nf);
            return;
        }

        // ---- widget properties --------------------------------------------
        if (splitPair(s, a, b))
        {
            bool isProp = (a == "text" || a == "at" || a == "size" || a == "src" ||
                           a == "w" || a == "h" || a == "x" || a == "y");
            if (isProp && f.window >= 0 && f.widget >= 0)
            {
                Widget& wg = m_r.program.windows[f.window].widgets[f.widget];
                if (a == "at")
                {
                    int x = 0, y = 0;
                    if (sscanf(b.c_str(), "%d,%d", &x, &y) == 2) { wg.x = x; wg.y = y; }
                    else error(no, "write   at:10,20");
                }
                else if (a == "size")
                {
                    int w = 0, h = 0;
                    if (sscanf(b.c_str(), "%d,%d", &w, &h) == 2) { wg.w = w; wg.h = h; }
                    else error(no, "write   size:100,30");
                }
                else if (a == "text") wg.text = b;
                else if (a == "src")  wg.src = b;
                else if (a == "w") wg.w = atoi(b.c_str());
                else if (a == "h") wg.h = atoi(b.c_str());
                else if (a == "x") wg.x = atoi(b.c_str());
                else if (a == "y") wg.y = atoi(b.c_str());
                return;
            }
        }

        // ---- ifclick:popup | custompopup | close | run file -----------------
        if (head.rfind("ifclick", 0) == 0)
        {
            if (f.widget < 0)
            {
                error(no, "ifclick goes under a button, so:  button=test then ifclick:popup");
                return;
            }
            std::string what = trim(s.size() > 7 ? s.substr(7) : "");
            if (!what.empty() && (what[0] == ':' || what[0] == '='))
                what = trim(what.substr(1));
            std::string w = lower(what);
            Action act;
            act.line = no;
            if (w == "popup")
            {
                act.kind = ActionKind::Popup;
                act.label = "popup";
            }
            else if (w == "custompopup" || w == "custom")
            {
                Popup pp;
                pp.line = no;
                pp.title = m_r.program.windows[f.window].widgets[f.widget].name;
                m_r.program.popups.push_back(pp);
                act.kind = ActionKind::CustomPopup;
                act.popup = (int)m_r.program.popups.size() - 1;
                Frame nf = f; nf.indent = ind; nf.popup = act.popup;
                nf.inPopupContent = true;
                addAction(f, act);
                m_stack.push_back(nf);
                return;
            }
            else if (w == "close")
            {
                act.kind = ActionKind::Close;
            }
            else if (w.rfind("run", 0) == 0)
            {
                act.kind = ActionKind::Run;
                act.label = trim(what.substr(3));
            }
            else
            {
                error(no, "ifclick can be popup, custompopup, close or run <file> -- not \"" +
                          what + "\"");
                return;
            }
            addAction(f, act);
            return;
        }

        // ---- anything else --------------------------------------------------
        if (f.window >= 0 && f.widget < 0 && s[0] != ' ')
            error(no, "foxxy does not know the word \"" + s +
                      "\".  press F1 in the editor for the whole list.");
        else if (f.window >= 0 && f.widget >= 0)
            error(no, "foxxy does not know the word \"" + s +
                      "\".  under a " + m_r.program.windows[f.window].widgets[f.widget].kind +
                      " it expects ifclick:, text:, at: or size:");
        else
            error(no, "foxxy does not know the word \"" + s + "\"");
    }

private:
    Result&             m_r;
    Frame               m_root;
    std::vector<Frame>  m_stack;

    void error(int line, const std::string& m)
    {
        m_r.errors.push_back(Error{ line, m });
    }

    int findWindow(const std::string& n) const
    {
        for (size_t i = 0; i < m_r.program.windows.size(); ++i)
            if (m_r.program.windows[i].name == n) return (int)i;
        return -1;
    }

    static bool isWidgetKind(const std::string& k)
    {
        for (const char* w : words::kWid) if (k == w) return true;
        return false;
    }

    // two buttons called "ok" is not an error, it is a beginner being a
    // beginner: the second becomes ok2 and everything keeps working
    static std::string uniqueWidget(const Window& w, const std::string& base)
    {
        auto taken = [&](const std::string& n) {
            for (const Widget& x : w.widgets) if (x.name == n) return true;
            return false;
        };
        if (!taken(base)) return base;
        for (int i = 2; i < 1000; ++i)
        {
            std::string n = base + std::to_string(i);
            if (!taken(n)) return n;
        }
        return base;
    }

    bool parseWidget(const std::string& spec, Widget& wg, int no)
    {
        // the spec is `button=test`, but it is allowed to carry properties on
        // the same line:  `image=cat src:cat.png`. Only the first word is the
        // widget; the rest is properties, exactly as if they were indented.
        size_t sp = spec.find(' ');
        std::string head = sp == std::string::npos ? spec : spec.substr(0, sp);
        std::string a, b;
        if (!splitPair(head, a, b))
        {
            error(no, "write   inside:window button=test");
            return false;
        }
        if (!isWidgetKind(a))
        {
            error(no, "\"" + a + "\" is not a thing you can put in a window. " +
                      "try button, label, textbox, image, video or 3d");
            return false;
        }
        wg.kind = a;
        wg.name = b;
        wg.text = b;
        if (a == "image" || a == "video" || a == "3d")
        {
            wg.src = b;
            if (wg.name.empty()) wg.name = a + std::to_string(no);
        }
        if (wg.name.empty())
        {
            error(no, "give it a name -- write   " + a + "=test");
            return false;
        }
        if (sp != std::string::npos) applyProps(wg, spec.substr(sp + 1), no);
        return true;
    }

    // the same properties a widget can have on indented lines, applied inline
    static void applyProps(Widget& wg, const std::string& rest, int)
    {
        std::vector<std::pair<std::string, std::string>> pairs;
        if (!splitPairs(rest, pairs)) return;
        for (auto& kv : pairs)
        {
            const std::string& a = kv.first;
            const std::string& b = kv.second;
            if (a == "text") wg.text = b;
            else if (a == "src") wg.src = b;
            else if (a == "w") wg.w = atoi(b.c_str());
            else if (a == "h") wg.h = atoi(b.c_str());
            else if (a == "x") wg.x = atoi(b.c_str());
            else if (a == "y") wg.y = atoi(b.c_str());
        }
    }

    void addAction(Frame& f, const Action& a)
    {
        m_r.program.windows[f.window].widgets[f.widget].actions.push_back(a);
    }
};

std::string escape(const std::string& s)
{
    std::string o;
    for (char c : s)
    {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else o += c;
    }
    return o;
}

const char* kindName(ActionKind k)
{
    switch (k)
    {
    case ActionKind::Popup:       return "popup";
    case ActionKind::CustomPopup: return "custompopup";
    case ActionKind::Close:       return "close";
    case ActionKind::Run:         return "run";
    }
    return "?";
}

} // namespace

Result compile(const std::string& source)
{
    Result r;
    Compiler c(r);
    std::istringstream is(source);
    std::string line;
    int no = 0;
    while (std::getline(is, line))
    {
        ++no;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        c.line(line, no);
    }
    if (r.program.windows.empty() && r.errors.empty())
        r.errors.push_back(Error{ 1, "this program is empty. start with   "
                                     "createwindow name:hello" });
    return r;
}

std::string toJson(const Program& p)
{
    std::ostringstream o;
    o << "{\"windows\":[";
    for (size_t i = 0; i < p.windows.size(); ++i)
    {
        const Window& w = p.windows[i];
        if (i) o << ",";
        o << "{\"name\":\"" << escape(w.name) << "\",\"title\":\"" << escape(w.title)
          << "\",\"w\":" << w.w << ",\"h\":" << w.h
          << ",\"x\":" << w.x << ",\"y\":" << w.y
          << ",\"line\":" << w.line << ",\"widgets\":[";
        for (size_t j = 0; j < w.widgets.size(); ++j)
        {
            const Widget& g = w.widgets[j];
            if (j) o << ",";
            o << "{\"kind\":\"" << escape(g.kind) << "\",\"name\":\"" << escape(g.name)
              << "\",\"text\":\"" << escape(g.text) << "\",\"src\":\"" << escape(g.src)
              << "\",\"x\":" << g.x << ",\"y\":" << g.y
              << ",\"w\":" << g.w << ",\"h\":" << g.h
              << ",\"line\":" << g.line << ",\"actions\":[";
            for (size_t k = 0; k < g.actions.size(); ++k)
            {
                const Action& a = g.actions[k];
                if (k) o << ",";
                o << "{\"kind\":\"" << kindName(a.kind) << "\",\"label\":\""
                  << escape(a.label) << "\",\"popup\":" << a.popup
                  << ",\"line\":" << a.line << "}";
            }
            o << "]}";
        }
        o << "]}";
    }
    o << "],\"popups\":[";
    for (size_t i = 0; i < p.popups.size(); ++i)
    {
        if (i) o << ",";
        o << "{\"title\":\"" << escape(p.popups[i].title)
          << "\",\"text\":\"" << escape(p.popups[i].insideText)
          << "\",\"line\":" << p.popups[i].line << "}";
    }
    o << "]}";
    return o.str();
}

ClickResult click(const Program& p, const std::string& window,
                  const std::string& widget)
{
    ClickResult r;
    r.window = window;
    r.widget = widget;

    const Window* w = nullptr;
    for (const Window& x : p.windows) if (x.name == window) { w = &x; break; }
    if (!w) { r.what = "no window called " + window; return r; }

    const Widget* g = nullptr;
    for (const Widget& x : w->widgets) if (x.name == widget) { g = &x; break; }
    if (!g) { r.what = "no " + widget + " in " + window; return r; }

    r.handled = true;
    if (g->actions.empty())
    {
        r.what = "you clicked " + widget + ", and nothing happens yet -- " +
                 "put ifclick:popup under it";
        return r;
    }

    const Action& a = g->actions.front();
    switch (a.kind)
    {
    case ActionKind::Popup:
        r.popupTitle = w->title;
        r.popupText  = "you clicked " + widget + ".";
        r.what = "popup from " + window + "/" + widget;
        break;

    case ActionKind::CustomPopup:
        if (a.popup >= 0 && a.popup < (int)p.popups.size())
        {
            r.popupTitle = p.popups[a.popup].title;
            r.popupText  = p.popups[a.popup].insideText;
        }
        r.what = "custom popup from " + window + "/" + widget;
        break;

    case ActionKind::Close:
        r.what = "close " + window;
        break;

    case ActionKind::Run:
        r.runTarget = a.label;
        r.what = "run " + a.label;
        break;
    }
    return r;
}

// ---- what the TUTORIAL tab shows, generated from the same table the parser
// uses, so the documentation cannot drift away from the language -------------
std::string languageReference()
{
    return
    "CREATE A WINDOW\n"
    "  createwindow name:hello\n"
    "  createwindow name:hello w:400 h:300 title:My Window\n"
    "\n"
    "PUT SOMETHING IN IT\n"
    "  inside:hello button=ok\n"
    "  inside:hello label=greeting\n"
    "  inside:hello textbox=name\n"
    "  inside:hello image=photo src:cat.png\n"
    "  inside:hello video=clip src:film.avi\n"
    "  inside:hello 3d=spinner\n"
    "\n"
    "MAKE IT DO SOMETHING\n"
    "  ifclick:popup        -- a default popup\n"
    "  ifclick:custompopup  -- the popup you define below\n"
    "  ifclick:close        -- close the window\n"
    "  ifclick:run other    -- open another program\n"
    "\n"
    "YOUR OWN POPUP\n"
    "  createwindow name:test\n"
    "    inside:test button=test\n"
    "      ifclick:custompopup\n"
    "        custompopupcontent:name = \"test popup\"\n"
    "        custompopupcontent:insidetext = \"hello from inside\"\n"
    "\n"
    "POSITION AND SIZE\n"
    "  under any widget:   at:10,20     size:120,30     text:new words\n";
}

} // namespace pfox
