#include "minitest.h"

#include "unishop/auth.h"
#include "unishop/cart.h"
#include "unishop/files.h"
#include "unishop/order.h"
#include "unishop/pricing.h"
#include "unishop/product.h"
#include "unishop/storage.h"

/* --- product_init --- */

static void test_unit_product_init_normal(void) {
    us_product_t p;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "SKU01", "Widget", 1500, 10));
    MT_ASSERT_STR_EQ("SKU01", p.sku);
    MT_ASSERT_STR_EQ("Widget", p.name);
    MT_ASSERT_INT_EQ(1500, p.price_cents);
    MT_ASSERT_INT_EQ(10, p.stock);
}

static void test_unit_product_init_empty_sku_rejected(void) {
    us_product_t p;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, "", "Name", 100, 5));
}

static void test_unit_product_init_null_args(void) {
    us_product_t p;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(NULL, "A", "N", 100, 1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, NULL, "N", 100, 1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, "A", NULL, 100, 1));
}

static void test_unit_product_init_negative_stock(void) {
    us_product_t p;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, "A", "N", 100, -1));
}

static void test_unit_negative_price_rejected(void) {
    us_product_t p;
    static const uint8_t negative[] = "A,Item,-1,2";
    static const uint8_t zero[] = "A,Item,0,2";
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, "A", "Item", -1, 2));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
                     us_parse_product_line(negative, sizeof(negative) - 1, &p));
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(zero, sizeof(zero) - 1, &p));
    MT_ASSERT_INT_EQ(0, p.price_cents);
}

static void test_unit_product_init_oversized_sku(void) {
    us_product_t p;
    MT_ASSERT_TRUE(us_product_init(&p, "TOO_LONG_SKU_1234567890", "N", 100, 1) != US_OK);
}

/* --- product_reserve --- */

static void test_unit_product_reserve_normal(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 10);
    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&p, 3));
    MT_ASSERT_INT_EQ(7, p.stock);
}

static void test_unit_product_reserve_all_stock(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&p, 5));
    MT_ASSERT_INT_EQ(0, p.stock);
}

static void test_unit_product_reserve_exceeds(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 3);
    MT_ASSERT_INT_EQ(US_ERR_STOCK, us_product_reserve(&p, 4));
    MT_ASSERT_INT_EQ(3, p.stock);
}

static void test_unit_product_reserve_negative(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_reserve(&p, -1));
}

/* --- product_release --- */

static void test_unit_product_release_normal(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    us_product_reserve(&p, 3);
    MT_ASSERT_INT_EQ(US_OK, us_product_release(&p, 2));
    MT_ASSERT_INT_EQ(4, p.stock);
}

static void test_unit_product_release_negative_rejected(void) {
    us_product_t p;
    us_product_init(&p, "A", "A", 100, 5);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_release(&p, -1));
    MT_ASSERT_INT_EQ(5, p.stock);
}

/* --- cart --- */

static void test_unit_cart_add_new_item(void) {
    us_product_t p;
    us_cart_t c;
    us_product_init(&p, "A", "A", 500, 10);
    us_cart_init(&c);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&c, &p, 2));
    MT_ASSERT_INT_EQ(1, (int)c.count);
    MT_ASSERT_INT_EQ(2, c.lines[0].quantity);
}

static void test_unit_cart_add_duplicate_increments(void) {
    us_product_t p;
    us_cart_t c;
    us_product_init(&p, "A", "A", 500, 10);
    us_cart_init(&c);
    us_cart_add(&c, &p, 2);
    us_cart_add(&c, &p, 3);
    MT_ASSERT_INT_EQ(1, (int)c.count);
    MT_ASSERT_INT_EQ(5, c.lines[0].quantity);
}

static void test_unit_cart_add_at_capacity(void) {
    us_product_t prods[16];
    us_cart_t c;
    int i;
    char sku[4];
    us_cart_init(&c);
    for (i = 0; i < 16; ++i) {
        sku[0] = 'A' + (char)i; sku[1] = 0;
        us_product_init(&prods[i], sku, sku, 100, 5);
        MT_ASSERT_INT_EQ(US_OK, us_cart_add(&c, &prods[i], 1));
    }
    us_product_t extra;
    us_product_init(&extra, "Z", "Z", 100, 5);
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_cart_add(&c, &extra, 1));
}

static void test_unit_cart_remove_existing(void) {
    us_product_t p;
    us_cart_t c;
    us_product_init(&p, "A", "A", 500, 10);
    us_cart_init(&c);
    us_cart_add(&c, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&c, "A"));
    MT_ASSERT_INT_EQ(0, (int)c.count);
}

static void test_unit_cart_remove_missing_idempotent(void) {
    us_cart_t c;
    us_cart_init(&c);
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&c, "X"));
}

static void test_unit_cart_subtotal_null(void) {
    MT_ASSERT_INT_EQ(0, us_cart_subtotal(NULL));
}

static void test_unit_cart_clear(void) {
    us_product_t p;
    us_cart_t c;
    us_product_init(&p, "A", "A", 500, 10);
    us_cart_init(&c);
    us_cart_add(&c, &p, 1);
    us_cart_clear(&c);
    MT_ASSERT_INT_EQ(0, (int)c.count);
}

/* --- auth --- */

static void test_unit_auth_register_valid(void) {
    us_auth_t a;
    us_auth_init(&a);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&a, "bob", "pass1234", "b@x.com"));
    MT_ASSERT_INT_EQ(1, (int)a.count);
}

static void test_unit_auth_register_password_exactly_8(void) {
    us_auth_t a;
    us_auth_init(&a);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&a, "u1", "abcd1234", "e@e.com"));
}

static void test_unit_auth_register_password_too_short(void) {
    us_auth_t a;
    us_auth_init(&a);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_register(&a, "u1", "abc12", "e@e.com"));
}

static void test_unit_auth_register_dup_case_insensitive(void) {
    us_auth_t a;
    us_auth_init(&a);
    us_auth_register(&a, "alice", "pass1234", "a@a.com");
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_auth_register(&a, "ALICE", "pass1234", "b@b.com"));
}

static void test_unit_auth_login_correct(void) {
    us_auth_t a;
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&a, "bob", "pass1234", 1000));
}

static void test_unit_auth_login_wrong(void) {
    us_auth_t a;
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&a, "bob", "wrong123", 1000));
}

static void test_unit_auth_issue_reset(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&a, "bob", 1000, tok, sizeof(tok)));
    MT_ASSERT_TRUE(tok[0] != '\0');
}

static void test_unit_auth_reset_expired(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    us_auth_issue_reset(&a, "bob", 1000, tok, sizeof(tok));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&a, "bob", tok, "newpass123", 2000));
}

/* --- storage --- */

static void test_unit_repo_put_find(void) {
    us_repository_t r;
    us_product_t p;
    us_repository_init(&r);
    us_product_init(&p, "AB", "Thing", 100, 5);
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&r, &p));
    us_product_t *found = us_repository_find(&r, "AB");
    MT_ASSERT_TRUE(found != NULL);
    MT_ASSERT_INT_EQ(100, found->price_cents);
}

static void test_unit_repo_put_at_capacity(void) {
    us_repository_t r;
    int i;
    char sku[4];
    us_product_t prods[32];
    us_repository_init(&r);
    for (i = 0; i < 32; ++i) {
        sku[0] = 'A' + (char)(i / 26); sku[1] = 'a' + (char)(i % 26); sku[2] = 0;
        us_product_init(&prods[i], sku, "x", 100, 1);
        us_repository_put(&r, &prods[i]);
    }
    us_product_t overflow;
    us_product_init(&overflow, "ZZ", "z", 1, 1);
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_repository_put(&r, &overflow));
}

static void test_unit_repo_search(void) {
    us_repository_t r;
    us_product_t results[4];
    us_product_t p1, p2;
    us_repository_init(&r);
    us_product_init(&p1, "A1", "Keyboard", 100, 5);
    us_product_init(&p2, "A2", "Mouse Pad", 200, 3);
    us_repository_put(&r, &p1);
    us_repository_put(&r, &p2);
    size_t n = us_repository_search(&r, "Mouse", results, 4);
    MT_ASSERT_INT_EQ(1, (int)n);
    MT_ASSERT_STR_EQ("A2", results[0].sku);
}

static void test_unit_repo_put_update_existing(void) {
    us_repository_t r;
    us_product_t p1, p2;
    us_repository_init(&r);
    us_product_init(&p1, "AB", "Old", 100, 5);
    us_repository_put(&r, &p1);
    us_product_init(&p2, "AB", "New", 200, 3);
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&r, &p2));
    us_product_t *found = us_repository_find(&r, "AB");
    MT_ASSERT_TRUE(found != NULL);
    MT_ASSERT_INT_EQ(200, found->price_cents);
    MT_ASSERT_INT_EQ(1, (int)r.count);
}

/* --- auth lock after 5 failures --- */

static void test_unit_auth_login_lock_after_5(void) {
    us_auth_t a;
    int i;
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    for (i = 0; i < 5; ++i) {
        us_auth_login(&a, "bob", "wrong123", 1000 + i);
    }
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&a, "bob", "pass1234", 1005));
}

/* --- auth reset password success --- */

static void test_unit_auth_reset_password_success(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&a, "bob", 1000, tok, sizeof(tok)));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&a, "bob", tok, "newpass123", 1500));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&a, "bob", "newpass123", 1600));
}

/* --- auth reset token single-use --- */

static void test_unit_auth_reset_token_single_use(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    us_auth_issue_reset(&a, "bob", 1000, tok, sizeof(tok));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&a, "bob", tok, "newpass123", 1500));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&a, "bob", tok, "other12345", 1500));
}

/* --- auth issue reset unknown user --- */

static void test_unit_auth_issue_reset_not_found(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    MT_ASSERT_INT_EQ(US_ERR_NOT_FOUND, us_auth_issue_reset(&a, "ghost", 1000, tok, sizeof(tok)));
}

/* --- order NULL guards --- */

static void test_unit_order_create_null(void) {
    us_order_t order;
    us_cart_t cart;
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(NULL, 1, "u", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(&order, 1, NULL, &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(&order, 1, "u", NULL, NULL, 0, 0));
}

static void test_unit_order_pay_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_pay(NULL));
}

static void test_unit_order_ship_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_ship(NULL));
}

static void test_unit_order_cancel_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_cancel(NULL));
}

/* --- storage NULL guards --- */

static void test_unit_repo_null_args(void) {
    us_product_t p;
    us_product_init(&p, "N", "N", 100, 1);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_put(NULL, &p));
    MT_ASSERT_TRUE(us_repository_find(NULL, "N") == NULL);
    MT_ASSERT_TRUE(us_repository_find((us_repository_t[1]){0}, NULL) == NULL);
    MT_ASSERT_INT_EQ(0, (int)us_repository_search(NULL, "x", &p, 1));
}

static void test_unit_repo_save_load_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_save(NULL, "path"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_load(NULL, "path"));
}

static void test_unit_repo_load_missing_file(void) {
    us_repository_t r;
    us_repository_init(&r);
    MT_ASSERT_INT_EQ(US_ERR_IO, us_repository_load(&r, "nonexistent_file_xyz.bin"));
}

/* --- files NULL guards --- */

static void test_unit_export_csv_null(void) {
    us_repository_t r;
    us_repository_init(&r);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(NULL, ".", "x.csv"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(&r, NULL, "x.csv"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(&r, ".", NULL));
}

static void test_unit_backup_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_backup_file(NULL, "b"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_backup_file("a", NULL));
}

static void test_unit_backup_nonexistent_src(void) {
    MT_ASSERT_INT_EQ(US_ERR_IO, us_backup_file("no_such_file.txt", "out.txt"));
}

static void test_unit_parse_null(void) {
    uint8_t data[] = "A,B,100,5";
    us_product_t p;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_parse_product_line(NULL, 8, &p));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_parse_product_line(data, 8, NULL));
}

/* --- дополнительные ветви --- */

static void test_unit_cart_add_null_args(void) {
    us_product_t p;
    us_cart_t c;
    us_product_init(&p, "Q", "Q", 100, 5);
    us_cart_init(&c);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(NULL, &p, 1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(&c, NULL, 1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(&c, &p, -1));
}

static void test_unit_repo_search_null_results(void) {
    us_repository_t r;
    us_repository_init(&r);
    MT_ASSERT_INT_EQ(0, (int)us_repository_search(&r, "x", NULL, 4));
}

static void test_unit_auth_reset_no_token(void) {
    us_auth_t a;
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&a, "bob", "anytoken", "newpass123", 1000));
}

static void test_unit_auth_reset_wrong_token(void) {
    us_auth_t a;
    char tok[32];
    us_auth_init(&a);
    us_auth_register(&a, "bob", "pass1234", "b@x.com");
    us_auth_issue_reset(&a, "bob", 1000, tok, sizeof(tok));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&a, "bob", "wrongtok", "newpass123", 1500));
}

static void test_unit_pricing_unknown_coupon(void) {
    us_product_t p;
    us_cart_t c;
    us_price_t price;
    us_product_init(&p, "C", "C", 20000, 10);
    us_cart_init(&c);
    us_cart_add(&c, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&c, "BOGUS", 0, 0, &price));
    MT_ASSERT_INT_EQ(0, price.discount);
}

/* Границы, выявленные при мутационном тестировании. */
static void test_auth_lock_duration_boundary(void) {
    us_auth_t auth;
    int i;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "bob", "pass1234", "b@x.com"));
    for (i = 0; i < 5; ++i)
        MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "bob", "wrong123", 1000 + i));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "bob", "pass1234", 1603));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "bob", "pass1234", 1604));
}

static void test_auth_reset_expiry_boundaries(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "bob", "pass1234", "b@x.com"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "bob", 1000, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&auth, "bob", token, "newpass123", 1900));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "bob", 1000, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&auth, "bob", token, "other123", 1901));
}

static void test_repo_load_full_capacity(void) {
    us_repository_t original, loaded;
    us_product_t product;
    size_t i;
    char sku[US_SKU_MAX];
    const char *path = "test_repo_full.bin";
    us_repository_init(&original);
    for (i = 0; i < US_PRODUCTS_MAX; ++i) {
        snprintf(sku, sizeof(sku), "S%u", (unsigned)i);
        MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, sku, "Item", 100, 1));
        MT_ASSERT_INT_EQ(US_OK, us_repository_put(&original, &product));
    }
    MT_ASSERT_INT_EQ(US_OK, us_repository_save(&original, path));
    MT_ASSERT_INT_EQ(US_OK, us_repository_load(&loaded, path));
    remove(path);
    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, loaded.count);
    MT_ASSERT_TRUE(us_repository_find(&loaded, sku) != NULL);
}

static void test_pricing_maximum_tax(void) {
    us_cart_t cart;
    us_product_t product;
    us_price_t price;
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A", "Item", 10000, 1));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 1));
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 10000, &price));
    MT_ASSERT_INT_EQ(10000, price.tax);
    MT_ASSERT_INT_EQ(20000, price.total);
}

int main(void) {
    MT_RUN(test_unit_product_init_normal);
    MT_RUN(test_unit_product_init_empty_sku_rejected);
    MT_RUN(test_unit_product_init_null_args);
    MT_RUN(test_unit_product_init_negative_stock);
    MT_RUN(test_unit_negative_price_rejected);
    MT_RUN(test_unit_product_init_oversized_sku);
    MT_RUN(test_unit_product_reserve_normal);
    MT_RUN(test_unit_product_reserve_all_stock);
    MT_RUN(test_unit_product_reserve_exceeds);
    MT_RUN(test_unit_product_reserve_negative);
    MT_RUN(test_unit_product_release_normal);
    MT_RUN(test_unit_product_release_negative_rejected);
    MT_RUN(test_unit_cart_add_new_item);
    MT_RUN(test_unit_cart_add_duplicate_increments);
    MT_RUN(test_unit_cart_add_at_capacity);
    MT_RUN(test_unit_cart_remove_existing);
    MT_RUN(test_unit_cart_remove_missing_idempotent);
    MT_RUN(test_unit_cart_subtotal_null);
    MT_RUN(test_unit_cart_clear);
    MT_RUN(test_unit_auth_register_valid);
    MT_RUN(test_unit_auth_register_password_exactly_8);
    MT_RUN(test_unit_auth_register_password_too_short);
    MT_RUN(test_unit_auth_register_dup_case_insensitive);
    MT_RUN(test_unit_auth_login_correct);
    MT_RUN(test_unit_auth_login_wrong);
    MT_RUN(test_unit_auth_issue_reset);
    MT_RUN(test_unit_auth_reset_expired);
    MT_RUN(test_unit_repo_put_find);
    MT_RUN(test_unit_repo_put_at_capacity);
    MT_RUN(test_unit_repo_search);
    MT_RUN(test_unit_repo_put_update_existing);
    MT_RUN(test_unit_auth_login_lock_after_5);
    MT_RUN(test_unit_auth_reset_password_success);
    MT_RUN(test_unit_auth_reset_token_single_use);
    MT_RUN(test_unit_auth_issue_reset_not_found);
    MT_RUN(test_unit_order_create_null);
    MT_RUN(test_unit_order_pay_null);
    MT_RUN(test_unit_order_ship_null);
    MT_RUN(test_unit_order_cancel_null);
    MT_RUN(test_unit_repo_null_args);
    MT_RUN(test_unit_repo_save_load_null);
    MT_RUN(test_unit_repo_load_missing_file);
    MT_RUN(test_unit_export_csv_null);
    MT_RUN(test_unit_backup_null);
    MT_RUN(test_unit_backup_nonexistent_src);
    MT_RUN(test_unit_parse_null);
    MT_RUN(test_unit_cart_add_null_args);
    MT_RUN(test_unit_repo_search_null_results);
    MT_RUN(test_unit_auth_reset_no_token);
    MT_RUN(test_unit_auth_reset_wrong_token);
    MT_RUN(test_unit_pricing_unknown_coupon);
    MT_RUN(test_auth_lock_duration_boundary);
    MT_RUN(test_auth_reset_expiry_boundaries);
    MT_RUN(test_repo_load_full_capacity);
    MT_RUN(test_pricing_maximum_tax);
    return MT_RESULT();
}
