#!/usr/bin/env bash
# End-to-end tests: runs the simulator on the sample programs and compares
# the files it writes with the expected ones.
#
#   bash tests/run_tests.sh ./mini_computer

set -u

if [ $# -ne 1 ]; then
    echo "usage: $0 <path to mini_computer>" >&2
    exit 2
fi

simulator="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
root="$(cd "$(dirname "$0")/.." && pwd)"
expected="$root/tests/expected"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cp "$root"/programs/* "$root"/tests/bad/* "$work"/
cd "$work" || exit 1

passed=0
failed=0

pass() {
    passed=$((passed + 1))
    echo "  ok    $1"
}

fail() {
    failed=$((failed + 1))
    echo "  FAIL  $1"
}

# expect_output <name> <program[:data]> <file the program writes> <expected file>
expect_output() {
    rm -f "$3"
    if "$simulator" "$2" > /dev/null 2>&1 && cmp -s "$3" "$expected/$4"; then
        pass "$1"
    else
        fail "$1"
    fi
}

# expect_error <name> <program> <text the error message must contain>
expect_error() {
    local output
    output="$("$simulator" "$2" 2>&1)"
    local status=$?
    if [ "$status" -eq 1 ] && [[ "$output" == *"$3"* ]]; then
        pass "$1"
    else
        fail "$1"
    fi
}

# count_log_lines <pattern>
count_log_lines() {
    grep -c "$1" simulation.log || true
}

echo "programs"
expect_output "sum of numbers"      sum_of_n.txt                                  sum_of_n.out.byte                   sum_of_n.out.byte
expect_output "complex multiply"    complex_multiply.txt                          complex_multiply.out.byte           complex_multiply.out.byte
expect_output "3x3 determinant"     determinant_3x3.txt                           determinant_3x3.out.byte            determinant_3x3.out.byte
expect_output "array sum"           array_sum.txt:array_sum.data.byte             array_sum.data.out.byte             array_sum.data.out.byte
expect_output "vector array add"    vector_array_add.txt:vector_array_add.data.byte vector_array_add.data.out.byte    vector_array_add.data.out.byte
expect_output "fir filter"          fir_filter.txt:fir_filter.data.byte           fir_filter.data.out.byte            fir_filter.data.out.byte

echo "compile errors"
expect_error "unknown register"     unknown_register.txt   "line 2: register number 300"
expect_error "undefined label"      undefined_label.txt    "label .nowhere is not defined"
expect_error "indented label"       indented_label.txt     "line 2: a label must start in the first column"
expect_error "vector division"      vector_divide.txt      "vectors do not support division"
expect_error "missing program file" no_such_file.txt       "cannot open"

echo "run time errors"
expect_error "division by zero"     division_by_zero.txt   "division by zero"
expect_error "address out of range" wild_address.txt       "outside the data space"

echo "several programs at once"
rm -f simulation.log
"$simulator" print_demo.txt print_demo.txt print_demo.txt print_demo.txt print_demo.txt print_demo.txt > run.txt 2>&1
status=$?
[ "$status" -eq 0 ] && pass "six programs finish" || fail "six programs finish"
[ "$(count_log_lines '^Process')" -eq 30 ] && pass "every program printed five lines" || fail "every program printed five lines"
for pid in 1 2 3 4 5 6; do
    [ "$(count_log_lines "^Process $pid: ")" -eq 5 ] || fail "process $pid printed five lines"
done
grep -q "process 5 .* is waiting" run.txt && pass "extra programs wait for a processor" || fail "extra programs wait for a processor"
grep -q "process 5 .* started on processor" run.txt && pass "waiting programs start later" || fail "waiting programs start later"
# the first four programs take turns, so their first prints come before the last prints of process 1
first_print_of_4=$(grep -n "^Process 4: x1 : 0x5" simulation.log | head -1 | cut -d: -f1)
last_print_of_1=$(grep -n "^Process 1: x1 : 0x1" simulation.log | tail -1 | cut -d: -f1)
[ "$first_print_of_4" -lt "$last_print_of_1" ] && pass "programs are interleaved" || fail "programs are interleaved"

echo "shell"
rm -f simulation.log
printf 'print_demo.txt\n\nprint_demo.txt   \narray_sum.txt array_sum.data.byte\nexit\nprint_demo.txt\n' | "$simulator" > shell.txt 2>&1
status=$?
[ "$status" -eq 0 ] && pass "shell runs programs until exit" || fail "shell runs programs until exit"
[ "$(count_log_lines '^Process')" -eq 10 ] && pass "nothing runs after exit" || fail "nothing runs after exit"
grep -q "shell closed" shell.txt && pass "shell reports that it closed" || fail "shell reports that it closed"

rm -f simulation.log
printf 'print_demo.txt' | "$simulator" > shell.txt 2>&1
[ "$(count_log_lines '^Process')" -eq 0 ] && pass "an unfinished line is ignored at the end of input" || fail "an unfinished line is ignored at the end of input"

printf 'one two three\nno_such_file.txt\nexit\n' | "$simulator" > shell.txt 2>&1
status=$?
[ "$status" -eq 1 ] && grep -q "usage" shell.txt && grep -q "cannot start no_such_file.txt" shell.txt \
    && pass "shell reports bad commands" || fail "shell reports bad commands"

echo
echo "$passed passed, $failed failed"
[ "$failed" -eq 0 ]
