
set -u
cd "$(dirname "$0")/.."
CXX="${CXX:-clang++}"
mkdir -p Build/tests
# Les tests jouent des centaines de matchs : -O2, et tous en même temps.
un_test() {
    src="$1"; nom="$(basename "$src" .cpp)"
    if ! "$CXX" -std=c++17 -O2 -Wall -Wextra -nostdlib++ -o "Build/tests/$nom" "$src" 2>"Build/tests/$nom.log"; then
        echo "ECHEC  $nom (compilation, voir Build/tests/$nom.log)"; return 1
    fi
    "Build/tests/$nom"; code=$?
    if [ $code -eq 0 ]; then echo "OK     $nom"; else echo "ECHEC  $nom (controle $code)"; fi
    return $code
}
echec=0; pids=""
for src in tests/test_*.cpp; do un_test "$src" & pids="$pids $!"; done
for p in $pids; do wait "$p" || echec=1; done
exit $echec
