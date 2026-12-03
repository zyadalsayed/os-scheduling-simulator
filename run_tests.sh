#!/usr/bin/env bash
# Compiles simulator.c with the official command and checks every test.
# Usage: bash run_tests.sh   (on Windows, run it from Git Bash)
# Each test is a folder in tests/ holding config.txt, processes.txt, expected.txt

gcc simulator.c -o simulator || { echo "COMPILE FAILED"; exit 1; }

pass=0; fail=0
for dir in tests/*/; do
    dir=${dir%/}
    name=$(basename "$dir")
    ./simulator "$dir/config.txt" "$dir/processes.txt" "$dir/actual.txt"
    if diff -q "$dir/expected.txt" "$dir/actual.txt" > /dev/null 2>&1; then
        echo "PASS  $name"; pass=$((pass + 1))
    else
        echo "FAIL  $name   (first difference below)"
        [ -f "$dir/actual.txt" ] && diff "$dir/expected.txt" "$dir/actual.txt" | head -4 || echo "      (no output file was written)"
        fail=$((fail + 1))
    fi
done
echo "----"
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
