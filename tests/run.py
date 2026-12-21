"""Тесты Zhar: собираем компилятор, компилируем программы, сверяем вывод."""

import pathlib
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
FASM = ROOT / "tools" / "fasm" / "FASM.EXE"
BUILD = ROOT / "build"
ZHAR = BUILD / "zhar.exe"
TMP = BUILD / "tests"


def sh(args, timeout=20):
    return subprocess.run([str(a) for a in args], capture_output=True, text=True, timeout=timeout)


def build_compiler():
    r = sh([FASM, ROOT / "src" / "zhar.asm", ZHAR])
    if r.returncode != 0:
        print(r.stdout, r.stderr)
        sys.exit("cannot assemble compiler")


CASES = [
    ("arith", "! 1 + 2 * 3\n! (1 + 2) * 3\n! 10 / 3\n! 10 % 3\n! -5 + 2\n",
     ["7", "9", "3", "1", "-3"]),
    ("vars", "x <- 40\ny <- 2\n! x + y\nx <- 1\n! x + y\n", ["42", "3"]),
    ("typed", 'x int <- 40\ny int <- 2\ns str <- "ok"\n! x + y\n! s\n', ["42", "ok"]),
    ("cmp", "! 2 = 2\n! 2 <> 2\n! 2 < 3\n! 3 <= 3\n! 4 > 5\n! 5 >= 5\n",
     ["1", "0", "1", "1", "0", "1"]),
    ("if", "x <- 5\n? x > 3 { ! 1 } : { ! 2 }\n? x > 10 { ! 3 }\n! 4\n", ["1", "4"]),
    ("nested", "i <- 0\ns <- 0\n@ i < 4 {\n  ? i % 2 = 0 { s <- s + i } : { s <- s + 10 }\n  i <- i + 1\n}\n! s\n",
     ["22"]),
    ("while", "i <- 0\n@ i < 3 { ! i i <- i + 1 }\n", ["0", "1", "2"]),
    ("fib_loop", "n <- 10\na <- 0\nb <- 1\ni <- 0\n@ i < n {\n ! a\n t <- a + b\n a <- b\n b <- t\n i <- i + 1\n}\n",
     ["0", "1", "1", "2", "3", "5", "8", "13", "21", "34"]),
    ("negative", "! 0 - 1000000\n! 5 - 9\n! -7 * -6\n! -100 / 7\n",
     ["-1000000", "-4", "42", "-14"]),
    ("layout", "x<-1 y<-2 ! x+y", ["3"]),
    ("precedence", "! 2 + 3 * 4 - 6 / 2\n! 100 / 10 / 5\n! 10 - 3 - 2\n",
     ["11", "2", "5"]),
    ("comments", "# строка-комментарий\n! 1 # хвост\n# ! 999\n! 2\n", ["1", "2"]),

    ("fn_basic", "~ sq(n int) -> int { ^ n * n }\n! sq(9)\n! sq(3) + sq(4)\n", ["81", "25"]),
    ("fn_void", "~ hi() { ! 7 }\nhi()\nhi()\n", ["7", "7"]),
    ("fn_recursion", "~ fact(n int) -> int {\n ? n <= 1 { ^ 1 }\n ^ n * fact(n - 1)\n}\n! fact(10)\n",
     ["3628800"]),
    ("fn_fib", "~ fib(n int) -> int {\n ? n < 2 { ^ n }\n ^ fib(n - 1) + fib(n - 2)\n}\n! fib(15)\n",
     ["610"]),
    ("fn_args6", "~ mix(a int, b int, c int, d int, e int, f int) -> int {\n ^ a + b*10 + c*100 + d*1000 + e*10000 + f*100000\n}\n! mix(1, 2, 3, 4, 5, 6)\n",
     ["654321"]),
    ("fn_globals", "x <- 1\n~ f() -> int {\n x <- x + 1\n y int <- 10\n ^ x + y\n}\n! f()\n! f()\n! x\n",
     ["12", "13", "3"]),
    ("fn_calls_in_expr", "~ f(n int) -> int { ^ n * 2 }\n! 1 + f(3) * 2\n! (f(4) + 1) * (f(2) - 1)\n",
     ["13", "27"]),

    ("str_escapes", 's str <- "a\\tb\\nc\\\\d\\"e"\n! s\n! "line1\\nline2"\n',
     ["a\tb", "c\\d\"e", "line1", "line2"]),
    ("str_fn", '~ greet(who str) -> str {\n ! "hi, "\n ^ who\n}\nn <- greet("zhar")\n! n\n',
     ["hi, ", "zhar"]),
    ("str_field", '& Box { label str, val int }\nb Box <- Box("answer", 42)\n! b.label\n! b.val\n',
     ["answer", "42"]),

    ("struct_basic", "& Point { x int, y int }\np Point <- Point(3, 4)\n! p.x\np.x <- 10\n! p.x + p.y\nq <- Point(p.x, 7)\n! q.x * q.y\n",
     ["3", "14", "70"]),
    ("struct_nested", "& Inner { v int }\n& Outer { a Inner, b int }\no Outer <- Outer(Inner(5), 7)\n! o.a.v\n! o.b\no.a.v <- 99\n! o.a.v + o.b\n",
     ["5", "7", "106"]),
    ("struct_fn", "& P { x int, y int }\n~ mk(a int, b int) -> P { ^ P(a, b) }\n~ sum(p P) -> int { ^ p.x + p.y }\np <- mk(20, 22)\n! sum(p)\n! sum(mk(1, 2))\n",
     ["42", "3"]),

    ("class_basic", "$ Counter { n int, ~ add(d int) { n <- n + d } ~ get() -> int { ^ n } }\nc Counter <- Counter(5)\nc.add(7)\nc.add(3)\n! c.get()\n! c.n\n",
     ["15", "15"]),
    ("class_self", "$ Vec { x int, y int, ~ set(a int, b int) { x <- a y <- b } ~ sum() -> int { ^ x + y } ~ scaled(k int) -> int { ^ self.sum() * k } }\nv Vec <- Vec(1, 2)\nv.set(10, 20)\n! v.sum()\n! v.scaled(3)\n! Vec(4, 5).sum()\n! Vec(1, 2).x\n",
     ["30", "90", "9", "1"]),
    ("class_5args", "$ C { n int, ~ m(a int, b int, c int, d int, e int) -> int { ^ a + b*2 + c*3 + d*4 + e*5 + n } }\nc C <- C(100)\n! c.m(1, 2, 3, 4, 5)\n",
     ["155"]),
    ("bool", 'flag bool <- 1 = 1\n! flag\n? flag { ! "yes" } : { ! "no" }\n? 0 { ! "bad" } : { ! "ok" }\n',
     ["1", "yes", "ok"]),

    ("arrays_basic", "a <- [10, 20, 30]\n! a\n! len(a)\n! a[1]\na[1] <- 99\n! a\n",
     ["[10, 20, 30]", "3", "20", "[10, 99, 30]"]),
    ("arrays_pushpop", "a <- []\npush(a, 1)\npush(a, 2)\npush(a, 3)\n! len(a)\n! pop(a)\n! a\nx <- pop(a) + pop(a)\n! x\n! len(a)\n",
     ["3", "3", "[1, 2]", "3", "0"]),
    ("arrays_for", "a <- [1, 2, 3, 4]\ns <- 0\nfor x in a { s <- s + x }\n! s\nfor x in [10, 20] { ! x }\n",
     ["10", "10", "20"]),
    ("arrays_typed", 'a []int <- [1, 2]\nb []str <- []\npush(b, "x")\n! a\n! b\n',
     ["[1, 2]", "[x]"]),
    ("arrays_arr_builtin", "a <- arr(4)\ni <- 0\n@ i < 4 { a[i] <- i * 2\ni <- i + 1 }\n! a\n! a[3]\n",
     ["[0, 2, 4, 6]", "6"]),
    ("arrays_nested", "a <- [[1, 2], [3, 4]]\n! a[0][1]\na[1][0] <- 30\n! a\nb <- [[[1], [2, 3]], []]\n! b\n",
     ["2", "[[1, 2], [30, 4]]", "[[[1], [2, 3]], []]"]),
    ("array_objects", "& P { x int, y int }\nps <- [P(1, 2), P(3, 4)]\n! ps[1].x\nps[0].x <- 9\n! ps[0].x + ps[1].y\n",
     ["3", "13"]),
    ("array_strings", 'names <- ["ann", "bob", "cy"]\nnames[1] <- names[1] + "!"\n! names\nfor n in names { ! n + "?" }\n',
     ["[ann, bob!, cy]", "ann?", "bob!?", "cy?"]),

    ("break_continue", "i <- 0\ns <- 0\n@ i < 10 {\ni <- i + 1\n? i % 2 = 0 { continue }\n? i > 7 { break }\ns <- s + i\n}\n! s\n",
     ["16"]),
    ("for_nested", "m <- [[1, 2], [3, 4]]\ns <- 0\nfor row in m { for x in row { s <- s + x } }\n! s\n",
     ["10"]),
    ("for_reuse_var", "for x in [1, 2] { ! x }\nfor x in [10, 20] { ! x }\n! x\n",
     ["1", "2", "10", "20", "20"]),

    ("floats_basic", "! 1.5 + 2.25\n! 3.0 * 2\n! 7 / 2.0\n! -1.25\n! 1.0 < 1.5\n! int(3.9)\n! float(3) / 2\n! str(2.5)\n",
     ["3.75", "6", "3.5", "-1.25", "1", "3", "1.5", "2.5"]),
    ("floats_mixed", "x float <- 3.5\ny <- x * 2 + 1\n! y\n! y > 7.5\n! 10 / 4\n! 10.0 / 4\nz <- float(7)\n! z\n",
     ["8", "1", "2", "2.5", "7"]),

    ("strings_ops", 's <- "hello world"\n! len(s)\n! s[0]\n! substr(s, 6, 5)\n! find(s, "wor")\n! find(s, "zzz")\n! s + "!"\n! s = "hello world"\n! s < "z"\n',
     ["11", "104", "world", "6", "-1", "hello world!", "1", "1"]),
    ("strings_set", 's <- "hello"\ns[0] <- 72\n! s\n! substr("abcdef", 2, 3)\n',
     ["Hello", "cde"]),

    ("class_inherit", '$ A { v int\n~ get() -> int { ^ self.v }\n~ kind() -> str { ^ "A" } }\n$ B : A { w int\n~ get() -> int { ^ self.v + self.w }\n~ kind() -> str { ^ "B" } }\n$ C : B {\n~ kind() -> str { ^ super.kind() + "C" } }\nc C <- C(1, 2)\n! c.get()\n! c.kind()\na A <- c\n! a.get()\n! a.kind()\n',
     ["3", "BC", "3", "BC"]),
    ("class_super", "$ A { v int\n~ add(a int, b int) -> int { ^ self.v + a + b } }\n$ B : A {\n~ add(a int, b int) -> int { ^ super.add(a, b) * 2 } }\nb B <- B(10)\n! b.add(1, 2)\na A <- b\n! a.add(1, 2)\n",
     ["26", "26"]),
    ("class_array_poly", '$ A { n str\n~ say() -> str { ^ self.n + "?" } }\n$ B : A {\n~ say() -> str { ^ self.n + "!" } }\nitems <- [A("a"), B("b")]\nfor x in items { ! x.say() }\n! items[1].say()\n',
     ["a?", "b!", "b!"]),
    ("class_param_upcast", '$ A { v int\n~ get() -> int { ^ self.v } }\n$ B : A {\n~ get() -> int { ^ self.v * 2 } }\n~ f(x A) -> int { ^ x.get() }\n! f(B(5))\n',
     ["10"]),

    ("struct_methods", "& P { x int\n~ dbl() -> int { ^ self.x * 2 } }\np P <- P(21)\n! p.dbl()\np.dbl()\n",
     ["42"]),
    ("struct_array_field", "& Box { a []int }\nb Box <- Box([1, 2, 3])\nb.a[1] <- 20\n! b.a\n! b.a[1]\n",
     ["[1, 20, 3]", "20"]),

    ("dynamic_objects", "& P { x int }\ni <- 0\nlast <- 0\n@ i < 500 {\np P <- P(i)\n? i = 499 { last <- p.x }\ni <- i + 1\n}\n! last\n",
     ["499"]),
    ("bool_literals", '! true\n! false\n? true { ! "t" }\n? false { ! "bad" } : { ! "f" }\n',
     ["1", "0", "t", "f"]),
    ("globals_functions", "g <- 10\n~ bump() { g <- g + 1 }\nbump()\nbump()\n! g\n",
     ["12"]),
    ("print_no_newline", 'print("a")\nprint(1)\nprint("\\n")\n! "b"\n',
     ["a1", "b"]),
]

INPUT_CASES = [
    ("input_int", "n <- input_int()\n! n + 1\n", ["42"], "41\n"),
    ("input_float", "f <- input_float()\n! f * 2\n", ["5"], "2.5\n"),
    ("input_str", "s <- input()\n! len(s)\n! s\n", ["11", "hello world"], "hello world\n"),
    ("input_mixed", 'n <- input_int()\nf <- input_float()\ns <- input()\n! n + 1\n! f * 2\n! s\n',
     ["42", "5", "hello"], "41\n2.5\nhello\n"),
]

RUNTIME_ERRORS = [
    ("index_oob", "a <- [1, 2]\n! a[5]\n", "index out of bounds"),
    ("div_zero", "! 1 / 0\n", "division by zero"),
    ("mod_zero", "! 1 % 0\n", "division by zero"),
    ("pop_empty", "a <- []\npop(a)\n", "pop from empty array"),
]

EXAMPLES = {
    "core": ["10", "4", "21", "2", "1", "-7", "111", "0", "1", "2", "40"],
    "fib": ["0", "1", "1", "2", "3", "5", "8", "13", "21", "34"],
    "collatz": ["111"],
    "factorial": ["3628800"],
    "gcd": ["21"],
    "functions": ["3628800", "610", "42"],
    "structs": ["25", "1", "6", "16"],
    "classes": ["15", "30", "7"],
    "strings": ["Привет, ", "Zhar", 'табуляция:\tкавычки: "внутри" и слэш: \\'],
    "arrays": ["[3, 1, 4, 1, 5, 9, 2, 6]", "8", "12", "[30, 1, 4, 1, 5, 9, 2, 6]", "58",
               "[1, 4, 9, 16, 25]", "25", "[1, 4, 9, 16]", "4"],
    "floats": ["3.75", "0.75", "6", "1.5", "-1.5", "1", "3.5", "3", "0.125", "2", "2.5"],
    "inheritance": ["Rex barks (lab)", "Tiny barks (pug)", "Animal: Rex, dog", "Animal: Rex, dog",
                    "Animal: Tiny, dog, puppy", "Rex barks (lab)", "Tiny barks (pug)", "Cow says moo"],
    "sort": ["[1, 2, 3, 4, 5, 6, 7, 8, 9]"],
}

EXAMPLE_INPUTS = {
    "input": ("Ivan\n20\n1.75\n", ["Привет, Ivan!", "21", "3.5"]),
}

ERRORS = [
    ("type_assign", 'x int <- 5\nx <- "str"\n', "type error", 2),
    ("type_decl", "x str <- 5\n", "type error", 1),
    ("type_arith", 's str <- "a"\n! s + 1\n', "type error", 2),
    ("type_arg", '~ f(a int) -> int { ^ a }\n! f("x")\n', "type error", 2),
    ("type_arity", "~ f(a int) -> int { ^ a }\n! f(1, 2)\n", "type error", 2),
    ("type_return", "~ f() -> int { ^ }\n", "type error", 1),
    ("type_void_value", "~ f() { ^ 5 }\n", "type error", 1),
    ("type_field", "& P { x int }\np P <- 5\n", "type error", 2),
    ("undef_name", "! y\n", "undefined name", 1),
    ("undef_field", "& P { x int }\np P <- P(1)\n! p.y\n", "undefined name", 3),
    ("undef_method", "$ C { n int, ~ m() -> int { ^ n } }\nc C <- C(1)\n! c.n()\n", "undefined name", 3),
    ("redef_fn", "~ f() { ^ }\n~ f() { ^ }\n", "already defined", 2),
    ("redef_type", "& P { x int }\n& P { y int }\n", "already defined", 2),
    ("redef_param", "~ f(a int, a int) { }\n", "already defined", 1),
    ("redef_method", "$ C { n int, ~ m() { } ~ m() { } }\n", "already defined", 1),
    ("syntax_eof", "x <- 1\n! x +\n", "syntax error", 2),
    ("syntax_badchar", "! 1\nx <- 2 @\n", "syntax error", 2),
    ("unterminated_str", '! "abc\n', "unterminated string literal", 1),
    ("method_6_params", "$ C { n int, ~ m(a int, b int, c int, d int, e int, f int) { } }\n", "too many", 1),
    ("bad_char", "! 1\n$\n", "syntax error", 2),
    ("array_index_type", 'a <- [1, 2]\n! a["x"]\n', "type error", 2),
    ("array_set_type", 'a <- [1, 2]\na[0] <- "x"\n', "type error", 2),
    ("array_push_type", 'a <- [1]\npush(a, "x")\n', "type error", 2),
    ("array_typed_bad", "x []str <- [1]\n", "type error", 1),
    ("array_elem_mismatch", 'a <- [1, "x"]\n', "type error", 1),
    ("for_not_array", "for x in 5 { }\n", "type error", 1),
    ("inherit_struct", "& S { x int }\n$ C : S { }\n", "type error", 2),
    ("inherit_arity", "$ A { ~ m(a int) { } }\n$ B : A { ~ m() { } }\n", "type error", 2),
    ("downcast", "$ A { v int }\n$ B : A { w int }\na A <- A(1)\nb B <- a\n", "type error", 4),
]


def compile_and_run(name, src, expected, stdin=None):
    TMP.mkdir(parents=True, exist_ok=True)
    z = TMP / f"{name}.zhar"
    a = TMP / f"{name}.asm"
    e = TMP / f"{name}.exe"
    z.write_text(src, encoding="utf-8")
    r = sh([ZHAR, z, a])
    if r.returncode != 0:
        return f"zhar failed: {r.stdout}{r.stderr}"
    r = sh([FASM, a, e])
    if r.returncode != 0:
        return f"fasm failed: {r.stdout}{r.stderr}"
    data = stdin.encode("utf-8") if stdin is not None else None
    last = None
    for _ in range(6):
        try:
            r = subprocess.run([str(e)], input=data, capture_output=True, timeout=20)
            break
        except OSError as exc:          # антивирус может ненадолго блокировать свежий exe
            last = exc
            time.sleep(0.4)
    else:
        return f"cannot run: {last}"
    got = r.stdout.decode("utf-8", errors="replace").splitlines()
    if got != expected:
        return f"expected {expected}, got {got}"
    return None


def main():
    build_compiler()
    failed = 0
    total = 0

    def report(label, err):
        nonlocal failed, total
        total += 1
        print(("ok   " if err is None else "FAIL ") + label + ("" if err is None else ": " + err))
        failed += err is not None

    for name, src, expected in CASES:
        report(name, compile_and_run(name, src, expected))

    for name, src, expected, stdin in INPUT_CASES:
        report("input/" + name, compile_and_run("in_" + name, src, expected, stdin))

    for name, expected in EXAMPLES.items():
        src = (ROOT / "examples" / f"{name}.zhar").read_text(encoding="utf-8")
        report("example/" + name, compile_and_run("ex_" + name, src, expected))

    for name, (stdin, expected) in EXAMPLE_INPUTS.items():
        src = (ROOT / "examples" / f"{name}.zhar").read_text(encoding="utf-8")
        report("example/" + name, compile_and_run("ex_" + name, src, expected, stdin))

    TMP.mkdir(parents=True, exist_ok=True)
    for name, src, msg, line in ERRORS:
        z = TMP / f"err_{name}.zhar"
        z.write_text(src, encoding="utf-8")
        r = sh([ZHAR, z, TMP / f"err_{name}.asm"])
        out = (r.stdout + r.stderr).strip()
        ok = r.returncode != 0 and msg in out and f"line {line}" in out
        report("error/" + name, None if ok else f"rc={r.returncode} out={out!r}")

    for name, src, msg in RUNTIME_ERRORS:
        TMP.mkdir(parents=True, exist_ok=True)
        z = TMP / f"rt_{name}.zhar"
        a = TMP / f"rt_{name}.asm"
        e = TMP / f"rt_{name}.exe"
        z.write_text(src, encoding="utf-8")
        r = sh([ZHAR, z, a])
        if r.returncode != 0:
            report("runtime/" + name, f"zhar failed: {r.stdout}{r.stderr}")
            continue
        r = sh([FASM, a, e])
        if r.returncode != 0:
            report("runtime/" + name, f"fasm failed: {r.stdout}{r.stderr}")
            continue
        for _ in range(6):
            try:
                r = subprocess.run([str(e)], capture_output=True, timeout=20)
                break
            except OSError:
                time.sleep(0.4)
        err = r.stderr.decode("utf-8", errors="replace")
        ok = r.returncode != 0 and msg in err
        report("runtime/" + name, None if ok else f"rc={r.returncode} err={err!r}")

    print(f"\n{total - failed} passed, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
