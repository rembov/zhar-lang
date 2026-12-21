<div align="center">

# 🔥 Zhar

**Экспериментальный язык программирования с полностью оригинальным глифовым синтаксисом.**
**An experimental programming language with a fully original glyph-based syntax.**

[![Release](https://img.shields.io/github/v/release/rembov/zhar-lang?style=flat-square&color=ff6b35&label=release)](https://github.com/rembov/zhar-lang/releases)
[![CI](https://github.com/rembov/zhar-lang/actions/workflows/ci.yml/badge.svg)](https://github.com/rembov/zhar-lang/actions/workflows/ci.yml)
[![Tests](https://img.shields.io/badge/tests-105%20passed-brightgreen?style=flat-square)](#-русский)
[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078D6?style=flat-square&logo=windows&logoColor=white)](#-русский)
[![Compiler](https://img.shields.io/badge/compiler-FASM%20x86--64-ff6b35?style=flat-square)](#-русский)

[🇷🇺 Русский](#-русский) · [🇬🇧 English](#-english) · [📄 SPEC](SPEC.md) · [🤝 Contributing](CONTRIBUTING.md) · [📦 Releases](https://github.com/rembov/zhar-lang/releases)

</div>

---

> [!WARNING]
> **zhar-lang (AI-generated experiment)**
> This is a 100% AI-generated compiler experiment written out of boredom. I do not fully understand the generated FASM code, and it is not intended for production use. The goal was to test how far an AI agent can go in building a toy compiler from scratch. Use at your own risk.
>
> **zhar-lang (AI-generated experiment)**
> Это на 100% сгенерированный ИИ эксперимент с компилятором, написанный от скуки. Я не до конца понимаю сгенерированный код на FASM, и проект не предназначен для продакшена. Цель была — проверить, как далеко ИИ-агент может зайти, создавая игрушечный компилятор с нуля. Используйте на свой страх и риск.

---

## 🇷🇺 Русский

> **Zhar** — это язык, в котором нет ни одного привычного ключевого слова: вместо `if`, `while`, `return` и `func` — глифы `?`, `@`, `^`, `~`. Компилятор написан на ассемблере **FASM (x86-64, Windows)**, без CRT и без линкера: `.zhar` → `.asm` → самостоятельный PE64-исполняемый файл. Вес компилятора — около **47 КБ**.

### ⚡ Быстрый старт

```powershell
cd $env:USERPROFILE\Desktop\zhar

.\build.ps1                              # собрать build\zhar.exe
.\build.ps1 examples\arrays.zhar -Run    # скомпилировать и запустить пример
python tests\run.py                      # прогнать все 105 тестов
```

Если PowerShell блокирует `.ps1`:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 examples\arrays.zhar -Run
```

> 💡 Готовый `zhar.exe` и архив примеров можно скачать в разделе [Releases](https://github.com/rembov/zhar-lang/releases).

<details>
<summary>🔧 Сборка вручную</summary>

```powershell
.\build\zhar.exe examples\classes.zhar build\classes.asm
.\tools\fasm\FASM.EXE build\classes.asm build\classes.exe
.\build\classes.exe
```

</details>

### 🧭 Синтаксис за минуту

| Запись | Смысл |
|---|---|
| `x <- expr` | присваивание (тип выводится) |
| `x int <- expr` | объявление/присваивание с типом |
| `x []int <- [1, 2, 3]` | типизированный массив |
| `! expr` | напечатать значение и перевод строки |
| `print(expr)` | напечатать без перевода строки |
| `? cond { ... } : { ... }` | если / иначе (`: { ... }` необязательно) |
| `@ cond { ... }` | цикл «пока» |
| `for x in array { ... }` | перебор элементов массива |
| `break` / `continue` | выход из цикла / следующая итерация |
| `^ expr` | вернуть значение из функции (`^` — пустой возврат) |
| `~ name(params) -> type { ... }` | функция |
| `& Name { field type, ... ~ method(...) { ... } }` | структура (с методами) |
| `$ Name { fields ~ methods }` | класс |
| `$ Name : Base { ... }` | класс-наследник |
| `super.method(...)` | вызов метода базового класса |
| `# text` | комментарий до конца строки |

**Типы:** `int`, `bool`, `str`, `float`, `void`, массивы `[]T`, пользовательские `&`/`$`.

**Операторы:** `+ - * / %`, сравнения `= <> < <= > >=` (дают `1`/`0`), унарный `-`, скобки, индексация `a[i]`, поля `obj.x`, методы `obj.m(...)`. Пробелы и переводы строк не значимы: `x<-1 y<-2 ! x+y` — валидная программа.

```zhar
# Classes, inheritance, arrays and input
$ Animal {
    name str,
    ~ speak() -> str { ^ self.name + " ..." }
}

$ Dog : Animal {
    ~ speak() -> str { ^ self.name + " woof" }
}

~ sum(a []int) -> int {
    s <- 0
    for x in a { s <- s + x }
    ^ s
}

animals <- [Animal("Cow"), Dog("Rex")]
for a in animals { ! a.speak() }

! sum([1, 2, 3, 4])
n <- input_int()
! "You typed: " + str(n)
```

### 🚀 Возможности

| | Возможность | Что внутри |
|---|---|---|
| 🧩 | **Строгая типизация** | `int`, `bool`, `str`, `float` (IEEE 754 double), массивы `[]T`, структуры `&`, классы `$`; проверка типов при присваивании, вызовах, возврате и доступе к полям |
| ➗ | **Арифметика** | целочисленная `+ - * / %` и вещественная `+ - * /`, смешанные выражения `int`/`float`, унарный `-`, `true`/`false`; деление на ноль — контролируемая ошибка |
| 🧮 | **Функции** | до 6 параметров, рекурсия, возврат через `^`, `void`-функции, вызовы в выражениях, возврат массивов и объектов |
| 📚 | **Массивы** | литералы `[1, 2, 3]`, `[]`, `arr(n)`, индексация и запись `a[i]`, вложенные массивы, `len`, `push`, `pop`, `for`, `break`/`continue`; динамический рост в куче |
| 🔤 | **Строки** | экранирование `\n \t \r \" \\`, конкатенация `+`, сравнения `= <> < <= > >=`, `len`, `s[i]`, `substr`, `find` |
| 🏗️ | **Структуры** | до 32 полей, конструктор `Point(3, 4)`, вложенные объекты `o.a.v`, присваивание полям, методы структур |
| 🧬 | **Классы и наследование** | одиночное наследование `$ Dog : Animal`, переопределение методов, `super`, виртуальные вызовы, массивы `[]Базовый`, upcast, `self` |
| ♻️ | **Динамическая память** | каждый конструктор и литерал массива создаёт новый объект в куче (`HeapAlloc`) — лимит «256 статических объектов» убран |
| ⌨️ | **Ввод и вывод** | `input()`, `input_int()`, `input_float()`, `print(x)`, `! expr`, печать массивов (включая вложенные), `str(x)`, `int(x)`, `float(x)`, `exit(n)` |
| 🛡️ | **Понятные ошибки** | ошибки компилятора с номером строки; ошибки времени выполнения в stderr: `index out of bounds`, `pop from empty array`, `division by zero` |

### 📦 Примеры

| Пример | О чём он |
|---|---|
| [`core.zhar`](examples/core.zhar) | базовые выражения, переменные, условия, циклы |
| [`fib.zhar`](examples/fib.zhar) · [`factorial.zhar`](examples/factorial.zhar) · [`gcd.zhar`](examples/gcd.zhar) | классические алгоритмы |
| [`collatz.zhar`](examples/collatz.zhar) | гипотеза Коллатца |
| [`functions.zhar`](examples/functions.zhar) | функции и рекурсия |
| [`structs.zhar`](examples/structs.zhar) · [`classes.zhar`](examples/classes.zhar) | структуры, классы, методы |
| [`strings.zhar`](examples/strings.zhar) | строки и экранирование |
| [`arrays.zhar`](examples/arrays.zhar) · [`sort.zhar`](examples/sort.zhar) | массивы, `push`/`pop`, пузырьковая сортировка |
| [`floats.zhar`](examples/floats.zhar) | числа с плавающей точкой |
| [`inheritance.zhar`](examples/inheritance.zhar) | наследование, `super`, виртуальные вызовы |
| [`input.zhar`](examples/input.zhar) | ввод строки, целого и дробного |

### 🗂 Структура проекта

```text
zhar-lang/
├─ README.md            этот файл
├─ SPEC.md              спецификация языка v2.0
├─ CHANGELOG.md         история изменений
├─ CONTRIBUTING.md      как участвовать в разработке
├─ CODE_OF_CONDUCT.md   кодекс поведения
├─ LICENSE              лицензия MIT
├─ build.ps1            сборка компилятора и программ
├─ src/
│  ├─ zhar.asm          ядро компилятора: CLI, файлы, эмиттер, ошибки
│  ├─ lexer.inc         лексер: числа, float, строки, глифы
│  ├─ tables.inc        таблицы имён/типов/функций/массивов, emit-хелперы
│  ├─ expr.inc          выражения, вызовы, поля, методы, индексы, встроенные функции
│  ├─ stmt.inc          операторы, функции, структуры, классы, наследование
│  └─ templates.inc     шаблон выходной программы: рантайм, куча, строки, массивы
├─ docs/ARCHITECTURE.md устройство компилятора и рецепты для контрибьюторов
├─ examples/            14 примеров на Zhar
├─ tests/run.py         105 сквозных тестов: компиляция → FASM → запуск → сверка
├─ tools/fasm/          FASM 1.73.35 (FASM.EXE + LICENSE.TXT)
└─ .github/             CI, релизный workflow, шаблоны issue и PR
```

### ⚠️ Ограничения v2.0

<details>
<summary>Развернуть список ограничений</summary>

- Нет модулей, замыканий, интерфейсов, множественного наследования, исключений, сборки мусора, `switch`, `else if` и перегрузки функций. Объекты и массивы не освобождаются вручную.
- Таблицы компилятора статичны, но расширены: 1024 глобальных переменных, 1024 функции, 128 типов, по 32 поля и 32 метода на тип, 256 локальных слотов на функцию, 6 параметров у функции, 5 явных параметров у метода, 16384 строковых литерала (пул 1 МиБ), 256 различных типов массивов.
- Нет проверки переполнения целочисленной арифметики; `INT64_MIN / -1` — аппаратное исключение. Деление на ноль диагностируется.
- Ошибки — только с номером строки, без колонки. Глубина рекурсии ограничена стеком (кадр 2048 байт).
- Ввод/вывод строк побайтовый: кодировка консоли не преобразуется.

</details>

### 🤝 Участие

Zhar открыт для вклада сообщества: баги, идеи, тесты, примеры, документация и код компилятора.

- 📖 Начните с [CONTRIBUTING.md](CONTRIBUTING.md) — там описаны сборка, стиль кода, чек-лист PR и идеи задач.
- 🏗 Если собираетесь менять компилятор или рантайм — загляните в [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
- 🐛 Нашли баг или есть идея? Откройте [Issue](https://github.com/rembov/zhar-lang/issues) или сразу [Pull Request](https://github.com/rembov/zhar-lang/pulls).
- ⭐ Понравился проект — поставьте звезду, это помогает найти новых контрибьюторов.
- 🤗 Общаемся по [Кодексу поведения](CODE_OF_CONDUCT.md).

### 👤 Автор

**rembov** · [github.com/rembov](https://github.com/rembov) · [github.com/rembov/zhar-lang](https://github.com/rembov/zhar-lang)

Идея, язык, компилятор и рантайм — [rembov](https://github.com/rembov). Баги и идеи — в [Issues](https://github.com/rembov/zhar-lang/issues).

---

## 🇬🇧 English

> **Zhar** is a language with no familiar keywords at all: instead of `if`, `while`, `return` and `func` it uses the glyphs `?`, `@`, `^`, `~`. The compiler is written in **FASM assembly (x86-64, Windows)**, with no CRT and no linker: `.zhar` → `.asm` → a standalone PE64 executable. The compiler itself is about **47 KB**.

### ⚡ Quick start

```powershell
cd $env:USERPROFILE\Desktop\zhar

.\build.ps1                              # build build\zhar.exe
.\build.ps1 examples\arrays.zhar -Run    # compile and run an example
python tests\run.py                      # run all 105 tests
```

If PowerShell refuses to run `.ps1` files:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 examples\arrays.zhar -Run
```

> 💡 A prebuilt `zhar.exe` and an examples archive are available on the [Releases](https://github.com/rembov/zhar-lang/releases) page.

<details>
<summary>🔧 Manual build</summary>

```powershell
.\build\zhar.exe examples\classes.zhar build\classes.asm
.\tools\fasm\FASM.EXE build\classes.asm build\classes.exe
.\build\classes.exe
```

</details>

### 🧭 Syntax in a minute

| Form | Meaning |
|---|---|
| `x <- expr` | assignment (type inferred) |
| `x int <- expr` | typed declaration / assignment |
| `x []int <- [1, 2, 3]` | typed array |
| `! expr` | print a value followed by a newline |
| `print(expr)` | print without a newline |
| `? cond { ... } : { ... }` | if / else (`: { ... }` is optional) |
| `@ cond { ... }` | while loop |
| `for x in array { ... }` | iterate over array elements |
| `break` / `continue` | leave the loop / skip to the next iteration |
| `^ expr` | return a value from a function (`^` alone returns nothing) |
| `~ name(params) -> type { ... }` | function |
| `& Name { field type, ... ~ method(...) { ... } }` | struct (with methods) |
| `$ Name { fields ~ methods }` | class |
| `$ Name : Base { ... }` | subclass |
| `super.method(...)` | call the base class implementation |
| `# text` | comment to the end of the line |

**Types:** `int`, `bool`, `str`, `float`, `void`, arrays `[]T`, user-defined `&`/`$`.

**Operators:** `+ - * / %`, comparisons `= <> < <= > >=` (yield `1`/`0`), unary `-`, parentheses, indexing `a[i]`, fields `obj.x`, methods `obj.m(...)`. Whitespace and newlines are insignificant: `x<-1 y<-2 ! x+y` is a valid program.

```zhar
# Classes, inheritance, arrays and input
$ Animal {
    name str,
    ~ speak() -> str { ^ self.name + " ..." }
}

$ Dog : Animal {
    ~ speak() -> str { ^ self.name + " woof" }
}

~ sum(a []int) -> int {
    s <- 0
    for x in a { s <- s + x }
    ^ s
}

animals <- [Animal("Cow"), Dog("Rex")]
for a in animals { ! a.speak() }

! sum([1, 2, 3, 4])
n <- input_int()
! "You typed: " + str(n)
```

### 🚀 Features

| | Feature | What's inside |
|---|---|---|
| 🧩 | **Static typing** | `int`, `bool`, `str`, `float` (IEEE 754 double), arrays `[]T`, structs `&`, classes `$`; compile-time checks on assignment, calls, returns and field access |
| ➗ | **Arithmetic** | integer `+ - * / %` and floating-point `+ - * /`, mixed `int`/`float` expressions, unary `-`, `true`/`false`; division by zero is a clean runtime error |
| 🧮 | **Functions** | up to 6 parameters, recursion, `^` returns, `void` functions, calls inside expressions, returning arrays and objects |
| 📚 | **Arrays** | literals `[1, 2, 3]`, `[]`, `arr(n)`, indexing and assignment `a[i]`, nested arrays, `len`, `push`, `pop`, `for`, `break`/`continue`; dynamic growth on the heap |
| 🔤 | **Strings** | `\n \t \r \" \\` escapes, `+` concatenation, `= <> < <= > >=` comparisons, `len`, `s[i]`, `substr`, `find` |
| 🏗️ | **Structs** | up to 32 fields, constructor `Point(3, 4)`, nested objects `o.a.v`, field assignment, struct methods |
| 🧬 | **Classes and inheritance** | single inheritance `$ Dog : Animal`, method overriding, `super`, virtual dispatch, `[]Base` arrays, upcast, `self` |
| ♻️ | **Dynamic memory** | every constructor call and array literal allocates a fresh heap object (`HeapAlloc`) — the old 256-static-object limit is gone |
| ⌨️ | **I/O** | `input()`, `input_int()`, `input_float()`, `print(x)`, `! expr`, printing arrays (including nested ones), `str(x)`, `int(x)`, `float(x)`, `exit(n)` |
| 🛡️ | **Clear errors** | compiler errors with line numbers; runtime errors on stderr: `index out of bounds`, `pop from empty array`, `division by zero` |

### 📦 Examples

| Example | What it shows |
|---|---|
| [`core.zhar`](examples/core.zhar) | expressions, variables, conditionals, loops |
| [`fib.zhar`](examples/fib.zhar) · [`factorial.zhar`](examples/factorial.zhar) · [`gcd.zhar`](examples/gcd.zhar) | classic algorithms |
| [`collatz.zhar`](examples/collatz.zhar) | Collatz conjecture |
| [`functions.zhar`](examples/functions.zhar) | functions and recursion |
| [`structs.zhar`](examples/structs.zhar) · [`classes.zhar`](examples/classes.zhar) | structs, classes, methods |
| [`strings.zhar`](examples/strings.zhar) | strings and escapes |
| [`arrays.zhar`](examples/arrays.zhar) · [`sort.zhar`](examples/sort.zhar) | arrays, `push`/`pop`, bubble sort |
| [`floats.zhar`](examples/floats.zhar) | floating-point numbers |
| [`inheritance.zhar`](examples/inheritance.zhar) | inheritance, `super`, virtual dispatch |
| [`input.zhar`](examples/input.zhar) | reading a string, an integer and a float |

### 🗂 Project layout

```text
zhar-lang/
├─ README.md            this file
├─ SPEC.md              language specification v2.0
├─ CHANGELOG.md         changelog
├─ CONTRIBUTING.md      how to contribute
├─ CODE_OF_CONDUCT.md   code of conduct
├─ LICENSE              MIT license
├─ build.ps1            builds the compiler and programs
├─ src/
│  ├─ zhar.asm          compiler core: CLI, files, emitter, errors
│  ├─ lexer.inc         tokenizer: integers, floats, strings, glyphs
│  ├─ tables.inc        name/type/function/array tables, emit helpers
│  ├─ expr.inc          expressions, calls, fields, methods, indices, builtins
│  ├─ stmt.inc          statements, functions, structs, classes, inheritance
│  └─ templates.inc     output program template: runtime, heap, strings, arrays
├─ docs/ARCHITECTURE.md compiler internals and contributor recipes
├─ examples/            14 Zhar examples
├─ tests/run.py         105 end-to-end tests: compile → FASM → run → compare
├─ tools/fasm/          FASM 1.73.35 (FASM.EXE + LICENSE.TXT)
└─ .github/             CI, release workflow, issue and PR templates
```

### ⚠️ Limitations of v2.0

<details>
<summary>Expand the list of limitations</summary>

- No modules, closures, interfaces, multiple inheritance, exceptions, garbage collection, `switch`, `else if` or operator/function overloading. Objects and arrays are never freed manually.
- Compiler tables are static but enlarged: 1024 globals, 1024 functions, 128 types, 32 fields and 32 methods per type, 256 local slots per function, 6 function parameters, 5 explicit method parameters, 16384 string literals (1 MiB pool), 256 distinct array types.
- No integer overflow checks; `INT64_MIN / -1` raises a hardware exception. Division by zero is diagnosed.
- Errors carry a line number but no column. Recursion depth is bounded by the stack (2048-byte frame per call).
- String I/O is byte-oriented: console encoding is not converted.

</details>

### 🤝 Contributing

Zhar welcomes community contributions: bug reports, ideas, tests, examples, docs and compiler code.

- 📖 Start with [CONTRIBUTING.md](CONTRIBUTING.md) — build steps, code style, PR checklist and task ideas.
- 🏗 Planning to change the compiler or runtime? See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
- 🐛 Found a bug or have an idea? Open an [Issue](https://github.com/rembov/zhar-lang/issues) or send a [Pull Request](https://github.com/rembov/zhar-lang/pulls).
- ⭐ Enjoying the project? Give it a star — it helps more contributors find Zhar.
- 🤗 We follow the [Code of Conduct](CODE_OF_CONDUCT.md).

### 👤 Author

**rembov** · [github.com/rembov](https://github.com/rembov) · [github.com/rembov/zhar-lang](https://github.com/rembov/zhar-lang)

Idea, language, compiler and runtime by [rembov](https://github.com/rembov). Bugs and ideas go to [Issues](https://github.com/rembov/zhar-lang/issues).

---

<div align="center">

**Сделано с 🔥 · Made with 🔥 by [rembov](https://github.com/rembov)**

**P.S.** Мне было скучно. / **P.S.** I was bored.

</div>
