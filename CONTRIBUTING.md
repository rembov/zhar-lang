# Участие в разработке Zhar / Contributing to Zhar

Спасибо, что хотите сделать **Zhar** лучше! Проект открыт для идей, багов,
тестов, примеров, документации и кода компилятора. / Thanks for wanting to make
**Zhar** better! The project welcomes ideas, bug reports, tests, examples, docs
and compiler code.

- [Русский](#русский)
- [English](#english)

---

## Русский

### С чего начать

1. Прочитайте [README.md](README.md) и [SPEC.md](SPEC.md), чтобы понимать язык и его ограничения.
2. Загляните в [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — там описано устройство компилятора и места, куда добавлять новые возможности.
3. Проверьте [Issues](https://github.com/rembov/zhar-lang/issues) и [Pull Requests](https://github.com/rembov/zhar-lang/pulls): возможно, ваша идея уже обсуждается.
4. Для крупных изменений (новый синтаксис, типы, сборка мусора, модули) сначала откройте issue с предложением — так проще согласовать дизайн языка.

### Требования

- Windows x64;
- PowerShell 5.1+;
- Python 3.9+ (для тестов);
- FASM уже лежит в репозитории: `tools/fasm/FASM.EXE`, отдельно ставить ничего не нужно.

### Как собрать и проверить

```powershell
# форкните репозиторий на GitHub и клонируйте свой форк
git clone https://github.com/<ваш-логин>/zhar-lang.git
cd zhar-lang

git remote add upstream https://github.com/rembov/zhar-lang.git

powershell -ExecutionPolicy Bypass -File .\build.ps1
powershell -ExecutionPolicy Bypass -File .\build.ps1 examples\arrays.zhar -Run
python -u tests\run.py
```

Тесты должны закончиться строкой `105 passed, 0 failed` (или большим числом, если вы добавили новые).

### Рабочий процесс

```powershell
git checkout main
git pull upstream main
git checkout -b feature/my-feature     # или fix/my-bug
# ... изменения ...
git add .
git commit -m "Краткое описание изменения"
git push origin feature/my-feature
```

После этого откройте Pull Request в `rembov/zhar-lang` в ветку `main`.

### Стиль кода

- **FASM (`src/*.asm`, `src/*.inc`)**: метки с начала строки, инструкции с отступом 8 пробелов; комментарии на русском или английском; имена процедур и меток — `snake_case`, метки данных — `snake_case`.
- **Парсерные процедуры** (`parse_*`, `resolve_*`, `check_*`) обязаны сохранять `r12`–`r15` и следовать соглашениям вызовов, описанным в `docs/ARCHITECTURE.md`.
- **Любой вызов из сгенерированного кода** должен резервировать shadow space через `emit_align_for_call` и восстанавливать `rsp` через `emit_add_rsp`.
- **Python (`tests/run.py`)**: новые возможности сопровождаются тестами; придерживайтесь существующего стиля списков `CASES`, `ERRORS`, `RUNTIME_ERRORS`.
- **Примеры (`examples/*.zhar`)**: короткие, с комментариями, без вывода, зависящего от платформы.
- **Документация**: изменения языка отражайте в `SPEC.md`, `README.md` и `CHANGELOG.md` (в разделе `Unreleased`).

### Чек-лист перед Pull Request

- [ ] `powershell -ExecutionPolicy Bypass -File .\build.ps1` собирает компилятор без ошибок.
- [ ] `python -u tests\run.py` — все тесты зелёные.
- [ ] Для новой возможности или исправления добавлены тесты.
- [ ] Обновлены `SPEC.md` / `README.md` / `CHANGELOG.md`, если менялось поведение языка.
- [ ] В коммит не попали `build/`, `__pycache__/`, временные `.asm`/`.exe`.
- [ ] Pull Request описывает, что и зачем сделано, и ссылается на issue (если есть).

### Где можно помочь

Не знаете, с чего начать? Вот конкретные задачи, которые не требуют переписывания всего компилятора:

- 🧪 **Тесты**: необычные комбинации типов, вложенные циклы `for`, массивы строк/объектов, граничные случаи float, ошибки компиляции.
- 📚 **Примеры**: новые программы в `examples/` (алгоритмы, игры на консоли, работа со строками и массивами).
- 📖 **Документация**: переводы, туториалы, раздел FAQ, более подробные сообщения об ошибках.
- 🐛 **Баги**: проверьте открытые issues, воспроизведите и предложите исправление.
- ✨ **Язык и компилятор**: `else if`, `switch`, побитовые операции, составное присваивание (`+=`), `free`/сборка мусора, модули/импорт, перегрузка функций, улучшение диагностики.
- ⚙️ **Инфраструктура**: ускорение тестов, дополнительные проверки в CI, релизные артефакты.

### Общение

- Баги и предложения — [Issues](https://github.com/rembov/zhar-lang/issues).
- Вопросы по устройству кода — в issue с меткой `question` или в Pull Request.
- Соблюдайте [Кодекс поведения](CODE_OF_CONDUCT.md).

### Лицензия

Проект распространяется под лицензией [MIT](LICENSE). Отправляя Pull Request, вы соглашаетесь, что ваш вклад будет доступен под той же лицензией.

---

## English

### Getting started

1. Read [README.md](README.md) and [SPEC.md](SPEC.md) to understand the language and its limitations.
2. Check out [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — it explains the compiler internals and where to add new features.
3. Look through [Issues](https://github.com/rembov/zhar-lang/issues) and [Pull Requests](https://github.com/rembov/zhar-lang/pulls): your idea may already be discussed.
4. For larger changes (new syntax, types, garbage collection, modules) please open an issue first so the language design can be agreed on.

### Requirements

- Windows x64;
- PowerShell 5.1+;
- Python 3.9+ (for the test suite);
- FASM is bundled in the repository: `tools/fasm/FASM.EXE`, nothing else to install.

### Build and test

```powershell
# fork the repository on GitHub and clone your fork
git clone https://github.com/<your-login>/zhar-lang.git
cd zhar-lang

git remote add upstream https://github.com/rembov/zhar-lang.git

powershell -ExecutionPolicy Bypass -File .\build.ps1
powershell -ExecutionPolicy Bypass -File .\build.ps1 examples\arrays.zhar -Run
python -u tests\run.py
```

The suite should finish with `105 passed, 0 failed` (or more if you added tests).

### Workflow

```powershell
git checkout main
git pull upstream main
git checkout -b feature/my-feature     # or fix/my-bug
# ... make changes ...
git add .
git commit -m "Short description of the change"
git push origin feature/my-feature
```

Then open a Pull Request against `main` in `rembov/zhar-lang`.

### Code style

- **FASM (`src/*.asm`, `src/*.inc`)**: labels at column 0, instructions indented by 8 spaces; comments in Russian or English; procedure and label names in `snake_case`.
- **Parser routines** (`parse_*`, `resolve_*`, `check_*`) must preserve `r12`–`r15` and follow the calling conventions described in `docs/ARCHITECTURE.md`.
- **Every call emitted into generated code** must reserve shadow space via `emit_align_for_call` and restore `rsp` via `emit_add_rsp`.
- **Python (`tests/run.py`)**: new features come with tests; follow the existing `CASES`, `ERRORS`, `RUNTIME_ERRORS` list style.
- **Examples (`examples/*.zhar`)**: short, commented, with platform-independent output.
- **Docs**: reflect language changes in `SPEC.md`, `README.md` and `CHANGELOG.md` (under `Unreleased`).

### Pull request checklist

- [ ] `powershell -ExecutionPolicy Bypass -File .\build.ps1` builds the compiler cleanly.
- [ ] `python -u tests\run.py` is all green.
- [ ] Tests were added for the new feature or fix.
- [ ] `SPEC.md` / `README.md` / `CHANGELOG.md` updated if language behaviour changed.
- [ ] No `build/`, `__pycache__/`, temporary `.asm`/`.exe` files committed.
- [ ] The PR describes what and why, and references an issue if one exists.

### Good places to help

Not sure where to start? Here are concrete tasks that do not require rewriting the whole compiler:

- 🧪 **Tests**: unusual type combinations, nested `for` loops, arrays of strings/objects, float edge cases, compile errors.
- 📚 **Examples**: new programs in `examples/` (algorithms, console games, string and array processing).
- 📖 **Docs**: translations, tutorials, FAQ, clearer error messages.
- 🐛 **Bugs**: reproduce open issues and propose fixes.
- ✨ **Language and compiler**: `else if`, `switch`, bitwise operators, compound assignment (`+=`), `free`/garbage collection, modules/imports, function overloading, better diagnostics.
- ⚙️ **Infrastructure**: faster tests, extra CI checks, release artifacts.

### Communication

- Bugs and proposals — [Issues](https://github.com/rembov/zhar-lang/issues).
- Questions about the code — an issue labelled `question` or a Pull Request.
- Please follow the [Code of Conduct](CODE_OF_CONDUCT.md).

### License

The project is released under the [MIT](LICENSE) license. By submitting a Pull Request you agree that your contribution is available under the same license.
