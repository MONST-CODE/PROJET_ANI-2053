
set -u
cd "$(dirname "$0")/.."
CXX="${CXX:-clang++}"
mkdir -p Build/tests
echec=0
for src in tests/test_*.cpp; do
    nom="$(basename "$src" .cpp)"
    if ! "$CXX" -std=c++17 -Wall -Wextra -nostdlib++ -o "Build/tests/$nom" "$src" 2>"Build/tests/$nom.log"; then
        echo "ECHEC  $nom (compilation, voir Build/tests/$nom.log)"; echec=1; continue
    fi
    "Build/tests/$nom"; code=$?
    if [ $code -eq 0 ]; then echo "OK     $nom"; else echo "ECHEC  $nom (controle $code)"; echec=1; fi
done
exit $echec
