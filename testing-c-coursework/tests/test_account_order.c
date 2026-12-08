#include "minitest.h"
#include "suites.h"
#include "unishop/auth.h"
#include "unishop/order.h"

/* ---------- UNIT ---------- */

static void test_auth_init_empty(void) {
    us_auth_t auth;
    auth.count = 1;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(0, auth.count);
}

static void test_register_null(void) {
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_register(NULL, "student", "Study1234", "a@example.test"));
}

static void test_register_accepts_max_email_length(void) {
    const char domain[] = "@example.test";
    char email[US_EMAIL_MAX];
    us_auth_t auth;

    memset(email, 'a', sizeof(email) - sizeof(domain));
    memcpy(email + sizeof(email) - sizeof(domain), domain, sizeof(domain));
    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", email));
    MT_ASSERT_INT_EQ(1, auth.count);
    MT_ASSERT_STR_EQ(email, auth.users[0].email);
}

static void test_auth_rejects_invalid_login_arguments(void) {
    us_auth_t auth;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_login(NULL, "student", "Study1234", 1000));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_login(&auth, NULL, "Study1234", 1000));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_login(&auth, "student", NULL, 1000));
}

static void test_registration_username_boundaries(void) {
    us_auth_t auth;
    char name[US_USER_MAX + 1];
    memset(name, 'a', sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_register(&auth, "", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_register(&auth, name, "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(0, auth.count);
    name[US_USER_MAX - 1] = '\0';
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, name, "Study1234", "a@example.test"));
    MT_ASSERT_STR_EQ(name, auth.users[0].username);
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "", "Study1234", 1000));
}

static void test_register_rejects_email_past_field_limit(void) {
    us_auth_t auth;
    char email[US_EMAIL_MAX + 1];
    const char domain[] = "@example.test";
    memset(email, 'a', sizeof(email) - sizeof(domain));
    memcpy(email + sizeof(email) - sizeof(domain), domain, sizeof(domain));
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_auth_register(&auth, "student", "Study1234", email));
    MT_ASSERT_INT_EQ(0, auth.count);
}

static void test_reset_rejects_invalid_arguments(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX] = "unchanged";
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_issue_reset(NULL, "student", 1000, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_issue_reset(&auth, NULL, 1000, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_issue_reset(&auth, "student", 1000, NULL, sizeof(token)));
    MT_ASSERT_INT_EQ(US_ERR_NOT_FOUND, us_auth_issue_reset(&auth, "unknown", 1000, token, sizeof(token)));
    MT_ASSERT_STR_EQ("unchanged", token);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_reset_password(NULL, "student", token, "Newpass123", 1001));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_reset_password(&auth, NULL, token, "Newpass123", 1001));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_reset_password(&auth, "student", NULL, "Newpass123", 1001));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_reset_password(&auth, "student", token, NULL, 1001));
}

static void test_reset_rejects_mismatched_token(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1000, token, sizeof(token)));

    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&auth, "student", "invalid", "Newpass123", 1001));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Study1234", 1002));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&auth, "student", token, "Newpass123", 1003));
}

static void test_order_rejects_invalid_arguments(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order = {0};
    char name[US_USER_MAX + 1];
    memset(name, 'a', sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A", "A", 1000, 5));
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 2));

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(NULL, 1, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(&order, 1, NULL, &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_order_create(&order, 1, "student", NULL, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_order_create(&order, 1, name, &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(5, product.stock);
    MT_ASSERT_INT_EQ(1, cart.count);
    MT_ASSERT_INT_EQ(2, cart.lines[0].quantity);
    MT_ASSERT_INT_EQ(0, order.id);
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_ship(NULL));
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_cancel(NULL));
}

static void test_login_valid(void) {
    us_auth_t auth;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Study1234", 1000));
}

static void test_login_resets_failures(void) {
    us_auth_t auth;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "student", "wrong", 1000));
    MT_ASSERT_INT_EQ(1, auth.users[0].failed_attempts);
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Study1234", 1001));
    MT_ASSERT_INT_EQ(0, auth.users[0].failed_attempts);
}

static void test_normalized_duplicate(void) {
    us_auth_t auth;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "Student", "Study1234", "a@example.test"));
    MT_ASSERT_TRUE(us_auth_register(&auth, "student", "Other1234", "b@example.test") != US_OK);
    MT_ASSERT_INT_EQ(1, auth.count);
    MT_ASSERT_STR_EQ("student", auth.users[0].username);
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "STUDENT", "Study1234", 1000));
}

static void test_issue_reset_respects_output_capacity(void) {
    us_auth_t auth;
    char previous[US_TOKEN_MAX];
    char output[US_TOKEN_MAX] = "unchanged";
    time_t expires;

    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1000, previous, sizeof(previous)));
    expires = auth.users[0].reset_expires;

    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_auth_issue_reset(&auth, "student", 1001, output, 0));
    MT_ASSERT_STR_EQ("unchanged", output);
    MT_ASSERT_STR_EQ(previous, auth.users[0].reset_token);
    MT_ASSERT_INT_EQ(expires, auth.users[0].reset_expires);

    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1002, output, strlen(previous) + 1));
    MT_ASSERT_STR_EQ(auth.users[0].reset_token, output);
    MT_ASSERT_INT_EQ(1902, auth.users[0].reset_expires);
}

static void test_reset_token_single_use(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1000, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&auth, "student", token, "Newpass123", 1001));
    MT_ASSERT_TRUE(us_auth_reset_password(&auth, "student", token, "Otherpass123", 1002) != US_OK);
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Newpass123", 1003));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&auth, "student", "", "Otherpass123", 0));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Newpass123", 1004));
}

static void test_order_pay_null(void) {
    MT_ASSERT_TRUE(us_order_pay(NULL) != US_OK);
}

static void test_order_accepts_max_username_length(void) {
    char username[US_USER_MAX];
    us_cart_t cart;
    us_order_t order;

    memset(username, 'a', sizeof(username) - 1);
    username[sizeof(username) - 1] = '\0';
    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 1, username, &cart, NULL, 0, 0));
    MT_ASSERT_STR_EQ(username, order.username);
}

static void test_order_reservation_rollback(void) {
    us_product_t first, second;
    us_cart_t cart;
    us_order_t order;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&first, "A", "A", 1000, 5));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&second, "B", "B", 500, 1));
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &first, 2));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &second, 2));
    MT_ASSERT_TRUE(us_order_create(&order, 1, "student", &cart, NULL, 0, 0) != US_OK);
    MT_ASSERT_INT_EQ(5, first.stock);
    MT_ASSERT_INT_EQ(1, second.stock);
    MT_ASSERT_INT_EQ(2, cart.count);
    MT_ASSERT_INT_EQ(2, cart.lines[0].quantity);
    MT_ASSERT_INT_EQ(2, cart.lines[1].quantity);

    /* Once both positions can be reserved, a pricing error must also roll back. */
    second.stock = 6;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_order_create(&order, 1, "student", &cart, NULL, 0, -1));
    MT_ASSERT_INT_EQ(5, first.stock);
    MT_ASSERT_INT_EQ(6, second.stock);
    MT_ASSERT_INT_EQ(2, cart.count);
    MT_ASSERT_INT_EQ(2, cart.lines[0].quantity);
    MT_ASSERT_INT_EQ(2, cart.lines[1].quantity);
}

/* ---------- TABLE-DRIVEN ---------- */

typedef struct {
    const char *name;
    const char *password;
    int succeeds;
} registration_row_t;

static void check_registration_row(const registration_row_t *row) {
    us_auth_t auth;
    int rc;
    us_auth_init(&auth);
    rc = us_auth_register(&auth, "student", row->password, "a@example.test");
    MT_ASSERT_INT_EQ(row->succeeds, rc == US_OK);
    MT_ASSERT_INT_EQ(row->succeeds, auth.count);
}

static void test_registration_table(void) {
    static const registration_row_t rows[] = {
        {"eight-valid", "Study123", 1},
        {"seven-short", "Study12", 0},
        {"no-digit", "abcdefghi", 0},
        {"no-letter", "123456789", 0},
        {"valid-long", "Study1234", 1}
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        int before = mt_failures;
        check_registration_row(&rows[i]);
        if (mt_failures != before) fprintf(stderr, "  ^ упала строка таблицы: %s\n", rows[i].name);
    }
}

typedef struct {
    const char *name;
    int reset;
    time_t at;
    int succeeds;
} time_row_t;

static void check_time_row(const time_row_t *row) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    int rc;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    if (row->reset) {
        MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1000, token, sizeof(token)));
        rc = us_auth_reset_password(&auth, "student", token, "Newpass123", row->at);
    } else {
        for (int i = 0; i < 5; ++i) {
            MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "student", "wrong", 1000));
        }
        rc = us_auth_login(&auth, "student", "Study1234", row->at);
    }
    MT_ASSERT_INT_EQ(row->succeeds, rc == US_OK);
}

static void test_auth_time_table(void) {
    static const time_row_t rows[] = {
        {"locked-before-end", 0, 1599, 0},
        {"unlocked-at-end", 0, 1600, 1},
        {"reset-before-expiry", 1, 1899, 1},
        {"reset-after-expiry", 1, 1901, 0}
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        int before = mt_failures;
        check_time_row(&rows[i]);
        if (mt_failures != before) fprintf(stderr, "  ^ упала строка таблицы: %s\n", rows[i].name);
    }
}

typedef struct {
    const char *name;
    us_order_status_t initial;
    int (*operation)(us_order_t *);
    int succeeds;
    us_order_status_t final;
    int stock;
} transition_row_t;

static void check_transition_row(const transition_row_t *row) {
    us_product_t product;
    us_order_t order = {0};
    int rc;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A", "Item", 1000, 5));
    order.status = row->initial;
    order.cart.count = 1;
    order.cart.lines[0].product = &product;
    order.cart.lines[0].quantity = 2;
    rc = row->operation(&order);
    MT_ASSERT_INT_EQ(row->succeeds, rc == US_OK);
    MT_ASSERT_INT_EQ(row->final, order.status);
    MT_ASSERT_INT_EQ(row->stock, product.stock);
}

static void test_order_transitions_table(void) {
    static const transition_row_t rows[] = {
        {"new-pay", US_ORDER_NEW, us_order_pay, 1, US_ORDER_PAID, 5},
        {"new-ship", US_ORDER_NEW, us_order_ship, 0, US_ORDER_NEW, 5},
        {"new-cancel", US_ORDER_NEW, us_order_cancel, 1, US_ORDER_CANCELLED, 7},
        {"paid-pay", US_ORDER_PAID, us_order_pay, 0, US_ORDER_PAID, 5},
        {"paid-ship", US_ORDER_PAID, us_order_ship, 1, US_ORDER_SHIPPED, 5},
        {"paid-cancel", US_ORDER_PAID, us_order_cancel, 0, US_ORDER_PAID, 5},
        {"shipped-pay", US_ORDER_SHIPPED, us_order_pay, 0, US_ORDER_SHIPPED, 5},
        {"shipped-ship", US_ORDER_SHIPPED, us_order_ship, 0, US_ORDER_SHIPPED, 5},
        {"shipped-cancel", US_ORDER_SHIPPED, us_order_cancel, 0, US_ORDER_SHIPPED, 5},
        {"cancelled-pay", US_ORDER_CANCELLED, us_order_pay, 0, US_ORDER_CANCELLED, 5},
        {"cancelled-ship", US_ORDER_CANCELLED, us_order_ship, 0, US_ORDER_CANCELLED, 5},
        {"cancelled-cancel", US_ORDER_CANCELLED, us_order_cancel, 0, US_ORDER_CANCELLED, 5}
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        int before = mt_failures;
        check_transition_row(&rows[i]);
        if (mt_failures != before) fprintf(stderr, "  ^ упала строка таблицы: %s\n", rows[i].name);
    }
}

/* ---------- INTEGRATION ---------- */

static void test_integration_register_login_reset_login(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "student", "Study1234", "a@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Study1234", 1000));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "student", 1001, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&auth, "student", token, "Newpass123", 1002));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "student", "Newpass123", 1003));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "student", "Study1234", 1004));
}

static void test_integration_cart_to_order_snapshot(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A", "Item", 1000, 10));
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 2));
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 7, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(8, product.stock);
    MT_ASSERT_INT_EQ(0, cart.count);
    MT_ASSERT_INT_EQ(US_ORDER_NEW, order.status);
    MT_ASSERT_INT_EQ(2499, order.price.total);
    MT_ASSERT_INT_EQ(1, order.cart.count);
    MT_ASSERT_INT_EQ(2, order.cart.lines[0].quantity);
    us_cart_clear(&cart);
    MT_ASSERT_INT_EQ(1, order.cart.count);
    MT_ASSERT_INT_EQ(2, order.cart.lines[0].quantity);
}

void run_account_order_tests(void) {
    MT_RUN(test_auth_rejects_invalid_login_arguments);
    MT_RUN(test_registration_username_boundaries);
    MT_RUN(test_register_rejects_email_past_field_limit);
    MT_RUN(test_reset_rejects_invalid_arguments);
    MT_RUN(test_reset_rejects_mismatched_token);
    MT_RUN(test_order_rejects_invalid_arguments);
    MT_RUN(test_auth_init_empty);
    MT_RUN(test_register_null);
    MT_RUN(test_register_accepts_max_email_length);
    MT_RUN(test_login_valid);
    MT_RUN(test_login_resets_failures);
    MT_RUN(test_normalized_duplicate);
    MT_RUN(test_issue_reset_respects_output_capacity);
    MT_RUN(test_reset_token_single_use);
    MT_RUN(test_order_pay_null);
    MT_RUN(test_order_accepts_max_username_length);
    MT_RUN(test_order_reservation_rollback);
    MT_RUN(test_registration_table);
    MT_RUN(test_auth_time_table);
    MT_RUN(test_order_transitions_table);
    MT_RUN(test_integration_register_login_reset_login);
    MT_RUN(test_integration_cart_to_order_snapshot);
}
