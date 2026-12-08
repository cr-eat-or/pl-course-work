#include "unishop/product.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

int us_product_init(us_product_t *product, const char *sku, const char *name,
                    int64_t price_cents, int stock) {
    size_t sku_len;
    size_t i;
    if (!product || !sku || !name || stock < 0 || price_cents < 0) {
        return US_ERR_ARGUMENT;
    }
    while (*sku && isspace((unsigned char)*sku)) {
        ++sku;
    }
    sku_len = strlen(sku);
    while (sku_len > 0 && isspace((unsigned char)sku[sku_len - 1])) {
        --sku_len;
    }
    if (sku_len == 0) {
        return US_ERR_ARGUMENT;
    }
    if (sku_len >= US_SKU_MAX || strlen(name) >= US_NAME_MAX) {
        return US_ERR_RANGE;
    }
    for (i = 0; i < sku_len; ++i) {
        product->sku[i] = (char)toupper((unsigned char)sku[i]);
    }
    product->sku[sku_len] = '\0';
    strcpy(product->name, name);
    product->price_cents = price_cents;
    product->stock = stock;
    return US_OK;
}

int us_product_reserve(us_product_t *product, int quantity) {
    if (!product || quantity <= 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > product->stock) {
        return US_ERR_STOCK;
    }
    product->stock -= quantity;
    return US_OK;
}

int us_product_release(us_product_t *product, int quantity) {
    if (!product || quantity <= 0) {
        return US_ERR_ARGUMENT;
    }
    if (product->stock > INT_MAX - quantity) {
        return US_ERR_RANGE;
    }
    product->stock += quantity;
    return US_OK;
}