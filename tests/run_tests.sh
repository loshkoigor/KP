#!/bin/sh
# Запуск из корня репозитория: make test
BIN=${BIN:-./archive}
TMP=$(mktemp -d) || exit 1
trap 'rm -rf "$TMP"' 0
trap 'exit 1' HUP INT TERM
pass=0
fail=0
: >"$TMP/empty" || exit 1

for dir in tests/cases/*/; do
    [ -d "$dir" ] || continue
    name=$(basename "$dir")
    archive="$TMP/$name.archive"
    stdout="$TMP/$name.stdout"
    stderr="$TMP/$name.stderr"
    expected_stderr="$dir/expected_stderr.txt"
    [ -f "$expected_stderr" ] || expected_stderr="$TMP/empty"
    if "$BIN" "$dir/input.txt" "$archive" >"$stdout" 2>"$stderr"; then
        if [ -f "$archive" ] &&
           diff -q "$dir/expected_archive.txt" "$archive" >/dev/null &&
           diff -q "$dir/expected_stdout.txt" "$stdout" >/dev/null &&
           diff -q "$expected_stderr" "$stderr" >/dev/null; then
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
        diff -u "$expected_stderr" "$stderr" || :
    else
        code=$?
        echo "FAIL  $name: программа вернула код $code"
        cat "$stderr"
    fi
    fail=$((fail + 1))
done

check_file_error() {
    name=$1
    reference=tests/cases/01_time_rule/input.txt
    cp "$reference" "$TMP/input.txt" || exit 1
    code=0
    "$BIN" "$2" "$3" >"$TMP/$name.stdout" 2>"$TMP/$name.stderr" || code=$?
    if [ "$code" -eq 1 ] && [ -s "$TMP/$name.stderr" ] &&
       [ ! -s "$TMP/$name.stdout" ] &&
       cmp -s "$reference" "$TMP/input.txt"; then
        echo "PASS  $name"
        pass=$((pass + 1))
    else
        echo "FAIL  $name: ожидались код 1, ошибка в stderr, пустой stdout и сохранность файла"
        echo "Код возврата: $code"
        cat "$TMP/$name.stderr" "$TMP/$name.stdout"
        fail=$((fail + 1))
    fi
}

check_file_error missing_input "$TMP/missing.txt" "$TMP/input.txt"
check_file_error missing_output_dir "$TMP/input.txt" "$TMP/missing/archive.txt"
check_file_error same_file "$TMP/input.txt" "$TMP/input.txt"
check_file_error same_file_alias "$TMP/input.txt" "$TMP/./input.txt"

echo "Итого: пройдено $pass, провалено $fail"
[ "$pass" -gt 0 ] && [ "$fail" -eq 0 ]
