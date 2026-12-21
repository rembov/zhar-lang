# Архитектура компилятора Zhar

Документ для тех, кто хочет дорабатывать компилятор, рантайм или стандартные примеры.
Язык и его семантика описаны в [SPEC.md](../SPEC.md), правила участия — в [CONTRIBUTING.md](../CONTRIBUTING.md).

## Общая схема

```text
.zhar (UTF-8)
   │
   ▼
lexer.inc ── next_token / peek_token ──► tok_kind, tok_sym, tok_num, tok_name, ...
   │
   ▼
stmt.inc / expr.inc  (рекурсивный спуск, однопроходный)
   │   ├─ таблицы: глобалы, функции, типы, методы, массивы, строки
   │   ├─ emit_* (zhar.asm, tables.inc) → out_buf (код верхнего уровня)
   │   └─ fn_buf (тела функций и методов)
   ▼
templates.inc (emit_prelude / emit_postlude)
   │   собирает: .text (start, top-level, tpl_exit, fn_buf, рантайм),
   │             .data (строки str_N, vtable vt_N), .bss (var_N), импорты
   ▼
.asm (FASM)
   │
   ▼
FASM.EXE ──► PE64 console .exe (без CRT и линкера)
```

Компилятор сам написан на FASM (`src/zhar.asm` + `src/*.inc`) и использует WinAPI
(`CreateFile`, `ReadFile`, `WriteFile`, `CloseHandle`, `ExitProcess`). Он не хранит AST:
разбирая исходник, сразу печатает ассемблерный текст.

## Файлы

| Файл | Назначение |
|---|---|
| `src/zhar.asm` | точка входа, CLI, чтение исходника, буферы вывода, общие `emit_*`, `fail`/`fail_line`, таблицы в `.data`/`.bss` |
| `src/lexer.inc` | лексер: числа (`tok_kind = 1`), идентификаторы (`2`), символы (`3`), строки (`4`), float (`5`); `next_token`, `peek_token` (заглядывание на 1 токен) |
| `src/tables.inc` | таблицы имён/типов/функций/методов/массивов, `emit_*`-хелперы, пролог/эпилог функций, `array_type_get`, `array_elem`, `arr_kind_code`, `common_class_type`, `local_add` |
| `src/expr.inc` | выражения (приоритеты, сравнения, арифметика), `check_assign`, вызовы функций/конструкторов/методов, индексация, поля, `parse_primary`, встроенные функции |
| `src/stmt.inc` | операторы, `?`, `@`, `for`, `break`/`continue`, `^`, `!`, объявления, `parse_fn_def`, `parse_type_def` (`&` и `$`), `parse_method_def`, `resolve_type_tok` |
| `src/templates.inc` | шаблон выходной программы и рантайм: куча, строки, числа, float, массивы, ввод/вывод, паника |
| `tests/run.py` | сквозные тесты: сборка компилятора → компиляция → FASM → запуск → сравнение вывода/ошибок |

## Типы и таблицы

Коды типов (`zhar.asm`):

| Константа | Значение | Смысл |
|---|---|---|
| `TY_INT` | 0 | `int` |
| `TY_BOOL` | 1 | `bool` |
| `TY_STR` | 2 | `str` |
| `TY_VOID` | 3 | `void` |
| `TY_FLOAT` | 4 | `float` (double) |
| `TY_USER` | 16 | пользовательский тип: `16 + индекс типа` |
| `TY_ARR` | 256 | массив: `256 + индекс в таблице типов массивов` |

Индексы и шаги таблиц (важно при добавлении полей/методов):

- поля типа: `ty_fnames[ti*32 + idx]`, `ty_ftypes`/`ty_foffs[ti*32 + idx]`, имена — `ti*1024 + idx*32`;
- методы типа: `ty_mnames`/`ty_mlabels`/`ty_marity`/`ty_mret`/`ty_mown[ti*32 + midx]`, аргументы — `m_args[(ti*32 + midx)*40]`;
- параметры функций: `fn_args[fnid*128]`;
- `ty_base`, `ty_isclass`, `ty_size`, `ty_nfields`, `ty_nmethods` индексируются по `ti`.

Лимиты (статичные таблицы, расширяются константами в `zhar.asm`/`tables.inc`):

- 1024 глобальных переменных, 1024 функции, 128 типов, по 32 поля и 32 метода на тип;
- 256 локальных слотов на функцию (включая параметры и скрытые переменные `for`), до 6 параметров у функции, до 5 явных параметров у метода;
- 16384 строковых литерала (пул 1 МиБ), 256 различных типов массивов;
- буферы вывода: 16 МиБ `.asm` (`out_buf`) и 4 МиБ кода функций (`fn_buf`).

## Соглашения кодогенерации

- **Стек выражений.** Каждое выражение оставляет результат в `rax`. Бинарные операции кладут левый операнд в стек (`push rax`), правый считают в `rax`, затем снимают левый и работают с ним. Глубина отслеживается в `eval_depth` (`emit_push_rax` / `emit_pop_*`).
- **Shadow space (Windows x64 ABI).** Перед каждым `call` из сгенерированного кода резервируются 32 байта (или 40 при нечётной глубине стека) через `emit_align_for_call`; после вызова `rsp` восстанавливается на то же значение через `emit_add_rsp`. Любая новая генерация вызова обязана следовать этому правилу, иначе перезапишутся локальные переменные или адрес возврата.
- **Функции.** Пролог: `push rbp; mov rbp, rsp; sub rsp, 2048`, обнуление 256 слотов. Аргументы приходят в `rdi, rsi, rdx, rcx, r8, r9`, слот `k` — `[rbp - 8*(k+1)]`. Результат — в `rax`.
- **Методы.** Неявный `self` приходит в `rdi`, явные аргументы — в `rsi, rdx, rcx, r8, r9`. Слот 0 — `self`.
- **Объекты.** Заголовок объекта — указатель на vtable (смещение 0), поля идут с шагом 8 байт. Вызов метода класса виртуальный: `mov r11, [rdi]; call qword [r11 + 8*slot]`. Структуры (`&`) методов через vtable не имеют — вызов статический.
- **Массивы.** Дескриптор в куче: `{ len, cap, data }`; элементы по 8 байт. `rt_arr_new`, `rt_arr_get`, `rt_arr_set`, `rt_arr_push`, `rt_arr_pop`, `rt_print_arr` (внешняя обёртка с переводом строки) и `rt_print_arr_core` (без перевода, рекурсивная печать вложенных массивов).
- **Строки.** Литералы лежат в `.data` (`str_N db ...`), динамические строки — в куче. Сравнение — `rt_strcmp`, конкатенация — `rt_strcat`, подстрока — `rt_substr`, поиск — `rt_find`.
- **Регистры парсера.** Процедуры разбора обязаны сохранять `r12`–`r15`. `emit_int`/`emit_str` портят `rax, rbx, rcx, rdx, rdi, rsi, r8`; `tmp_val`/`tmp_ptr` могут быть испорчены вложенными вызовами `emit_*`.
- **Ошибки.** `fail`/`fail_line` печатают `zhar: <сообщение> at line N` в stderr и завершают компилятор с кодом 1. Ошибки времени выполнения (`rt_panic`, `rt_div_zero`) пишут в stderr и завершают программу с кодом 1.

## Куда добавлять возможности

### Новая встроенная функция

1. `expr.inc`: добавьте имя в разбор `parse_primary` / `parse_call` (диспетчеризация встроенных функций) и проверьте арность/типы аргументов.
2. Сгенерируйте вызов рантайм-процедуры (`emit_align_for_call` → `call rt_...` → `emit_add_rsp`).
3. `templates.inc`: реализуйте `rt_...` с учётом shadow space внутри рантайма (если процедура сама вызывает другие процедуры или `HeapAlloc`).
4. Добавьте тесты в `tests/run.py` (`CASES`, `ERRORS` или `RUNTIME_ERRORS`) и опишите функцию в `SPEC.md` (раздел 4.8) и `README.md`.

### Новый оператор или глиф

1. `lexer.inc`: добавьте символ в таблицу глифов и, при необходимости, новый `tok_sym`.
2. `expr.inc` или `stmt.inc`: разберите конструкцию и сгенерируйте код.
3. `SPEC.md`: обновите таблицу глифов и грамматику; `README.md` — таблицу «Синтаксис за минуту».
4. Тесты: успешные случаи, приоритеты, ошибки типов и синтаксиса.

### Новый тип или расширение системы типов

1. `zhar.asm`: код типа (если встроенный), `tables.inc`/`stmt.inc`: `resolve_type_tok`.
2. `expr.inc`: `check_assign` (совместимость и неявные приведения), арифметика/сравнения, печать.
3. `templates.inc`: рантайм-поддержка (выделение, печать, преобразования).
4. `SPEC.md`: раздел «Типы» и семантика.

### Наследование и классы

- `parse_type_def` копирует поля и методы базового класса, для переопределённых методов заменяет метку в таблице и vtable; `super.метод(...)` вызывает метку базового класса напрямую.
- При изменении раскладки объектов помните про смещение vtable (0) и шаг полей 8 байт; конструктор (`emit_ctor_alloc`, `emit_vt_init`) должен обновляться вместе с ней.

## Тесты

`python -u tests\run.py`:

1. собирает `build\zhar.exe` из `src\zhar.asm`;
2. компилирует и запускает каждый тест из `CASES` (и примеры из `examples/`), сравнивает stdout построчно;
3. проверяет `INPUT_CASES` с поданным в stdin вводом;
4. проверяет `ERRORS` — сообщение компилятора и номер строки;
5. проверяет `RUNTIME_ERRORS` — текст ошибки в stderr и ненулевой код возврата.

Новый тест — это обычно одна строка в соответствующем списке. Для багов сначала
добавьте воспроизводящий тест, затем исправляйте код.

---

## English summary

`src/zhar.asm` is the compiler core (CLI, I/O buffers, emit helpers, tables) and
`lexer.inc`, `tables.inc`, `expr.inc`, `stmt.inc`, `templates.inc` are included
into it. The compiler is single-pass: it parses `.zhar` and immediately emits
FASM text into `out_buf` (top-level code) and `fn_buf` (functions and methods).
`templates.inc` wraps the generated code into a complete PE64 program with its
own runtime (heap, strings, arrays, floats, I/O, panic).

Key rules for contributors: parser routines must preserve `r12`–`r15`; every
emitted `call` must reserve Windows x64 shadow space via `emit_align_for_call`
and restore `rsp` via `emit_add_rsp`; runtime routines that push registers and
call other routines must allocate their own 32-byte shadow frame. Objects are
heap-allocated with a vtable pointer at offset 0 (classes) and 8-byte fields;
arrays use a `{ len, cap, data }` descriptor. Add tests in `tests/run.py` for
every change and update `SPEC.md`, `README.md` and `CHANGELOG.md`.
