#include "unishop/files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int us_export_csv(const us_repository_t *repo, const char *directory, const char *filename) {
    char path[256];
    FILE *file;
    size_t i;
    int len;
    if (!repo || !directory || !filename) {
        return US_ERR_ARGUMENT;
    }
    if (strstr(directory, "..") || strstr(filename, "..")
        || directory[0] == '/' || filename[0] == '/') {
        return US_ERR_ARGUMENT;
    }
    len = snprintf(path, sizeof(path), "%s/%s", directory, filename);
    if (len < 0 || (size_t)len >= sizeof(path)) {
        return US_ERR_ARGUMENT;
    }
    file = fopen(path, "w");
    if (!file) {
        return US_ERR_IO;
    }
    fputs("sku,name,price_cents,stock\n", file);
    for (i = 0; i < repo->count; ++i) {
        fprintf(file, "%s,%s,%lld,%d\n", repo->products[i].sku,
                repo->products[i].name, (long long)repo->products[i].price_cents,
                repo->products[i].stock);
    }
    fclose(file);
    return US_OK;
}

int us_backup_file(const char *source, const char *destination) {
    char buf_src[4096];
    char buf_dst[4096];
    FILE *in, *out;
    size_t n;
    if (!source || !destination) {
        return US_ERR_ARGUMENT;
    }
    if (strlen(source) >= sizeof(buf_src) || strlen(destination) >= sizeof(buf_dst)) {
        return US_ERR_ARGUMENT;
    }
    in = fopen(source, "rb");
    if (!in) {
        return US_ERR_IO;
    }
    out = fopen(destination, "wb");
    if (!out) {
        fclose(in);
        return US_ERR_IO;
    }
    while ((n = fread(buf_src, 1, sizeof(buf_src), in)) > 0) {
        if (fwrite(buf_src, 1, n, out) != n) {
            fclose(in);
            fclose(out);
            return US_ERR_IO;
        }
    }
    fclose(in);
    fclose(out);
    return US_OK;
}

int us_parse_product_line(const uint8_t *data, size_t size, us_product_t *product) {
    char buffer[96];
    char sku[US_SKU_MAX];
    char name[US_NAME_MAX];
    long long price;
    int stock;
    if (!data || !product) {
        return US_ERR_ARGUMENT;
    }
    if (size >= sizeof(buffer)) {
        return US_ERR_ARGUMENT;
    }
    memcpy(buffer, data, size);
    buffer[size] = '\0';
    if (sscanf(buffer, "%15[^,],%63[^,],%lld,%d", sku, name, &price, &stock) != 4) {
        return US_ERR_FORMAT;
    }
    return us_product_init(product, sku, name, price, stock);
}
