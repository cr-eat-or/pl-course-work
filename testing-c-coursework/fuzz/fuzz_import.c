#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "unishop/files.h"

int fuzz_target(const uint8_t *data, size_t size) {
    us_product_t product;
    int rc = us_parse_product_line(data, size, &product);
    if (rc != US_OK) {
        return 0;
    }
    if (product.sku[0] == '\0') {
        return 1;
    }
    if (strlen(product.sku) >= US_SKU_MAX) {
        return 1;
    }
    if (strlen(product.name) >= US_NAME_MAX) {
        return 1;
    }
    if (product.price_cents < 0) {
        return 1;
    }
    if (product.stock < 0) {
        return 1;
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_target(data, size);
    return 0;
}
