// ============================================================================
//  foxxy/tools/dump_tutorial.cpp -- prints both tutorials in one flat format.
//
//  Used only by tools/gen_tutorial.py, which turns the output into HolyC so the
//  OS shows exactly the text the C++ tests verify. One definition, two
//  consumers.
// ============================================================================
#include "editor.h"
#include <cstdio>

int main()
{
    auto emit = [](const char* which, const std::vector<pfox::TutorialTab>& tabs)
    {
        for (const auto& t : tabs)
        {
            std::printf("@@%s|%s|%s\n", which, t.name.c_str(), t.intro.c_str());
            for (const auto& e : t.entries)
            {
                std::string body;
                for (char c : e.body)
                {
                    if (c == '\n') body += "\\n";     // a literal backslash-n
                    else           body += c;
                }
                std::printf("@@%s|%s|%d|%s\n", which, e.title.c_str(),
                            (int)e.isReference, body.c_str());
            }
        }
    };
    emit("PF", pfox::tutorial());
    emit("HC", pfox::tutorialHolyC());
    return 0;
}
