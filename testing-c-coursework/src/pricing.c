#include "unishop/pricing.h"

#include <string.h>

static int cart_is_valid(const us_cart_t *cart) {
    size_t i;
    if (cart->count > US_CART_MAX) {
        return 0;
    }
    for (i = 0; i < cart->count; ++i) {
        if (!cart->lines[i].product) {
            return 0;
        }
    }
    return 1;
}

int us_calculate_total(const us_cart_t *cart, const char *coupon, int vip,
                       int tax_basis_points, us_price_t *out) {
    int64_t discounted;
    if (!cart || !out || tax_basis_points < 0 || tax_basis_points > 10000) {
        return US_ERR_ARGUMENT;
    }
    if (!cart_is_valid(cart)) {
        return US_ERR_ARGUMENT;
    }
    out->subtotal = us_cart_subtotal(cart);
    out->discount = 0;
    if (coupon && strcmp(coupon, "SAVE10") == 0 && out->subtotal >= 10000) {
        out->discount += out->subtotal / 10;
    } else if (coupon && strcmp(coupon, "FIXED5") == 0) {
        out->discount += 500;
    }
    if (out->discount > out->subtotal) {
        out->discount = out->subtotal;
    }
    if (vip) {
        out->discount += (out->subtotal - out->discount) / 20;
    }
    discounted = out->subtotal - out->discount;
    out->tax = discounted / 10000 * tax_basis_points +
               discounted % 10000 * tax_basis_points / 10000;
    out->shipping = discounted >= 5000 ? 0 : 499;
    out->total = discounted + out->tax + out->shipping;
    return US_OK;
}