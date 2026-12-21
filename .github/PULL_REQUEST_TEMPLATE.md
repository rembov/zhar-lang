## Что сделано / What changed

<!-- Кратко опишите изменение и зачем оно нужно. / Briefly describe the change and why. -->

## Связанные issue / Related issues

<!-- Например: Closes #12 / Fixes #34 -->

## Тип изменения / Type of change

- [ ] Исправление бага / Bug fix
- [ ] Новая возможность языка или компилятора / New language or compiler feature
- [ ] Документация / Documentation
- [ ] Тесты или примеры / Tests or examples
- [ ] Инфраструктура / CI, сборка, релиз

## Чек-лист / Checklist

- [ ] `powershell -ExecutionPolicy Bypass -File .\build.ps1` собирает компилятор без ошибок
- [ ] `python -u tests\run.py` — все тесты проходят
- [ ] Добавлены тесты для новой возможности или исправления
- [ ] Обновлены `SPEC.md` / `README.md` / `CHANGELOG.md`, если менялось поведение языка
- [ ] В коммит не попали `build/`, `__pycache__/`, временные `.asm`/`.exe`

## Примечания для ревьюера / Notes for reviewers

<!-- Необязательно: на что обратить внимание, известные ограничения. -->
