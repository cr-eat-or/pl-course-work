#include "minitest.h"

#include "unishop/order.h"
#include "unishop/storage.h"
#include "unishop/files.h"

static void test_product_regular_initialization(void) {
    us_product_t product;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A-1", "Keyboard", 2000, 5));
    MT_ASSERT_STR_EQ("A-1", product.sku);
    MT_ASSERT_INT_EQ(2000, product.price_cents);
}

static void test_regular_cart_subtotal(void) {
    us_product_t a;
    us_product_t b;
    us_cart_t cart;
    us_product_init(&a, "A", "A", 1000, 5);
    us_product_init(&b, "B", "B", 500, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &a, 2);
    us_cart_add(&cart, &b, 1);
    MT_ASSERT_INT_EQ(2500, us_cart_subtotal(&cart));
}

static void test_regular_total(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 2000, &price));
    MT_ASSERT_INT_EQ(1699, price.total);
}

/* --- Спецификация 2.2: формирование стоимости --- */

static void test_pricing_save10_at_10000_inclusive(void) {
    /* 2.2.1: SAVE10 даёт 10% при сумме ОТ 10000 включительно */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "A", "A", 5000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2); /* subtotal = 10000 */
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 0, 0, &price));
    MT_ASSERT_INT_EQ(1000, price.discount);
    MT_ASSERT_INT_EQ(9000, price.total);
}

static void test_pricing_fixed5_not_negative(void) {
    /* 2.2.2: FIXED5 вычитает 500, но стоимость не становится отрицательной */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "A", "A", 300, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "FIXED5", 0, 0, &price));
    MT_ASSERT_INT_EQ(300, price.discount);  /* скидка ограничена суммой корзины */
    MT_ASSERT_INT_EQ(499, price.total);     /* 0 + доставка 499 */
}

static void test_pricing_vip_after_promo(void) {
    /* 2.2.3: VIP 5% применяется ПОСЛЕ промокода: 20000 - 2000 = 18000, ещё -5% = 17100 */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "A", "A", 10000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 1, 0, &price));
    MT_ASSERT_INT_EQ(2900, price.discount);
    MT_ASSERT_INT_EQ(17100, price.total);
}

static void test_pricing_tax_after_discounts(void) {
    /* 2.2.4: налог считается после скидок: 20000 - 10% SAVE10 = 18000, налог 20% = 3600 */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "A", "A", 10000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 0, 2000, &price));
    MT_ASSERT_INT_EQ(3600, price.tax);
    MT_ASSERT_INT_EQ(21600, price.total);
}

static void test_pricing_tax_negative_bps_rejected(void) {
    /* 2.2.4: допустимый диапазон налога 0..10000 бп */
    us_cart_t cart;
    us_price_t price;
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, -1, &price));
}

static void test_pricing_free_shipping_at_5000_inclusive(void) {
    /* 2.2.5: бесплатная доставка при сумме после скидок ОТ 5000 включительно */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "A", "A", 5000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_INT_EQ(0, price.shipping);
    MT_ASSERT_INT_EQ(5000, price.total);
}

static void test_pricing_half_up_rounding(void) {
    /* 2.2.6: half-up. 4999 * 20% = 999.8 -> 1000; доставка 499 (<5000). Итого 6498 */
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p, "BOOK", "Book", 4999, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 2000, &price));
    MT_ASSERT_INT_EQ(1000, price.tax);
    MT_ASSERT_INT_EQ(6498, price.total);
}

/* --- Спецификация 2.1: товары и корзина --- */

static void test_cart_add_same_sku_increases(void) {
    /* 2.1.6: добавление существующего SKU УВЕЛИЧИВАЕТ количество */
    us_product_t p;
    us_cart_t cart;
    us_product_init(&p, "A", "A", 1000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2);
    us_cart_add(&cart, &p, 3);
    MT_ASSERT_INT_EQ(1, (int)cart.count);
    MT_ASSERT_INT_EQ(5000, us_cart_subtotal(&cart));
}

static void test_cart_capacity_error(void) {
    /* 2.1.6: переполнение вместимости корзины — ошибка без записи за границы */
    us_product_t p[US_CART_MAX + 1];
    us_cart_t cart;
    char sku[US_SKU_MAX];
    char name[8];
    int i, rc;
    us_cart_init(&cart);
    for (i = 0; i < US_CART_MAX; ++i) {
        sprintf(sku, "S%d", i);
        sprintf(name, "N%d", i);
        us_product_init(&p[i], sku, name, 100, 10);
        MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p[i], 1));
    }
    us_product_init(&p[US_CART_MAX], "OVER", "O", 100, 10);
    rc = us_cart_add(&cart, &p[US_CART_MAX], 1);
    MT_ASSERT_TRUE(rc != US_OK);
    MT_ASSERT_INT_EQ(US_CART_MAX, (int)cart.count);
}

static void test_cart_remove_missing_idempotent(void) {
    /* 2.1.7: удаление отсутствующей позиции идемпотентно */
    us_cart_t cart;
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&cart, "NOPE"));
}

static void test_cart_remove_middle_shifts(void) {
    /* удаление из середины сохраняет порядок оставшихся позиций */
    us_product_t a, b, c;
    us_cart_t cart;
    us_product_init(&a, "A", "A", 100, 10);
    us_product_init(&b, "B", "B", 200, 10);
    us_product_init(&c, "C", "C", 300, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &a, 1);
    us_cart_add(&cart, &b, 1);
    us_cart_add(&cart, &c, 1);
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&cart, "B"));
    MT_ASSERT_INT_EQ(2, (int)cart.count);
    MT_ASSERT_STR_EQ("C", cart.lines[1].product->sku);
    MT_ASSERT_INT_EQ(400, us_cart_subtotal(&cart));
}

static void test_cart_subtotal_int64(void) {
    /* 2.1.4: промежуточные вычисления не переполняют int64_t (2e9 * 3 = 6e9 > INT_MAX) */
    us_product_t p;
    us_cart_t cart;
    us_product_init(&p, "BIG", "Big", 2000000000LL, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 3);
    MT_ASSERT_INT_EQ(6000000000LL, us_cart_subtotal(&cart));
}

static void test_product_sku_normalized(void) {
    /* 2.1.2: SKU нормализуется (пробелы убираются, верхний регистр) */
    us_product_t p;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, " a-1 ", "Name", 100, 1));
    MT_ASSERT_STR_EQ("A-1", p.sku);
}

static void test_product_rejects_bad_input(void) {
    /* 2.1.2..2.1.5: пустой SKU, цена/stock/quantity отрицательные — отклоняются */
    us_product_t p;
    MT_ASSERT_TRUE(us_product_init(&p, "", "Name", 100, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, "   ", "Name", 100, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, "A", "Name", -1, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, "A", "Name", 100, -1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, NULL, "Name", 100, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, "A", NULL, 100, 1) != US_OK);
}

static void test_product_reserve_full_stock(void) {
    /* 2.1.5: зарезервировать ровно весь остаток — корректная операция */
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&p, 5));
    MT_ASSERT_INT_EQ(0, p.stock);
}

/* --- Спецификация 2.4: заказ --- */

static void test_order_legal_path_new_paid_shipped(void) {
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 1, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_OK, us_order_pay(&order));
    MT_ASSERT_INT_EQ(US_OK, us_order_ship(&order));
    MT_ASSERT_INT_EQ(US_ORDER_SHIPPED, order.status);
}

static void test_order_ship_from_new_forbidden(void) {
    /* 2.4.1: NEW -> SHIPPED запрещён */
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    us_order_create(&order, 1, "student", &cart, NULL, 0, 0);
    MT_ASSERT_TRUE(us_order_ship(&order) != US_OK);
    MT_ASSERT_INT_EQ(US_ORDER_NEW, order.status);
}

static void test_order_pay_after_cancel_forbidden(void) {
    /* 2.4.1: CANCELLED -> PAID запрещён */
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    us_order_create(&order, 1, "student", &cart, NULL, 0, 0);
    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_TRUE(us_order_pay(&order) != US_OK);
    MT_ASSERT_INT_EQ(US_ORDER_CANCELLED, order.status);
}

static void test_order_cancel_after_ship_forbidden(void) {
    /* 2.4.1: SHIPPED -> CANCELLED запрещён, stock не меняется */
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2);
    us_order_create(&order, 1, "student", &cart, NULL, 0, 0);
    us_order_pay(&order);
    us_order_ship(&order);
    MT_ASSERT_TRUE(us_order_cancel(&order) != US_OK);
    MT_ASSERT_INT_EQ(US_ORDER_SHIPPED, order.status);
    MT_ASSERT_INT_EQ(8, p.stock);
}

static void test_order_cancel_from_new_releases_stock(void) {
    /* 2.4.1 + откат: NEW -> CANCELLED возвращает резерв в stock */
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 3);
    us_order_create(&order, 1, "student", &cart, NULL, 0, 0);
    MT_ASSERT_INT_EQ(7, p.stock);
    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(10, p.stock);
}

static void test_order_create_rollback_on_reserve_failure(void) {
    /* 2.4.2: ошибка резервирования ЛЮБОЙ строки полностью откатывает изменения */
    us_product_t a, b;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&a, "A", "A", 1000, 5);
    us_product_init(&b, "B", "B", 1000, 1);
    us_cart_init(&cart);
    us_cart_add(&cart, &a, 2); /* резерв проходит: 5 -> 3 */
    us_cart_add(&cart, &b, 3); /* резерв падает: stock 1 < 3 */
    MT_ASSERT_TRUE(us_order_create(&order, 1, "student", &cart, NULL, 0, 0) != US_OK);
    MT_ASSERT_INT_EQ(5, a.stock); /* откат */
    MT_ASSERT_INT_EQ(1, b.stock);
    MT_ASSERT_INT_EQ(2, (int)cart.count); /* корзина цела при неудаче */
}

static void test_order_snapshot_independent_of_cart(void) {
    /* 2.4.3: заказ хранит независимый снимок корзины */
    us_product_t a, c;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&a, "A", "A", 6000, 10);
    us_product_init(&c, "C", "C", 1000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &a, 1);
    us_order_create(&order, 1, "student", &cart, NULL, 0, 0);
    us_cart_add(&cart, &c, 5);
    MT_ASSERT_INT_EQ(1, (int)order.cart.count);
    MT_ASSERT_INT_EQ(1, order.cart.lines[0].quantity);
}

/* --- Спецификация 2.5: хранение (обычные данные и вместимость) --- */

static void test_parse_line_regular_and_oversize(void) {
    /* 2.1.3: слишком длинный ввод отвергается; обычный парсится с нормализацией SKU */
    us_product_t p;
    const uint8_t good[] = "sku2,Widget,250,7";
    uint8_t big[200];
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(good, sizeof(good) - 1, &p));
    MT_ASSERT_STR_EQ("SKU2", p.sku);
    MT_ASSERT_INT_EQ(250, p.price_cents);
    MT_ASSERT_INT_EQ(7, p.stock);
    memset(big, 'A', sizeof(big));
    MT_ASSERT_TRUE(us_parse_product_line(big, sizeof(big), &p) != US_OK);
    MT_ASSERT_TRUE(us_parse_product_line(big, 0, &p) != US_OK);
}

static void test_repo_regular_put_find(void) {
    us_repository_t repo;
    us_product_t p, found;
    us_repository_init(&repo);
    us_product_init(&p, "SKU1", "Widget", 999, 3);
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &p));
    MT_ASSERT_TRUE(&p != us_repository_find(&repo, "SKU1")); /* копия, не указатель на вход */
    found = *us_repository_find(&repo, "SKU1");
    MT_ASSERT_INT_EQ(999, found.price_cents);
}

static void test_repo_put_capacity_error(void) {
    /* 2.5.2: переполнение репозитория — ошибка без записи за границы */
    us_repository_t repo;
    us_product_t p;
    char sku[US_SKU_MAX];
    int i;
    us_repository_init(&repo);
    for (i = 0; i < US_PRODUCTS_MAX; ++i) {
        sprintf(sku, "P%d", i);
        us_product_init(&p, sku, "Item", 100, 1);
        MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &p));
    }
    us_product_init(&p, "OVER", "Item", 100, 1);
    MT_ASSERT_TRUE(us_repository_put(&repo, &p) != US_OK);
    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, (int)repo.count);
}

static void test_repo_search_respects_capacity(void) {
    us_repository_t repo;
    us_product_t p, results[2];
    int i;
    us_repository_init(&repo);
    for (i = 0; i < 5; ++i) {
        char sku[8];
        sprintf(sku, "X%d", i);
        us_product_init(&p, sku, "Widget", 100, 1);
        us_repository_put(&repo, &p);
    }
    MT_ASSERT_INT_EQ(2, (int)us_repository_search(&repo, "Widget", results, 2));
}

/* --- Границы строк: 2.1.1, 2.1.3 (слишком длинный ввод отвергается) --- */

static void test_product_rejects_oversize_strings(void) {
    us_product_t p;
    char big[128];
    memset(big, 'S', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    MT_ASSERT_TRUE(us_product_init(&p, big, "Name", 100, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(&p, "A", big, 100, 1) != US_OK);
    MT_ASSERT_TRUE(us_product_init(NULL, "A", "N", 1, 1) != US_OK);
}

static void test_order_rejects_oversize_username(void) {
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    char user[64];
    us_product_init(&p, "A", "A", 6000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    memset(user, 'u', sizeof(user) - 1);
    user[sizeof(user) - 1] = '\0';
    MT_ASSERT_TRUE(us_order_create(&order, 1, user, &cart, NULL, 0, 0) != US_OK);
    MT_ASSERT_INT_EQ(10, p.stock); /* ничего не зарезервировано при ошибке аргумента */
}

int main(void) {
    MT_RUN(test_product_regular_initialization);
    MT_RUN(test_regular_cart_subtotal);
    MT_RUN(test_regular_total);
    MT_RUN(test_pricing_save10_at_10000_inclusive);
    MT_RUN(test_pricing_fixed5_not_negative);
    MT_RUN(test_pricing_vip_after_promo);
    MT_RUN(test_pricing_tax_after_discounts);
    MT_RUN(test_pricing_tax_negative_bps_rejected);
    MT_RUN(test_pricing_free_shipping_at_5000_inclusive);
    MT_RUN(test_pricing_half_up_rounding);
    MT_RUN(test_cart_add_same_sku_increases);
    MT_RUN(test_cart_remove_missing_idempotent);
    MT_RUN(test_cart_remove_middle_shifts);
    MT_RUN(test_cart_subtotal_int64);
    MT_RUN(test_product_sku_normalized);
    MT_RUN(test_product_rejects_bad_input);
    MT_RUN(test_product_reserve_full_stock);
    MT_RUN(test_order_legal_path_new_paid_shipped);
    MT_RUN(test_order_ship_from_new_forbidden);
    MT_RUN(test_order_pay_after_cancel_forbidden);
    MT_RUN(test_order_cancel_after_ship_forbidden);
    MT_RUN(test_order_cancel_from_new_releases_stock);
    MT_RUN(test_order_create_rollback_on_reserve_failure);
    MT_RUN(test_order_snapshot_independent_of_cart);
    MT_RUN(test_repo_regular_put_find);
    MT_RUN(test_parse_line_regular_and_oversize);
    /*Tests that corrupt the stack on the buggy build run last (AV crash): */
    MT_RUN(test_cart_capacity_error);
    MT_RUN(test_product_rejects_oversize_strings);
    MT_RUN(test_order_rejects_oversize_username);
    MT_RUN(test_repo_put_capacity_error);
    MT_RUN(test_repo_search_respects_capacity);
    return MT_RESULT();
}
