#!/bin/sh
# Runs every case in tests/cases/: NAME.args holds the arguments for ./minios,
# NAME.expected holds the exact expected standard output.
# Prints PASS or FAIL per case and exits with status 1 if any case fails.
pass=0
fail=0
for args in tests/cases/*.args; do
    name=$(basename "$args" .args)
    expected="tests/cases/$name.expected"
    actual=$(./minios $(cat "$args") 2>&1)
    if [ "$actual" = "$(cat "$expected")" ]; then
        echo "PASS $name"
        pass=$((pass + 1))
    else
        echo "FAIL $name"
        echo "$actual" | diff "$expected" - | head -20
        fail=$((fail + 1))
    fi
done
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
