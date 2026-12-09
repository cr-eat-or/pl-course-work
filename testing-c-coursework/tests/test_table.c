#include "minitest.h"

#include "unishop/auth.h"
#include "unishop/cart.h"
#include "unishop/files.h"
#include "unishop/order.h"
#include "unishop/pricing.h"
#include "unishop/product.h"
#include "unishop/storage.h"

/* === Таблица 1: us_product_init валидные/невалидные входы === */

typedef struct {
    const char *sku;
    const char *name;
    int64_t price;
    int stock;
    int expect_ok;
} product_init_case_t;

static void test_table_product_init(void) {
    static const product_init_case_t cases[] = {
        {"AB", "Alpha", 100, 5, 1},
        {"Z9", "Zulu", 0, 0, 1},
        {"", "Empty", 100, 5, 0},
        {"AB", "NegStock", 100, -1, 0},
        {NULL, "NullSku", 100, 5, 0},
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t p;
        int rc = us_product_init(&p, cases[i].sku, cases[i].name,
                                 cases[i].price, cases[i].stock);
        if (cases[i].expect_ok) {
            MT_ASSERT_INT_EQ(US_OK, rc);
        } else {
            MT_ASSERT_TRUE(rc != US_OK);
        }
    }
}

/* === Таблица 2: us_product_reserve === */

typedef struct {
    int stock;
    int qty;
    int expected_rc;
    int expected_stock_after;
} reserve_case_t;

static void test_table_product_reserve(void) {
    static const reserve_case_t cases[] = {
        {10, 3,  US_OK,         7},
        {10, 10, US_OK,         0},
        {10, 11, US_ERR_STOCK,  10},
        {5,  0,  US_OK,         5},
        {0,  1,  US_ERR_STOCK,  0},
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t p;
        us_product_init(&p, "R", "R", 100, cases[i].stock);
        int rc = us_product_reserve(&p, cases[i].qty);
        MT_ASSERT_INT_EQ(cases[i].expected_rc, rc);
        MT_ASSERT_INT_EQ(cases[i].expected_stock_after, p.stock);
    }
}

/* === Таблица 3: us_calculate_total комбинации === */

typedef struct {
    int64_t unit_price;
    int qty;
    const char *coupon;
    int vip;
    int tax_bp;
    int64_t expect_total;
} pricing_case_t;

static void test_table_pricing(void) {
    static const pricing_case_t cases[] = {
        {5000, 1, NULL,     0, 0,    5000},  /* subtotal=5000, ship free (>=5000), total=5000 */
        {4000, 1, NULL,     0, 0,    4499},  /* subtotal=4000 < 5000, ship 499 */
        {10000,1, "SAVE10", 0, 0,    9000},  /* disc=1000, discounted=9000, ship=0, total=9000 */
        {300,  1, "FIXED5", 0, 0,    499},   /* disc capped to 300, discounted=0, ship=499 */
        {20000,1, "SAVE10", 1, 1000, 18810}, /* promo=2000,VIP=900,disc=2900,d=17100,tax=1710,ship=0 */
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t p;
        us_cart_t c;
        us_price_t price;
        us_product_init(&p, "T", "T", cases[i].unit_price, 100);
        us_cart_init(&c);
        us_cart_add(&c, &p, cases[i].qty);
        int rc = us_calculate_total(&c, cases[i].coupon, cases[i].vip, cases[i].tax_bp, &price);
        MT_ASSERT_INT_EQ(US_OK, rc);
        MT_ASSERT_INT_EQ(cases[i].expect_total, price.total);
    }
}

/* === Таблица 4: Order state transitions (12 сочетаний) === */

typedef struct {
    us_order_status_t initial;
    const char *op;
    int expected_rc;
    us_order_status_t expected_status;
    int expected_stock;
} order_state_case_t;

static void test_table_order_states(void) {
    static const order_state_case_t cases[] = {
        /* NEW */
        {US_ORDER_NEW,      "pay",    US_OK,        US_ORDER_PAID,     50},
        {US_ORDER_NEW,      "ship",   US_ERR_STATE, US_ORDER_NEW,      50},
        {US_ORDER_NEW,      "cancel", US_OK,        US_ORDER_CANCELLED,51},
        /* PAID */
        {US_ORDER_PAID,     "pay",    US_ERR_STATE, US_ORDER_PAID,     50},
        {US_ORDER_PAID,     "ship",   US_OK,        US_ORDER_SHIPPED,  50},
        {US_ORDER_PAID,     "cancel", US_ERR_STATE, US_ORDER_PAID,     50},
        /* SHIPPED */
        {US_ORDER_SHIPPED,  "pay",    US_ERR_STATE, US_ORDER_SHIPPED,  50},
        {US_ORDER_SHIPPED,  "ship",   US_ERR_STATE, US_ORDER_SHIPPED,  50},
        {US_ORDER_SHIPPED,  "cancel", US_ERR_STATE, US_ORDER_SHIPPED,  50},
        /* CANCELLED */
        {US_ORDER_CANCELLED,"pay",    US_ERR_STATE, US_ORDER_CANCELLED,50},
        {US_ORDER_CANCELLED,"ship",   US_ERR_STATE, US_ORDER_CANCELLED,50},
        {US_ORDER_CANCELLED,"cancel", US_ERR_STATE, US_ORDER_CANCELLED,50},
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_order_t order;
        us_product_t p;
        us_product_init(&p, "S", "S", 1000, 50);
        order.id = 1;
        strcpy(order.username, "test");
        order.status = cases[i].initial;
        us_cart_init(&order.cart);
        us_cart_add(&order.cart, &p, 1);
        order.price.subtotal = 1000;
        order.price.total = 1000;

        int rc;
        if (strcmp(cases[i].op, "pay") == 0) {
            rc = us_order_pay(&order);
        } else if (strcmp(cases[i].op, "ship") == 0) {
            rc = us_order_ship(&order);
        } else {
            rc = us_order_cancel(&order);
        }
        MT_ASSERT_INT_EQ(cases[i].expected_rc, rc);
        MT_ASSERT_INT_EQ((int)cases[i].expected_status, (int)order.status);
        MT_ASSERT_INT_EQ(cases[i].expected_stock, p.stock);
    }
}

/* === Таблица 5: us_auth_register пароли === */

typedef struct {
    const char *user;
    const char *pass;
    const char *email;
    int expect_ok;
} auth_reg_case_t;

static void test_table_auth_register_passwords(void) {
    static const auth_reg_case_t cases[] = {
        {"u1", "abcd1234", "a@b.c", 1},   /* 8 chars, has letters+digits */
        {"u2", "abcdef12345", "a@b.c", 1}, /* 11 chars */
        {"u3", "1234567", "a@b.c", 0},    /* 7 chars — too short */
        {"u4", "abcdefgh", "a@b.c", 0},   /* 8 chars, no digits */
        {"u5", "12345678", "a@b.c", 0},   /* 8 chars, no letters */
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_auth_t a;
        us_auth_init(&a);
        int rc = us_auth_register(&a, cases[i].user, cases[i].pass, cases[i].email);
        if (cases[i].expect_ok) {
            MT_ASSERT_INT_EQ(US_OK, rc);
        } else {
            MT_ASSERT_TRUE(rc != US_OK);
        }
    }
}

/* === Таблица 6: us_parse_product_line === */

typedef struct {
    const char *input;
    int expect_ok;
} parse_case_t;

static void test_table_parse_product_line(void) {
    static const parse_case_t cases[] = {
        {"AB,Keyboard,1500,10", 1},
        {"X,Item,0,0",          1},
        {"only_three,fields",   0},
        {"A,B,notanum,5",       0},
        {"",                    0},
    };
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t p;
        int rc = us_parse_product_line((const uint8_t *)cases[i].input,
                                       strlen(cases[i].input), &p);
        if (cases[i].expect_ok) {
            MT_ASSERT_INT_EQ(US_OK, rc);
        } else {
            MT_ASSERT_TRUE(rc != US_OK);
        }
    }
}

/* === Таблица 7: us_repository_put + find === */

typedef struct {
    const char *sku;
    const char *name;
    int64_t price;
    int stock;
} repo_put_case_t;

static void test_table_repository(void) {
    static const repo_put_case_t cases[] = {
        {"K1", "Key", 100, 5},
        {"M2", "Mouse", 200, 3},
        {"S3", "Stand", 50, 10},
    };
    us_repository_t r;
    size_t i;
    us_repository_init(&r);
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t p;
        us_product_init(&p, cases[i].sku, cases[i].name, cases[i].price, cases[i].stock);
        MT_ASSERT_INT_EQ(US_OK, us_repository_put(&r, &p));
    }
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        us_product_t *found = us_repository_find(&r, cases[i].sku);
        MT_ASSERT_TRUE(found != NULL);
        MT_ASSERT_INT_EQ(cases[i].price, found->price_cents);
    }
    MT_ASSERT_TRUE(us_repository_find(&r, "NOPE") == NULL);
}

/* === Таблица 8: Shipping boundary === */

static void test_table_shipping_boundary(void) {
    static const int64_t thresholds[] = {4999, 5000, 5001};
    size_t i;
    for (i = 0; i < 3; ++i) {
        us_product_t p;
        us_cart_t c;
        us_price_t price;
        us_product_init(&p, "S", "S", thresholds[i], 100);
        us_cart_init(&c);
        us_cart_add(&c, &p, 1);
        us_calculate_total(&c, NULL, 0, 0, &price);
        if (thresholds[i] >= 5000) {
            MT_ASSERT_INT_EQ(0, price.shipping);
        } else {
            MT_ASSERT_INT_EQ(499, price.shipping);
        }
    }
}

int main(void) {
    MT_RUN(test_table_product_init);
    MT_RUN(test_table_product_reserve);
    MT_RUN(test_table_pricing);
    MT_RUN(test_table_order_states);
    MT_RUN(test_table_auth_register_passwords);
    MT_RUN(test_table_parse_product_line);
    MT_RUN(test_table_repository);
    MT_RUN(test_table_shipping_boundary);
    return MT_RESULT();
}
