#include "unishop/storage.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static const unsigned char snapshot_header[] = {'U', 'S', 'H', 'P', 1};

_Static_assert(US_PRODUCTS_MAX <= UCHAR_MAX &&
               US_SKU_MAX - 1 <= UCHAR_MAX && US_NAME_MAX - 1 <= UCHAR_MAX,
               "snapshot counts and string lengths fit in one byte");
_Static_assert(sizeof(snapshot_header) + 1 +
                   US_PRODUCTS_MAX * (2 + US_SKU_MAX - 1 + US_NAME_MAX - 1 + 12) <
                   sizeof(us_repository_t),
               "versioned snapshots are smaller than legacy dumps");

static void encode_le(unsigned char *bytes, size_t length, uint64_t value) {
    for (size_t i = 0; i < length; ++i) {
        bytes[i] = (unsigned char)(value & 0xff);
        value >>= 8;
    }
}

static uint64_t decode_le(const unsigned char *bytes, size_t length) {
    uint64_t value = 0;
    for (size_t i = length; i > 0; --i) {
        value = (value << 8) | bytes[i - 1];
    }
    return value;
}

void us_repository_init(us_repository_t *repo) {
    if (repo) {
        repo->count = 0;
    }
}

int us_repository_put(us_repository_t *repo, const us_product_t *product) {
    us_product_t *existing;
    if (!repo || !product) {
        return US_ERR_ARGUMENT;
    }
    existing = us_repository_find(repo, product->sku);
    if (existing) {
        *existing = *product;
        return US_OK;
    }
    if (repo->count >= US_PRODUCTS_MAX) {
        return US_ERR_RANGE;
    }
    repo->products[repo->count++] = *product;
    return US_OK;
}

us_product_t *us_repository_find(us_repository_t *repo, const char *sku) {
    size_t i;
    if (!repo || !sku) {
        return NULL;
    }
    for (i = 0; i < repo->count; ++i) {
        if (strcmp(repo->products[i].sku, sku) == 0) {
            return &repo->products[i];
        }
    }
    return NULL;
}

size_t us_repository_search(const us_repository_t *repo, const char *text,
                            us_product_t *results, size_t capacity) {
    size_t i;
    size_t found = 0;
    if (!repo || !text || !results) {
        return 0;
    }
    for (i = 0; i < repo->count && found < capacity; ++i) {
        if (strstr(repo->products[i].name, text)) {
            results[found++] = repo->products[i];
        }
    }
    return found;
}

static int snapshot_product_valid(const us_product_t *product) {
    return memchr(product->sku, '\0', sizeof(product->sku)) &&
           memchr(product->name, '\0', sizeof(product->name)) &&
           product->price_cents >= 0 && product->stock >= 0;
}

int us_repository_save(const us_repository_t *repo, const char *path) {
    if (!repo || !path) {
        return US_ERR_ARGUMENT;
    }
    if (repo->count > US_PRODUCTS_MAX) {
        return US_ERR_FORMAT;
    }
    for (size_t i = 0; i < repo->count; ++i) {
        if (!snapshot_product_valid(&repo->products[i]) ||
            (uintmax_t)repo->products[i].stock > UINT32_MAX) {
            return US_ERR_FORMAT;
        }
    }

    FILE *file = fopen(path, "wb");
    if (!file) {
        return US_ERR_IO;
    }
    int ok = fwrite(snapshot_header, 1, sizeof(snapshot_header), file) == sizeof(snapshot_header) &&
             fputc((int)repo->count, file) != EOF;
    for (size_t i = 0; ok && i < repo->count; ++i) {
        const us_product_t *product = &repo->products[i];
        size_t sku_length = strlen(product->sku);
        size_t name_length = strlen(product->name);
        unsigned char numbers[12];
        encode_le(numbers, 8, (uint64_t)product->price_cents);
        encode_le(numbers + 8, 4, (uint64_t)product->stock);
        ok = fputc((int)sku_length, file) != EOF &&
             fputc((int)name_length, file) != EOF &&
             fwrite(product->sku, 1, sku_length, file) == sku_length &&
             fwrite(product->name, 1, name_length, file) == name_length &&
             fwrite(numbers, 1, sizeof(numbers), file) == sizeof(numbers);
    }
    return fclose(file) == 0 && ok ? US_OK : US_ERR_IO;
}

static int load_snapshot(FILE *file, us_repository_t *loaded) {
    int count = fgetc(file);
    if (count < 0 || count > US_PRODUCTS_MAX) {
        return US_ERR_FORMAT;
    }
    loaded->count = (size_t)count;
    for (size_t i = 0; i < loaded->count; ++i) {
        us_product_t *product = &loaded->products[i];
        int sku_length = fgetc(file);
        int name_length = fgetc(file);
        unsigned char numbers[12];
        if (sku_length < 0 || sku_length >= US_SKU_MAX ||
            name_length < 0 || name_length >= US_NAME_MAX ||
            fread(product->sku, 1, (size_t)sku_length, file) != (size_t)sku_length ||
            fread(product->name, 1, (size_t)name_length, file) != (size_t)name_length ||
            fread(numbers, 1, sizeof(numbers), file) != sizeof(numbers) ||
            memchr(product->sku, '\0', (size_t)sku_length) ||
            memchr(product->name, '\0', (size_t)name_length)) {
            return US_ERR_FORMAT;
        }
        uint64_t price = decode_le(numbers, 8);
        uint64_t stock = decode_le(numbers + 8, 4);
        if (price > INT64_MAX || stock > INT_MAX) {
            return US_ERR_FORMAT;
        }
        product->sku[sku_length] = '\0';
        product->name[name_length] = '\0';
        product->price_cents = (int64_t)price;
        product->stock = (int)stock;
    }
    return US_OK;
}

static int load_legacy_snapshot(FILE *file, us_repository_t *loaded) {
    if (fread(loaded, 1, sizeof(*loaded), file) != sizeof(*loaded) ||
        loaded->count > US_PRODUCTS_MAX) {
        return US_ERR_FORMAT;
    }
    for (size_t i = 0; i < loaded->count; ++i) {
        if (!snapshot_product_valid(&loaded->products[i])) {
            return US_ERR_FORMAT;
        }
    }
    return US_OK;
}

int us_repository_load(us_repository_t *repo, const char *path) {
    FILE *file;
    us_repository_t loaded = {0};
    if (!repo || !path) {
        return US_ERR_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (!file) {
        return US_ERR_IO;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return US_ERR_IO;
    }
    long length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return US_ERR_IO;
    }

    int status;
    if ((uintmax_t)length == sizeof(loaded)) {
        status = load_legacy_snapshot(file, &loaded);
    } else {
        unsigned char header[sizeof(snapshot_header)];
        status = fread(header, 1, sizeof(header), file) == sizeof(header) &&
                 memcmp(header, snapshot_header, sizeof(header)) == 0
                     ? load_snapshot(file, &loaded) : US_ERR_FORMAT;
    }
    if (status == US_OK && fgetc(file) != EOF) {
        status = US_ERR_FORMAT;
    }
    int io_error = ferror(file);
    if (fclose(file) != 0 || io_error) {
        return US_ERR_IO;
    }
    if (status == US_OK) {
        *repo = loaded;
    }
    return status;
}
