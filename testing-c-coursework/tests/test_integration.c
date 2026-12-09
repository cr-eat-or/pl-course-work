#include "minitest.h"

#include "unishop/cart.h"
#include "unishop/order.h"
#include "unishop/pricing.h"
#include "unishop/product.h"
#include "unishop/storage.h"
#include "unishop/auth.h"

/* === Интеграция 1: Полный жизненный цикл заказа (NEW → PAID → SHIPPED) === */

static void test_int_order_lifecycle_happy(void) {
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "LAP", "Laptop", 50000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 1);
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 101, "user1", &cart, NULL, 0, 2000));
    MT_ASSERT_INT_EQ((int)US_ORDER_NEW, (int)order.status);
    MT_ASSERT_INT_EQ(4, p.stock);
    MT_ASSERT_INT_EQ(US_OK, us_order_pay(&order));
    MT_ASSERT_INT_EQ((int)US_ORDER_PAID, (int)order.status);
    MT_ASSERT_INT_EQ(US_OK, us_order_ship(&order));
    MT_ASSERT_INT_EQ((int)US_ORDER_SHIPPED, (int)order.status);
}

/* === Интеграция 2: Отмена заказа восстанавливает остатки === */

static void test_int_order_cancel_restores_stock(void) {
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p, "MOU", "Mouse", 1500, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 3);
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 201, "user2", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(7, p.stock);
    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ((int)US_ORDER_CANCELLED, (int)order.status);
    MT_ASSERT_INT_EQ(10, p.stock);
}

/* === Интеграция 3: Откат при нехватке товара на второй позиции === */

static void test_int_order_create_rollback(void) {
    us_product_t p1, p2;
    us_cart_t cart;
    us_order_t order;
    us_product_init(&p1, "A", "Alpha", 1000, 5);
    us_product_init(&p2, "B", "Beta", 2000, 2);
    us_cart_init(&cart);
    us_cart_add(&cart, &p1, 3);
    us_cart_add(&cart, &p2, 5);
    int rc = us_order_create(&order, 301, "user3", &cart, NULL, 0, 0);
    MT_ASSERT_INT_EQ(US_ERR_STOCK, rc);
    MT_ASSERT_INT_EQ(5, p1.stock);
    MT_ASSERT_INT_EQ(2, p2.stock);
}

/* === Интеграция 4: Корзина → pricing с промокодом и VIP === */

static void test_int_cart_pricing_with_promo(void) {
    us_product_t p1, p2;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&p1, "X", "X1", 7000, 100);
    us_product_init(&p2, "Y", "Y2", 5000, 100);
    us_cart_init(&cart);
    us_cart_add(&cart, &p1, 1);
    us_cart_add(&cart, &p2, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "SAVE10", 1, 1000, &price));
    /* subtotal=12000; SAVE10 (12000>=10000): disc=1200; VIP 5% of 10800=540; discount=1740;
       discounted=10260; tax=1026; ship=0(>=5000); total=10260+1026+0=11286 */
    MT_ASSERT_INT_EQ(12000, price.subtotal);
    MT_ASSERT_INT_EQ(1740, price.discount);
    MT_ASSERT_INT_EQ(11286, price.total);
}

/* === Интеграция 5: Storage round-trip через save/load === */

static void test_int_storage_roundtrip(void) {
    us_repository_t r1, r2;
    us_product_t p;
    const char *path = "test_roundtrip.bin";
    us_repository_init(&r1);
    us_product_init(&p, "RT", "RoundTrip", 999, 7);
    us_repository_put(&r1, &p);
    MT_ASSERT_INT_EQ(US_OK, us_repository_save(&r1, path));
    us_repository_init(&r2);
    MT_ASSERT_INT_EQ(US_OK, us_repository_load(&r2, path));
    us_product_t *found = us_repository_find(&r2, "RT");
    MT_ASSERT_TRUE(found != NULL);
    MT_ASSERT_INT_EQ(999, found->price_cents);
    remove(path);
}

/* === Интеграция 6: Auth + Order последовательный сценарий === */

static void test_int_auth_then_order(void) {
    us_auth_t auth;
    us_product_t p;
    us_cart_t cart;
    us_order_t order;
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "shopper", "pass1234", "s@e.com"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "shopper", "pass1234", 5000));
    us_product_init(&p, "B1", "Book", 2500, 20);
    us_cart_init(&cart);
    us_cart_add(&cart, &p, 2);
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 401, "shopper", &cart, NULL, 0, 1000));
    MT_ASSERT_INT_EQ((int)US_ORDER_NEW, (int)order.status);
    MT_ASSERT_INT_EQ(18, p.stock);
}

int main(void) {
    MT_RUN(test_int_order_lifecycle_happy);
    MT_RUN(test_int_order_cancel_restores_stock);
    MT_RUN(test_int_order_create_rollback);
    MT_RUN(test_int_cart_pricing_with_promo);
    MT_RUN(test_int_storage_roundtrip);
    MT_RUN(test_int_auth_then_order);
    return MT_RESULT();
}
