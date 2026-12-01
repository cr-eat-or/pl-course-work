# Карта API и модель угроз - модули студента 1

## Карта API (заполните столбцы по заголовкам в include/unishop/ и коду в src/)

| Функция | Сигнатура | Вход | Выход / коды | Что изменяет | Вызывает | Ограничения из спецификации |
|---|---|---|---|---|---|---|
| us_product_init | int us_product_init(us_product_t *product, const char *sku, const char *name, int64_t price_cents, int stock) | | | | | |
| us_product_reserve | int us_product_reserve(us_product_t *product, int quantity) | | | | | |
| us_product_release | int us_product_release(us_product_t *product, int quantity) | | | | | |
| us_cart_init | void us_cart_init(us_cart_t *cart) | | | | | |
| us_cart_add | int us_cart_add(us_cart_t *cart, us_product_t *product, int quantity) | | | | | |
| us_cart_remove | int us_cart_remove(us_cart_t *cart, const char *sku) | | | | | |
| us_cart_subtotal | int64_t us_cart_subtotal(const us_cart_t *cart) | | | | | |
| us_cart_clear | void us_cart_clear(us_cart_t *cart) | | | | | |
| us_calculate_total | int us_calculate_total(const us_cart_t *cart, const char *coupon, int vip, int tax_basis_points, us_price_t *out) | | | | | |

## Поток данных (опишите стрелками)

товар (us_product_t) -> корзина (us_cart_t хранит УКАЗАТЕЛИ на товары) -> subtotal -> us_calculate_total -> us_price_t

## Модель угроз

| Вход или граница доверия | Что защищаем | Возможный сбой и последствия | Способ проверки |
|---|---|---|---|
| sku / name в us_product_init | буферы фиксированной длины | слишком длинная строка - выход за буфер (по спецификации должна отвергаться) | тест на длинный ввод + ASan |
| quantity / price в cart и pricing | арифметика int64_t | переполнение при умножении и сложении | граничные тесты + UBSan |
| указатели публичного API | память процесса | разыменование NULL | тесты с NULL |
| (добавьте свои строки) | | | |
