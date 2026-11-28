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

echo "[1/9] the pfox language"
$CXX $FLAGS $SRC foxxy/pfox/test_pfox.cpp -o build/foxxy/test_pfox
build/foxxy/test_pfox | tail -1

echo "[2/9] the pfox tutorial is complete, and every example compiles"
$CXX $FLAGS $SRC foxxy/pfox/test_tutorial.cpp -o build/foxxy/test_tutorial
build/foxxy/test_tutorial | tail -1

echo "[3/9] two editors, one UI"
$CXX $FLAGS $SRC foxxy/pfox/test_editors.cpp -o build/foxxy/test_editors
build/foxxy/test_editors | tail -1

echo "[4/9] the HolyC theme matches the rendered design"
python3 foxxy/tools/check_palette.py | tail -1

echo "[5/9] the HolyC sources only call functions TempleOS really has"
python3 foxxy/tools/check_holyc.py | tail -1

echo "[6/9] generated HolyC is current"
python3 foxxy/tools/gen_tutorial.py --check
python3 foxxy/tools/gen_pfoxwords.py --check

echo "[7/9] every shipped example compiles"
$CXX $FLAGS foxxy/pfox/compile.cpp foxxy/tools/check_examples.cpp -o build/foxxy/check_examples
build/foxxy/check_examples foxxy/examples | tail -1

echo "[8/9] the interpreter handles every word the compiler does"
python3 foxxy/tools/check_pfox_parity.py | tail -1

echo "[9/9] booting lands on the dark desktop, and the include is inert"
python3 foxxy/tools/check_boot.py | tail -1

echo "[ui] rendering the screens"
$CXX $FLAGS $SRC foxxy/tools/mockui.cpp -o build/foxxy/mockui
build/foxxy/mockui build/foxxy >/dev/null

echo
echo "all foxxyOS checks passed"
