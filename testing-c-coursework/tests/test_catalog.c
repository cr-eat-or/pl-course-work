/* Тесты студента 1: product, cart, pricing.
 *
 * Ниже три ПРИМЕРА шаблона (unit, табличный, интеграционный).
 * Ожидаемые значения посчитаны вручную по спецификации - перепроверьте их сами
 * до того, как засчитывать тест в квоту. Падение теста - это повод разобраться,
 * а не повод подгонять ожидание под результат программы.
 */
#include "minitest.h"
#include "suites.h"

#include <stdio.h>

#include "unishop/pricing.h"

/* ---------- вспомогательное ---------- */

static void make_cart_one_item(us_cart_t *cart, us_product_t *product,
                               int64_t price, int quantity) {
    us_product_init(product, "SKU1", "Item", price, 1000);
    us_cart_init(cart);
    us_cart_add(cart, product, quantity);
}

/* ---------- UNIT ---------- */

static void test_sku_is_trimmed_and_uppercased(void) {
    us_product_t product;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "  ab-1 ", "Name", 100, 1));
    MT_ASSERT_STR_EQ("AB-1", product.sku);
}

/* ---------- TABLE-DRIVEN ---------- */

typedef struct {
    const char *id;
    int64_t price;
    int quantity;
    const char *coupon;
    int vip;
    int tax_bp;
    int64_t discount;   /* договорённость: суммарная скидка (промокод + VIP) */
    int64_t tax;
    int64_t shipping;
    int64_t total;
} price_row_t;

static const price_row_t PRICE_ROWS[] = {
    /* id,                  price, qty, coupon,   vip, tax_bp, discount, tax,  ship, total */
    {"save10-at-threshold", 10000, 1,   "SAVE10", 0,   0,      1000,     0,    0,    9000},
    {"free-ship-at-5000",   5000,  1,   NULL,     0,   0,      0,        0,    0,    5000},
    {"ship-below-5000",     4999,  1,   NULL,     0,   0,      0,        0,    499,  5498},
    {"save10-vip-tax20",    10000, 1,   "SAVE10", 1,   2000,   1450,     1710, 0,    10260},
};

static void check_price_row(const price_row_t *row) {
    us_product_t product;
    us_cart_t cart;
    us_price_t out;
    make_cart_one_item(&cart, &product, row->price, row->quantity);
    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, row->coupon, row->vip, row->tax_bp, &out));
    MT_ASSERT_INT_EQ(row->discount, out.discount);
    MT_ASSERT_INT_EQ(row->tax, out.tax);
    MT_ASSERT_INT_EQ(row->shipping, out.shipping);
    MT_ASSERT_INT_EQ(row->total, out.total);
}

static void test_price_table(void) {
    size_t count = sizeof(PRICE_ROWS) / sizeof(PRICE_ROWS[0]);
    for (size_t i = 0; i < count; i++) {
        int before = mt_failures;
        check_price_row(&PRICE_ROWS[i]);
        if (mt_failures != before) {
            fprintf(stderr, "  ^ упала строка таблицы: %s\n", PRICE_ROWS[i].id);
        }
    }
}

/* ---------- INTEGRATION ---------- */

static void test_integration_products_to_cart_to_subtotal(void) {
    us_product_t a;
    us_product_t b;
    us_cart_t cart;
    us_product_init(&a, "A", "A", 1000, 10);
    us_product_init(&b, "B", "B", 250, 10);
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &a, 2));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &b, 4));
    MT_ASSERT_INT_EQ(3000, us_cart_subtotal(&cart));
}

void run_catalog_tests(void) {
    MT_RUN(test_sku_is_trimmed_and_uppercased);
    MT_RUN(test_price_table);
    MT_RUN(test_integration_products_to_cart_to_subtotal);
}
