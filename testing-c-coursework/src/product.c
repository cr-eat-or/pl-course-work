#include "unishop/product.h"

#include <ctype.h>
#include <string.h>

int us_product_init(us_product_t *product, const char *sku, const char *name,
                    int64_t price_cents, int stock) {
    size_t begin, end, len, i;
    char normalized[US_SKU_MAX];
    if (!product || !sku || !name || price_cents < 0 || stock < 0) {
        return US_ERR_ARGUMENT;
    }
    begin = strspn(sku, " \t\r\n");
    end = strlen(sku);
    while (end > begin && isspace((unsigned char)sku[end - 1])) {
        end--;
    }
    len = end - begin;
    if (len == 0 || len >= US_SKU_MAX || strlen(name) >= US_NAME_MAX) {
        return US_ERR_ARGUMENT;
    }
    for (i = 0; i < len; ++i) {
        normalized[i] = (char)toupper((unsigned char)sku[begin + i]);
    }
    normalized[len] = '\0';
    strcpy(product->sku, normalized);
    strcpy(product->name, name);
    product->price_cents = price_cents;
    product->stock = stock;
    return US_OK;
}

int us_product_reserve(us_product_t *product, int quantity) {
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > product->stock) {
        return US_ERR_STOCK;
    }
    product->stock -= quantity;
    return US_OK;
}

int us_product_release(us_product_t *product, int quantity) {
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }
    product->stock += quantity;
    return US_OK;
}
