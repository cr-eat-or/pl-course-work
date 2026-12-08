#include "minitest.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "unishop/pricing.h"

/* ---------- вспомогательные функции ---------- */

static void fill(char *dst, char ch, size_t len) {
    memset(dst, ch, len);
    dst[len] = '\0';
}

static void make_products(us_product_t *items, int n, int stock) {
    char sku[US_SKU_MAX];
    int i;
    for (i = 0; i < n; ++i) {
        sku[0] = 'P';
        sku[1] = (char)('a' + i);
        sku[2] = '\0';
        us_product_init(&items[i], sku, "Item", 1000, stock);
    }
}

static void cart_with_one(us_cart_t *cart, us_product_t *p, int64_t price, int qty) {
    us_product_init(p, "A", "A", price, 100);
    us_cart_init(cart);
    us_cart_add(cart, p, qty);
}

/* ---------- product.c ---------- */

static void test_product_init_long_strings(void) {
    us_product_t *p = malloc(sizeof(*p));
    char sku[US_SKU_MAX + 8];
    char name[US_NAME_MAX + 8];
    MT_ASSERT_TRUE(p != NULL);
    memset(p, 0, sizeof(*p));
    fill(sku, 'S', US_SKU_MAX);
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_product_init(p, sku, "Name", 100, 1));
    MT_ASSERT_INT_EQ(0, p->sku[0]);
    fill(name, 'N', US_NAME_MAX);
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_product_init(p, "S", name, 100, 1));
    MT_ASSERT_INT_EQ(0, p->name[0]);
    fill(sku, 'S', US_SKU_MAX - 1);
    fill(name, 'N', US_NAME_MAX - 1);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(p, sku, name, 0, 0));
    free(p);
}

static void test_product_init_negative_price(void) {
    us_product_t p;
    memset(&p, 0, sizeof(p));
    MT_ASSERT_TRUE(us_product_init(&p, "A", "A", -1, 1) != US_OK);
    MT_ASSERT_INT_EQ(0, p.sku[0]);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "A", "A", 0, 1));
}

static void test_product_reserve_whole_stock(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&p, 5));
    MT_ASSERT_INT_EQ(0, p.stock);
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_ERR_STOCK, us_product_reserve(&p, 6));
    MT_ASSERT_INT_EQ(5, p.stock);
}

static void test_product_reserve_zero_quantity(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_reserve(&p, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_reserve(&p, -1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_reserve(&p, INT_MIN));
    MT_ASSERT_INT_EQ(5, p.stock);
}

static void test_product_release_invalid_quantity(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 3);
    MT_ASSERT_INT_EQ(US_OK, us_product_release(&p, 2));
    MT_ASSERT_INT_EQ(5, p.stock);
    MT_ASSERT_TRUE(us_product_release(&p, -1) != US_OK);
    MT_ASSERT_INT_EQ(5, p.stock);
    us_product_init(&p, "A", "A", 100, 1);
    MT_ASSERT_TRUE(us_product_release(&p, INT_MAX) != US_OK);
    MT_ASSERT_INT_EQ(1, p.stock);
}

/* ---------- cart.c ---------- */

static void test_cart_add_capacity(void) {
    us_product_t items[US_CART_MAX + 1];
    us_cart_t *cart = malloc(sizeof(*cart));
    int i;
    MT_ASSERT_TRUE(cart != NULL);
    make_products(items, US_CART_MAX + 1, 5);
    us_cart_init(cart);
    for (i = 0; i < US_CART_MAX; ++i) {
        MT_ASSERT_INT_EQ(US_OK, us_cart_add(cart, &items[i], 1));
    }
    MT_ASSERT_INT_EQ(US_CART_MAX, cart->count);
    MT_ASSERT_TRUE(us_cart_add(cart, &items[US_CART_MAX], 1) != US_OK);
    MT_ASSERT_INT_EQ(US_CART_MAX, cart->count);
    free(cart);
}

static void test_cart_add_zero_quantity(void) {
    us_product_t p;
    us_cart_t cart;
    us_product_init(&p, "A", "A", 100, 5);
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(&cart, &p, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(&cart, &p, -1));
    MT_ASSERT_INT_EQ(0, cart.count);
}

static void test_cart_add_same_sku_sums(void) {
    us_product_t p;
    us_cart_t cart;
    us_product_init(&p, "A", "A", 100, 10);
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p, 2));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p, 3));
    MT_ASSERT_INT_EQ(1, cart.count);
    MT_ASSERT_INT_EQ(5, cart.lines[0].quantity);
    MT_ASSERT_TRUE(us_cart_add(&cart, &p, INT_MAX) != US_OK);
    MT_ASSERT_INT_EQ(5, cart.lines[0].quantity);
}

static void test_cart_remove_middle_and_full(void) {
    us_product_t items[US_CART_MAX];
    us_cart_t *cart = malloc(sizeof(*cart));
    int i;
    MT_ASSERT_TRUE(cart != NULL);
    make_products(items, US_CART_MAX, 5);
    us_cart_init(cart);
    for (i = 0; i < US_CART_MAX; ++i) {
        us_cart_add(cart, &items[i], i + 1);
    }
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(cart, items[0].sku));
    MT_ASSERT_INT_EQ(US_CART_MAX - 1, cart->count);
    MT_ASSERT_TRUE(cart->lines[0].product == &items[1]);
    MT_ASSERT_INT_EQ(2, cart->lines[0].quantity);
    MT_ASSERT_TRUE(cart->lines[US_CART_MAX - 2].product == &items[US_CART_MAX - 1]);
    MT_ASSERT_INT_EQ(US_ERR_NOT_FOUND, us_cart_remove(cart, "NONE"));
    MT_ASSERT_INT_EQ(US_CART_MAX - 1, cart->count);
    free(cart);
}

static void test_cart_subtotal_large_values(void) {
    us_product_t p;
    us_cart_t cart;
    cart_with_one(&cart, &p, 3000000000LL, 2);
    MT_ASSERT_TRUE(6000000000LL == us_cart_subtotal(&cart));
}

/* ---------- pricing.c ---------- */

static void test_pricing_negative_tax(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 1000, 1);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, -1, &price));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, INT_MIN, &price));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, 10001, &price));
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 10000, &price));
    MT_ASSERT_INT_EQ(2499, price.total);
}

static void test_pricing_fixed_coupon_cap(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 300, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "FIXED5", 0, 0, &price));
    MT_ASSERT_INT_EQ(300, price.discount);
    MT_ASSERT_INT_EQ(499, price.total);
    MT_ASSERT_TRUE(price.total >= 0);
}

static void test_pricing_tax_overflow(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 1000000000000000LL, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 10000, &price));
    MT_ASSERT_TRUE(1000000000000000LL == price.tax);
    MT_ASSERT_TRUE(2000000000000000LL == price.total);
}

static void test_pricing_invalid_cart(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 1000, 1);
    cart.count = US_CART_MAX + 1;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, 0, &price));
    cart.count = 1;
    cart.lines[0].product = NULL;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, 0, &price));
}

/* ---------- регрессионные проверки (проходят и до исправлений) ---------- */

static void test_pricing_table_regression(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 10000, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 0, 0, &price));
    MT_ASSERT_INT_EQ(1000, price.discount);
    MT_ASSERT_INT_EQ(9000, price.total);
    cart_with_one(&cart, &p, 10001, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 0, 0, &price));
    MT_ASSERT_INT_EQ(1000, price.discount);
    MT_ASSERT_INT_EQ(9001, price.total);
    cart_with_one(&cart, &p, 4999, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_INT_EQ(5498, price.total);
    cart_with_one(&cart, &p, 5000, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_INT_EQ(5000, price.total);
    cart_with_one(&cart, &p, 5001, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_INT_EQ(5001, price.total);
    cart_with_one(&cart, &p, 2000, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 1, 0, &price));
    MT_ASSERT_INT_EQ(2399, price.total);
    cart_with_one(&cart, &p, 20000, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 1, 0, &price));
    MT_ASSERT_INT_EQ(2900, price.discount);
    MT_ASSERT_INT_EQ(17100, price.total);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "save10", 0, 0, &price));
    MT_ASSERT_INT_EQ(20000, price.total);
    /* пример из плана курсовой */
    cart_with_one(&cart, &p, 10000, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 1, 2000, &price));
    MT_ASSERT_INT_EQ(1450, price.discount);
    MT_ASSERT_INT_EQ(1710, price.tax);
    MT_ASSERT_INT_EQ(0, price.shipping);
    MT_ASSERT_INT_EQ(10260, price.total);
}

static void test_pricing_error_keeps_output(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    cart_with_one(&cart, &p, 1000, 1);
    price.subtotal = price.discount = price.tax = price.shipping = price.total = 777;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, 10001, &price));
    MT_ASSERT_INT_EQ(777, price.subtotal);
    MT_ASSERT_INT_EQ(777, price.discount);
    MT_ASSERT_INT_EQ(777, price.tax);
    MT_ASSERT_INT_EQ(777, price.shipping);
    MT_ASSERT_INT_EQ(777, price.total);
}

/* Проверка обработки SKU, состоящего только из пробелов */
static void test_product_init_sku_only_spaces(void) {
    us_product_t p;

    MT_ASSERT_INT_EQ(
        US_ERR_ARGUMENT,
        us_product_init(&p, "   ", "Name", 100, 1)
    );
}

/* Проверка, что нулевое количество нельзя добавить к запасу */
static void test_product_release_zero_quantity(void) {
    us_product_t p;

    us_product_init(&p, "A", "A", 100, 3);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_release(&p, 0));
    MT_ASSERT_INT_EQ(3, p.stock);
}

/* Проверка допустимого пополнения запаса ровно до INT_MAX */
static void test_product_release_int_max_boundary(void) {
    us_product_t p;

    us_product_init(&p, "A", "A", 100, INT_MAX - 1);

    MT_ASSERT_INT_EQ(US_OK, us_product_release(&p, 1));
    MT_ASSERT_INT_EQ(INT_MAX, p.stock);
}

/* Проверка расчёта стоимости корзины ровно на максимальной вместимости */
static void test_pricing_cart_at_max_capacity(void) {
    us_product_t items[US_CART_MAX];
    us_cart_t cart;
    us_price_t price;
    int i;

    make_products(items, US_CART_MAX, 5);
    us_cart_init(&cart);

    for (i = 0; i < US_CART_MAX; ++i) {
        MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &items[i], 1));
    }

    MT_ASSERT_INT_EQ(US_CART_MAX, cart.count);
    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_TRUE(price.subtotal == (int64_t)US_CART_MAX * 1000);
}

/* Проверка корректной обработки обычной корзины с одним товаром */
static void test_pricing_single_item_cart(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;

    cart_with_one(&cart, &p, 1200, 2);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 0, &price));
    MT_ASSERT_INT_EQ(2400, price.subtotal);
    MT_ASSERT_INT_EQ(2899, price.total);
}

/* ---------- запуск ---------- */

typedef struct {
    const char *name;
    void (*fn)(void);
} test_case_t;

#define TC(fn) { #fn, fn }

static const test_case_t TESTS[] = {
    TC(test_product_init_long_strings),
    TC(test_product_init_negative_price),
    TC(test_product_reserve_whole_stock),
    TC(test_product_reserve_zero_quantity),
    TC(test_product_release_invalid_quantity),
    TC(test_cart_add_capacity),
    TC(test_cart_add_zero_quantity),
    TC(test_cart_add_same_sku_sums),
    TC(test_cart_remove_middle_and_full),
    TC(test_cart_subtotal_large_values),
    TC(test_pricing_negative_tax),
    TC(test_pricing_fixed_coupon_cap),
    TC(test_pricing_tax_overflow),
    TC(test_pricing_invalid_cart),
    TC(test_pricing_table_regression),
    TC(test_pricing_error_keeps_output),
    TC(test_product_init_sku_only_spaces),
    TC(test_product_release_zero_quantity),
    TC(test_product_release_int_max_boundary),
    TC(test_pricing_cart_at_max_capacity),
    TC(test_pricing_single_item_cart),
};

int main(int argc, char **argv) {
    size_t i;
    for (i = 0; i < sizeof(TESTS) / sizeof(TESTS[0]); ++i) {
        if (argc > 1 && strcmp(argv[1], TESTS[i].name) != 0) {
            continue;
        }
        mt_tests++;
        {
            int before = mt_failures;
            TESTS[i].fn();
            printf("[%s] %s\n", before == mt_failures ? "PASS" : "FAIL", TESTS[i].name);
        }
    }
    if (mt_tests == 0) {
        fprintf(stderr, "unknown test: %s\n", argc > 1 ? argv[1] : "");
        return 2;
    }
    return MT_RESULT();
}