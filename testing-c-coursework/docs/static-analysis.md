# Статический анализ UniShop

## Условия проверки

Проверена рабочая копия ветки `classic` на коммите `86d8902bbe69f08fb9c47dffe77055b47bfc69f6`. Исходные файлы `src/` на момент запуска соответствовали этому коммиту. Проверка выполнена в Ubuntu 24.04.4 LTS под WSL2, архитектура x86-64.

Использованы GCC 13.3.0, Clang 18.1.3, cppcheck 2.13.0, CMake 3.28.3 и Ninja. Для выполнения проверки эти инструменты были установлены в Ubuntu WSL.

Сохранённые результаты находятся в [artifacts/static-analysis](../artifacts/static-analysis/). Чтобы посмотреть подробный результат дополнительного анализа Clang, откройте `index.html` во вложенной папке [clang-extra-report](../artifacts/static-analysis/clang-extra-report/).

## 1. Компилятор GCC

Команды выполнялись из каталога `testing-c-coursework` в Ubuntu:

```bash
cmake -S . -B build-static-gcc -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="-Wall -Wextra -Wpedantic -Wconversion -Wshadow"
cmake --build build-static-gcc --clean-first --verbose
```

Сборка завершилась успешно, код выхода — 0. В [выводе сборки](../artifacts/static-analysis/gcc.log) показана компиляция всех восьми файлов `src/`, включая `main.c`. У каждого присутствуют все пять требуемых флагов. Предупреждений GCC при этих настройках не выведено.

## 2. Cppcheck

```bash
cppcheck --enable=warning,style,performance,portability --inconclusive \
  --error-exitcode=1 -Iinclude src
```

Cppcheck проверил все восемь файлов `src/` и завершился с кодом 0. [Вывод](../artifacts/static-analysis/cppcheck.log) содержит сообщения о ходе работы. Предупреждений и ошибок инструмент не выдал.

## 3. Clang Static Analyzer

Для стандартного запуска настроена отдельная сборка. Сборка выполнялась с очисткой, поэтому анализатор заново обработал исходники.

```bash
scan-build --use-cc=clang cmake -S . -B build-static-scan -G Ninja -DCMAKE_BUILD_TYPE=Debug
scan-build --use-cc=clang --status-bugs -o artifacts/static-analysis/clang-report \
  cmake --build build-static-scan --clean-first --verbose
```

Стандартный запуск завершился с кодом 0 и сообщением `No bugs found`. [Вывод настройки](../artifacts/static-analysis/scan-configure.log) и [вывод сборки](../artifacts/static-analysis/clang.log) сохранены. Отдельный HTML-отчёт для этого запуска инструмент не создал, поскольку сообщений не было.

### Дополнительная проверка вызовов strcpy

Выполнен дополнительный запуск с включённым правилом `security.insecureAPI.strcpy`. Это правило обращает внимание на копирование строк без указания размера. Для этого запуска в той же отдельной сборке отключены тесты, чтобы проверять библиотеку и CLI.

```bash
cmake -S . -B build-static-scan -G Ninja -DBUILD_TESTING=OFF
scan-build --use-cc=clang --status-bugs \
  -enable-checker security.insecureAPI.strcpy \
  -o artifacts/static-analysis/clang-extra-report \
  cmake --build build-static-scan --clean-first --verbose
```

Запуск завершился с кодом 1 из-за `--status-bugs`. Анализатор выдал шесть сообщений, каждое разобрано ниже. Полный вывод сохранён в [clang-extra.log](../artifacts/static-analysis/clang-extra.log).

## 4. Классификация сообщений

`true positive` означает подтверждённую проблему. `false positive` означает, что для указанной опасности при рассмотренном вызове в коде есть защита. В выводах ниже проверена возможность переполнения именно в указанном вызове `strcpy`.

| № | Инструмент, правило и место | Классификация | Проверка потока данных и обоснование |
|---|---|---|---|
| 1 | Clang, `security.insecureAPI.strcpy`, [product.c:10](../src/product.c) | true positive | Публичная функция `us_product_init` получает `sku` и копирует его в массив на 16 байт без проверки длины. Например, строка из 16 символов с завершающим нулём требует 17 байт. |
| 2 | Clang, `security.insecureAPI.strcpy`, [product.c:11](../src/product.c) | true positive | Аргумент `name` копируется в массив на 64 байта без ограничения. Строка из 64 символов и нуль требуют 65 байт. |
| 3 | Clang, `security.insecureAPI.strcpy`, [order.c:27](../src/order.c) | true positive | `us_order_create` получает `username` от вызывающей стороны и копирует его в поле на 32 байта. Проверки длины до копирования нет. Имя длиной 32 символа не помещается вместе с нулём. |
| 4 | Clang, `security.insecureAPI.strcpy`, [auth.c:80](../src/auth.c) | false positive для переполнения в этом вызове | Перед копированием `normalize_username` отклоняет длину 32 и больше и записывает завершающий нуль в массив `normalized` на 32 байта. Поле `username` имеет тот же размер. Следовательно, при успешной нормализации копируемая строка помещается. |
| 5 | Clang, `security.insecureAPI.strcpy`, [auth.c:82](../src/auth.c) | true positive | `us_auth_register` получает `email` от вызывающей стороны и копирует его в поле на 96 байт без проверки длины. Строка из 96 символов с нулём не помещается. |
| 6 | Clang, `security.insecureAPI.strcpy`, [auth.c:127](../src/auth.c) | true positive | `us_auth_issue_reset` получает выходной буфер `token` и его размер `token_size`, но размер не использует. Например, если передать буфер из одного байта, копируемый токен вместе с завершающим нулём в него не поместится. |

Для пяти подтверждённых сообщений основание — анализ потока данных и размеров в коде. Отдельные воспроизводящие тесты и исправления для этих сообщений ещё не выполнены. Идентификаторы дефектов пока не присвоены, поскольку их нужно согласовать с общим журналом. Каждое сообщение из дополнительного запуска включено в таблицу. Категории `accepted risk` и `not applicable` не применялись.

## 5. Проверка общего набора тестов

```bash
ctest --test-dir build-static-gcc --output-on-failure
```

Команда завершилась с ошибкой. Внутренний тестовый каркас сообщил о 19 тестовых функциях и четырёх неуспешных проверках в двух функциях товаров и цен. Все проверки аутентификации и заказов в этом запуске прошли. Полный [вывод CTest](../artifacts/static-analysis/ctest.log) сохранён.

## Вывод

При стандартных настройках GCC, cppcheck и Clang Static Analyzer не выдали диагностических сообщений. Дополнительно включённая проверка `strcpy` выдала шесть сообщений. Анализ входных данных и размеров буферов подтвердил пять из них, а для одного показал, что строка ограничена до копирования. Подтверждённые проблемы нужно отдельно воспроизвести и исправить с повторным запуском тестов и анализа.
