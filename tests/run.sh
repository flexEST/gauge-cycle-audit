#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cxx=${CXX:-c++}
# CXXFLAGS is intentionally split into compiler arguments.
"$cxx" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Werror ${CXXFLAGS:-} src/main.cpp -o "$tmp/audit"
n=0
check() {
    expected=$1; shift
    actual=0
    "$tmp/audit" "$@" >"$tmp/out" 2>"$tmp/err" || actual=$?
    if [ "$actual" -ne "$expected" ]; then
        cat "$tmp/out" "$tmp/err"
        printf 'expected exit %s, got %s\n' "$expected" "$actual" >&2
        exit 1
    fi
    n=$((n+1))
}

check 1 examples/sweeps.csv 4 5 2
grep -Fx '0,2,2,2,1,sweep1,1,0,,,PASS' "$tmp/out"
grep -Fx '500,2,2,2,9,sweep2,6,3,,,HYSTERESIS;UP_REPEATABILITY' "$tmp/out"
grep -Fx '1000,2,1,1,1,sweep1,1,NA,,sweep2,INSUFFICIENT_PAIRS;MISSING_SWEEPS' "$tmp/out"
printf 'cycle,direction,setpoint,reading\r\nz,down,-1,-99\r\na,up,-1,-100\r\nz,up,-1,-100\r\na,down,-1,-99' > "$tmp/crlf"
check 0 "$tmp/crlf" 1 0 2
grep -Fx -- '-1,2,2,2,1,a,0,0,,,PASS' "$tmp/out"
check 1 "$tmp/crlf" 1 0 3
grep -F 'INSUFFICIENT_PAIRS' "$tmp/out"
check 1 "$tmp/crlf" 0 0 2
grep -F 'HYSTERESIS' "$tmp/out"

h='cycle,direction,setpoint,reading'
printf '%s\na,up,0,0\nb,down,0,99\n' "$h" > "$tmp/unpaired"
check 1 "$tmp/unpaired" 0 0 2
grep -Fx '0,1,1,0,NA,NA,NA,NA,b,a,INSUFFICIENT_PAIRS;MISSING_SWEEPS' "$tmp/out"

printf '%s\na,up,0,1\na,down,0,-1000000000000\nb,up,0,1\nb,down,0,1000000000000\n' "$h" > "$tmp/down"
check 1 "$tmp/down" 2000000000000 1999999999999 2
grep -Fx '0,2,2,2,1000000000001,a,0,2000000000000,,,DOWN_REPEATABILITY' "$tmp/out"

printf '%s\na,up,0,0\na,up,0,0\n' "$h" > "$tmp/duplicate"
check 2 "$tmp/duplicate" 1 1 2
grep -F 'line 3: duplicate' "$tmp/err"
test ! -s "$tmp/out"
printf '%s\na,up,0,1000000000001\n' "$h" > "$tmp/too-big"
check 2 "$tmp/too-big" 1 1 2
grep -F 'line 2: invalid' "$tmp/err"
printf '%s\na,up,0,0.1\n' "$h" > "$tmp/decimal"
check 2 "$tmp/decimal" 1 1 2
printf '%s\n' "$h" > "$tmp/empty"
check 2 "$tmp/empty" 1 1 2
grep -F 'no observations' "$tmp/err"
check 2 "$tmp/crlf" -1 1 2
check 2 "$tmp/crlf" 1 1 1
check 0 --help
printf 'Passed %s CLI scenarios.\n' "$n"
