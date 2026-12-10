#!/usr/bin/env bash
set -u

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TESTS_DIR="$ROOT_DIR/tests"
COMPILER="$ROOT_DIR/build/nell"

"$ROOT_DIR/build.sh" >/dev/null

if [[ ! -x "$COMPILER" ]]; then
    echo "Erro: compilador não encontrado em $COMPILER" >&2
    exit 1
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

CLANG_FORMAT_BIN=""
if command -v clang-format >/dev/null 2>&1; then
    CLANG_FORMAT_BIN="$(command -v clang-format)"
fi
CLANG_FORMAT_STYLE="{BasedOnStyle: LLVM, SortIncludes: Never, MaxEmptyLinesToKeep: 0}"

passed=0
failed=0
total=0

for test_dir in "$TESTS_DIR"/*/; do
    [[ -d "$test_dir" ]] || continue
    test_name="$(basename "$test_dir")"
    total=$((total + 1))

    if [[ -f "${test_dir}input.nell" ]]; then
        nell_file="${test_dir}input.nell"
    elif [[ -f "${test_dir}main.nell" ]]; then
        nell_file="${test_dir}main.nell"
    else
        nell_files=("$test_dir"*.nell)
        if [[ ! -e "${nell_files[0]}" ]]; then
            echo "[FAIL] $test_name (nenhum arquivo .nell encontrado)"
            failed=$((failed + 1))
            continue
        fi
        if [[ ${#nell_files[@]} -gt 1 ]]; then
            echo "[FAIL] $test_name (mais de um arquivo .nell encontrado)"
            failed=$((failed + 1))
            continue
        fi
        nell_file="${nell_files[0]}"
    fi
    expected_c="$test_dir/expected.c"
    expected_err="$test_dir/expected.err"
    actual_c="$TMP_DIR/${test_name}.c"
    actual_err="$TMP_DIR/${test_name}.err"

    if [[ -f "$expected_c" ]]; then
        if ! "$COMPILER" "$nell_file" -o "$actual_c" 2>"$actual_err"; then
            echo "[FAIL] $test_name (compilação falhou inesperadamente)"
            sed 's/^/  /' "$actual_err"
            failed=$((failed + 1))
            continue
        fi

        diff_expected="$expected_c"
        diff_actual="$actual_c"
        if [[ -n "$CLANG_FORMAT_BIN" ]]; then
            fmt_expected="$TMP_DIR/${test_name}.expected.fmt.c"
            fmt_actual="$TMP_DIR/${test_name}.actual.fmt.c"
            if "$CLANG_FORMAT_BIN" --style="$CLANG_FORMAT_STYLE" "$expected_c" >"$fmt_expected" 2>/dev/null && \
               "$CLANG_FORMAT_BIN" --style="$CLANG_FORMAT_STYLE" "$actual_c" >"$fmt_actual" 2>/dev/null; then
                diff_expected="$fmt_expected"
                diff_actual="$fmt_actual"
            fi
        fi

        if diff -u "$diff_expected" "$diff_actual" >"$TMP_DIR/${test_name}.diff"; then
            echo "[PASS] $test_name"
            passed=$((passed + 1))
        else
            echo "[FAIL] $test_name (saída difere de expected.c)"
            sed 's/^/  /' "$TMP_DIR/${test_name}.diff"
            failed=$((failed + 1))
        fi
    elif [[ -f "$expected_err" ]]; then
        if "$COMPILER" "$nell_file" -o "$actual_c" 2>"$actual_err"; then
            echo "[FAIL] $test_name (esperava erro, mas compilou com sucesso)"
            failed=$((failed + 1))
            continue
        fi

        missing=0
        while IFS= read -r line; do
            [[ -z "$line" ]] && continue
            if ! grep -Fq -- "$line" "$actual_err"; then
                if [[ $missing -eq 0 ]]; then
                    echo "[FAIL] $test_name (erro esperado não encontrado)"
                fi
                echo "  esperado conter: $line"
                missing=1
            fi
        done <"$expected_err"

        if [[ $missing -eq 0 ]]; then
            echo "[PASS] $test_name"
            passed=$((passed + 1))
        else
            echo "  stderr obtido:"
            sed 's/^/    /' "$actual_err"
            failed=$((failed + 1))
        fi
    else
        echo "[FAIL] $test_name (falta expected.c ou expected.err)"
        failed=$((failed + 1))
    fi
done

echo ""
echo "Resumo: $passed passaram, $failed falharam (total: $total)"

if [[ $failed -ne 0 ]]; then
    exit 1
fi
