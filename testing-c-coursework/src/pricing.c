#include "unishop/pricing.h"

#include <string.h>

static int64_t round_div(int64_t a, int64_t b) {
    return (a + b / 2) / b; /* half-up rounding, a >= 0, b > 0 */
}

int us_calculate_total(const us_cart_t *cart, const char *coupon, int vip,
                       int tax_basis_points, us_price_t *out) {
    int64_t discounted, promo, vip_discount;
    if (!cart || !out || tax_basis_points < 0 || tax_basis_points > 10000) {
        return US_ERR_ARGUMENT;
    }
    out->subtotal = us_cart_subtotal(cart);
    if (out->subtotal < 0) {
        return US_ERR_RANGE;
    }
    promo = 0;
    if (coupon) {
        if (strcmp(coupon, "SAVE10") == 0 && out->subtotal >= 10000) {
            promo = round_div(out->subtotal, 10);
        } else if (strcmp(coupon, "FIXED5") == 0) {
            promo = out->subtotal < 500 ? out->subtotal : 500;
        }
    }
    discounted = out->subtotal - promo;
    if (vip) {
        vip_discount = round_div(discounted, 20);
        if (promo + vip_discount > out->subtotal) {
            vip_discount = out->subtotal - promo;
        }
        out->discount = promo + vip_discount;
    } else {
        out->discount = promo;
    }
    discounted = out->subtotal - out->discount;
    if (discounted > INT64_MAX / 10000) {
        return US_ERR_RANGE; /* keep tax multiplication inside int64_t */
    }
    out->tax = round_div(discounted * tax_basis_points, 10000);
    out->shipping = discounted >= 5000 ? 0 : 499;
    out->total = discounted + out->tax + out->shipping;
    return US_OK;
}
