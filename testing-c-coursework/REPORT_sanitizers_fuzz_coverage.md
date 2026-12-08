# Отчёт: санитайзеры / фаззинг / coverage (этап 2)

Дата: 2026-12-08. Код: после функциональных правок этапа 1 (см. `REPORT_functional_pass.md`), незакоммиченное состояние рабочего дерева.
Среда: WSL Ubuntu 24.04 (GCC 13.3.0, clang 18.1.3, CMake, Ninja) поверх тех же исходников `/mnt/c/.../testing-c-coursework`. Каталог проекта: новые сборки `build-san-wsl`, `build-cov-wsl`, `build-fuzz-wsl` (не пересекаются с прошлыми).

## 1. Ограничения окружения и замены инструментов

| Запланировано (README) | Фактически | Причина |
|---|---|---|
| ASan/UBSan на clang | **ASan/UBSan на GCC 13.3** | у clang-18 не установлены runtime-библиотеки compiler-rt (`libclang_rt.asan*.a` отсутствует); apt требует sudo-пароль |
| Valgrind (leak-check) | **LSan в составе ASan** (`detect_leaks=1`) | valgrind не установлен, apt недоступен |
| libFuzzer (`-fsanitize=fuzzer`) | **собственный драйвер `fuzz/driver.c`**: тот же вход `LLVMFuzzerTestOneInput`, детерминированная генерация (seed) + изоляция падений через `fork()`, сохранение крэш-входов | fuzzer-runtime clang недоступен по той же причине |
| gcovr (HTML) | **нативный `gcov -b`** + текстовая сводка | pip/gcovr недоступны, venv не создаётся (нет python3-venv) |

## 2. Команды

```bash
# санитайзеры
cmake -S . -B build-san-wsl -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON -DCMAKE_C_COMPILER=gcc
cmake --build build-san-wsl
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir build-san-wsl --output-on-failure
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./build-san-wsl/unishop_cli

# coverage
cmake -S . -B build-cov-wsl -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON -DCMAKE_C_COMPILER=gcc
cmake --build build-cov-wsl && ctest --test-dir build-cov-wsl
cd build-cov-wsl && for f in CMakeFiles/unishop.dir/src/*.gcno; do gcov -b "$f"; done

# фаззинг (целевой сборочный шаг — вне CMake, т.к. BUILD_FUZZERS требует clang)
gcc -g -O1 -fsanitize=address,undefined -Iinclude fuzz/driver.c fuzz/fuzz_import.c src/*.c -lm -o build-fuzz-wsl/fuzz_driver
UBSAN_OPTIONS=halt_on_error=1 ./build-fuzz-wsl/fuzz_driver artifacts/fuzzing/campaign1 42 5000
```

## 3. Результаты

### Санитайзеры (ASan+UBSan+LSan)
- До фикса парсера: 31 тест и CLI — **чисто** (тесты не вызывают `us_parse_product_line`, файловые пути не затрагивались).
- После всех правок: повторный прогон — **чисто**, 100% тестов, утечек нет. Вывод CLI `order=1 total=6498` совпадает с Windows-сборкой.

### Фаззинг цели `us_parse_product_line` (`src/files.c`)
- Кампания 1 (seed=42, 5000 входов, код до правки этого этапа): **1299 крэшей** — ASan `stack-buffer-overflow` и glibc `*** buffer overflow detected ***`. Все крэш-входы ≥ 96 байт (минимум ровно 96) — подтверждён дефект, заявленный на этапе 1 как неисправленный: `memcpy(buffer, data, size)` в 96-байтовый буфер без проверки `size` и запись `buffer[size]`.
  Артефакты: `artifacts/fuzzing/campaign1/crash-*.log` (1299 файлов: размер + hex-дамп минимального входа).
- Исправление (минимальная правка `src/files.c`): отвергать `size >= sizeof(buffer)` с `US_ERR_ARGUMENT` (спецификация 2.1.3). Добавлен регрессионный тест `test_parse_line_regular_and_oversize`.
- Кампания 2 (тот же seed, 5000 входов, после правки): **0 крэшей**.
- Побочно: компилятор выдал `-Wunused-result` на `fread` в `us_repository_load` — подтверждает заявленный дефект 2.5.2 (load не проверяет результат/размер чтения).

### Coverage (после всех правок, 31 тест)
| Файл | Строки | Ветки (≥1 раз) |
|---|---|---|
| `cart.c` | 92.1% (38) | 71.4% |
| `product.c` | 93.3% (30) | 87.5% |
| `pricing.c` | 89.3% (28) | 69.2% |
| `order.c` | 89.4% (47) | 76.7% |
| `storage.c` | 54.0% (50) | 45.2% — не покрыты save/load файлов |
| `files.c` | 31.0% (29) | 27.3% — было 0%, покрыт парсер; export/backup без тестов |
| `auth.c` | 0.0% (61) | 0.0% — весь модуль вне тестов (заявлено этапом 1) |

## 4. Изменённые файлы (этот этап)

| Файл | Изменение |
|---|---|
| `src/files.c` | Проверка `size >= sizeof(buffer)` в `us_parse_product_line` (фикс крэша, подтверждённого фаззером) |
| `tests/test_main.c` | +`test_parse_line_regular_and_oversize`; include `unishop/files.h`. Итого 31 тест — все PASS (Windows GCC и WSL) |
| `fuzz/driver.c` | Новый: автономный фаззинг-драйвер (fallback вместо libFuzzer) |
| `artifacts/fuzzing/campaign1/` | 1299 крэш-логов (до/после evidence) |
| `build-san-wsl/`, `build-cov-wsl/`, `build-fuzz-wsl/` | каталоги сборок (не коммитить) |

## 5. Охвачено / не охвачено этапом

Охвачено: весь набор тестов и CLI под ASan+UBSan+LSan (память, UB, утечки); фаззинг парсера импорта (граница 96 байт, произвольные CSV-подобные входы); построчное/веточное покрытие всех 7 модулей.

Не охвачено (требует apt/sudo или расширения harness): cppcheck-прогон по README, Mull (мутационное тестирование), HTML-отчёт gcovr, valgrind-дубль, фаззинг файловых API (save/load/export — там известные неизфиксированные дефекты 2.5), тесты auth.
