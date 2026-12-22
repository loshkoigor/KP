#!/bin/sh
# Запуск из корня репозитория: make test
BIN=${BIN:-./archive}
TMP=$(mktemp -d) || exit 1
trap 'rm -rf "$TMP"' 0
trap 'exit 1' HUP INT TERM
pass=0
fail=0

for dir in tests/cases/*/; do
    [ -d "$dir" ] || continue
    name=$(basename "$dir")
    archive="$TMP/$name.archive"
    stdout="$TMP/$name.stdout"
    stderr="$TMP/$name.stderr"
    if "$BIN" "$dir/input.txt" "$archive" >"$stdout" 2>"$stderr"; then
        if [ -f "$archive" ] &&
           diff -q "$dir/expected_archive.txt" "$archive" >/dev/null &&
           diff -q "$dir/expected_stdout.txt" "$stdout" >/dev/null; then
            echo "PASS  $name"
            pass=$((pass + 1))
            continue
        fi
        echo "FAIL  $name: вывод отличается от эталона"
        if [ -f "$archive" ]; then
            diff -u "$dir/expected_archive.txt" "$archive" || :
        else
            echo "Файл архива не создан."
        fi
        diff -u "$dir/expected_stdout.txt" "$stdout" || :
    else
        code=$?
        echo "FAIL  $name: программа вернула код $code"
        cat "$stderr"
    fi
    fail=$((fail + 1))
done

echo "Итого: пройдено $pass, провалено $fail"
[ "$pass" -gt 0 ] && [ "$fail" -eq 0 ]
