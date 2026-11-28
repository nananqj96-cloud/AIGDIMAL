// ============================================================================
//  foxxy/tools/check_examples.cpp -- every shipped .pfox must compile.
//
//  An example that does not run is worse than no example: it is the first
//  thing a beginner opens. This walks foxxy/examples and fails the build on
//  any program the parser rejects.
// ============================================================================
#include "pfox.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

int main(int argc, char** argv)
{
    const char* dir = argc > 1 ? argv[1] : "foxxy/examples";
    int fails = 0, n = 0;
    for (const auto& e : std::filesystem::directory_iterator(dir))
    {
        if (e.path().extension() != ".pfox") continue;
        std::ifstream f(e.path());
        std::stringstream ss;
        ss << f.rdbuf();
        pfox::Result r = pfox::compile(ss.str());
        ++n;
        if (r.ok())
            std::printf("PASS  %s\n", e.path().filename().c_str());
        else
        {
            ++fails;
            std::printf("FAIL  %s (line %d: %s)\n", e.path().filename().c_str(),
                        r.errors[0].line, r.errors[0].message.c_str());
        }
    }
    std::printf("\n%s (%d examples)\n",
                fails ? "FAILURES" : "every shipped example compiles", n);
    return fails ? 1 : 0;
}
