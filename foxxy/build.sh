#!/bin/sh
# Build and verify everything in foxxyOS that can be verified off-target.
#
# The HolyC source cannot be compiled here -- there is no TempleOS. What can be
# checked is checked harder to compensate: the language, the tutorial, the
# editors, the palette, and that the HolyC sources only call functions that
# actually exist in the TempleOS tree.
set -e
cd "$(dirname "$0")/.."
CXX=${CXX:-g++}
FLAGS="-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Ifoxxy/pfox"
SRC="foxxy/pfox/compile.cpp foxxy/pfox/tutorial.cpp foxxy/pfox/tutorial_holyc.cpp foxxy/pfox/editor.cpp"
mkdir -p build/foxxy

echo "[1/10] the pfox language"
$CXX $FLAGS $SRC foxxy/pfox/test_pfox.cpp -o build/foxxy/test_pfox
build/foxxy/test_pfox | tail -1

echo "[2/10] the pfox tutorial is complete, and every example compiles"
$CXX $FLAGS $SRC foxxy/pfox/test_tutorial.cpp -o build/foxxy/test_tutorial
build/foxxy/test_tutorial | tail -1

echo "[3/10] two editors, one UI"
$CXX $FLAGS $SRC foxxy/pfox/test_editors.cpp -o build/foxxy/test_editors
build/foxxy/test_editors | tail -1

echo "[4/10] the HolyC theme matches the rendered design"
python3 foxxy/tools/check_palette.py | tail -1

echo "[5/10] the HolyC sources only call functions TempleOS really has"
python3 foxxy/tools/check_holyc.py | tail -1

echo "[6/10] generated HolyC is current"
python3 foxxy/tools/gen_tutorial.py --check
python3 foxxy/tools/gen_pfoxwords.py --check

echo "[7/10] every shipped example compiles"
$CXX $FLAGS foxxy/pfox/compile.cpp foxxy/tools/check_examples.cpp -o build/foxxy/check_examples
build/foxxy/check_examples foxxy/examples | tail -1

echo "[8/10] the interpreter handles every word the compiler does"
python3 foxxy/tools/check_pfox_parity.py | tail -1

echo "[9/10] booting lands on the dark desktop, and the include is inert"
python3 foxxy/tools/check_boot.py | tail -1

echo "[10/10] the browser re-creation uses the OS's own font, palette and words"
# No pipe here: a pipe turns the exit status into tail's, which is how a
# failing check can report "passed".
python3 tools/check_tos.py > build/foxxy/check_tos.log 2>&1 || { cat build/foxxy/check_tos.log; exit 1; }
tail -1 build/foxxy/check_tos.log
node tools/test_tos.js > build/foxxy/test_tos.log 2>&1 || { cat build/foxxy/test_tos.log; exit 1; }
tail -1 build/foxxy/test_tos.log

echo "[ui] rendering the screens"
$CXX $FLAGS $SRC foxxy/tools/mockui.cpp -o build/foxxy/mockui
build/foxxy/mockui build/foxxy >/dev/null

echo "[11/12] foxxyOS 3.0 in the browser: palette, font, dither ramps, one file"
# Same rule as above: no pipe, because a pipe reports tail's status and a
# failing gate would look like a passing one.
python3 tools/build_arch.py > build/foxxy/build_arch.log 2>&1 || { cat build/foxxy/build_arch.log; exit 1; }
python3 tools/build_arch.py --check >> build/foxxy/build_arch.log 2>&1 || { cat build/foxxy/build_arch.log; exit 1; }
python3 tools/check_arch.py > build/foxxy/check_arch.log 2>&1 || { cat build/foxxy/check_arch.log; exit 1; }
tail -1 build/foxxy/check_arch.log

echo "[12/12] the tiling, the shell, the editor and cava behave"
python3 tools/minify_arch.py > build/foxxy/minify_arch.log 2>&1 || { cat build/foxxy/minify_arch.log; exit 1; }
python3 tools/minify_arch.py --check >> build/foxxy/minify_arch.log 2>&1 || { cat build/foxxy/minify_arch.log; exit 1; }
tail -1 build/foxxy/minify_arch.log
python3 tools/test_site_routes.py
node tools/test_arch_loader.js > build/foxxy/test_arch_loader.log 2>&1 || { cat build/foxxy/test_arch_loader.log; exit 1; }
tail -1 build/foxxy/test_arch_loader.log
FOXY_BUNDLE=site/arch/js/core.min.js node tools/test_arch.js > build/foxxy/test_arch_min.log 2>&1 || { cat build/foxxy/test_arch_min.log; exit 1; }
tail -1 build/foxxy/test_arch_min.log
node tools/test_arch.js > build/foxxy/test_arch.log 2>&1 || { cat build/foxxy/test_arch.log; exit 1; }
tail -1 build/foxxy/test_arch.log

echo
echo "all foxxyOS checks passed"
