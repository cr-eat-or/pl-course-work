#include "unishop/files.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int us_export_csv(const us_repository_t *repo, const char *directory, const char *filename) {
    char path[128];
    FILE *file;
    size_t i;
    if (!repo || !directory || !filename) {
        return US_ERR_ARGUMENT;
    }
    int length = snprintf(path, sizeof(path), "%s/%s", directory, filename);
    if (length < 0 || (size_t)length >= sizeof(path)) {
        return US_ERR_RANGE;
    }
    file = fopen(path, "w");
    if (!file) {
        return US_ERR_IO;
    }
    int ok = fputs("sku,name,price_cents,stock\n", file) != EOF;
    for (i = 0; ok && i < repo->count; ++i) {
        ok = fprintf(file, "%s,%s,%lld,%d\n", repo->products[i].sku,
                     repo->products[i].name, (long long)repo->products[i].price_cents,
                     repo->products[i].stock) >= 0;
    }
    return fclose(file) == 0 && ok ? US_OK : US_ERR_IO;
}

static int copy_stream(FILE *input, FILE *output) {
    unsigned char buffer[4096];
    size_t read;

    while ((read = fread(buffer, 1, sizeof(buffer), input)) != 0) {
        if (fwrite(buffer, 1, read, output) != read) {
            return US_ERR_IO;
        }
    }
    return ferror(input) ? US_ERR_IO : US_OK;
}

int us_backup_file(const char *source, const char *destination) {
    if (!source || !destination) {
        return US_ERR_ARGUMENT;
    }
    if (strcmp(source, destination) == 0) {
        return US_ERR_ARGUMENT;
    }

    FILE *input = fopen(source, "rb");
    if (!input) {
        return US_ERR_IO;
    }
    /* Finish reading before opening the destination, which may alias the source. */
    FILE *staged = tmpfile();
    if (!staged) {
        fclose(input);
        return US_ERR_IO;
    }
    int status = copy_stream(input, staged);
    if (fclose(input) != 0 || fseek(staged, 0, SEEK_SET) != 0) {
        status = US_ERR_IO;
    }
    if (status == US_OK) {
        FILE *output = fopen(destination, "wb");
        if (!output) {
            status = US_ERR_IO;
        } else {
            status = copy_stream(staged, output);
            if (fclose(output) != 0) {
                status = US_ERR_IO;
            }
        }
    }
    if (fclose(staged) != 0) {
        status = US_ERR_IO;
    }
    return status;
}

static intmax_t parse_decimal(const char *field, intmax_t maximum, int *status) {
    char *end;
    intmax_t value;

    errno = 0;
    value = strtoimax(field, &end, 10);
    if (end == field || *end != '\0') {
        *status = US_ERR_FORMAT;
    } else if (errno == ERANGE || value > maximum) {
        *status = US_ERR_RANGE;
    } else if (value < 0) {
        *status = US_ERR_ARGUMENT;
    }
    return value;
}

int us_parse_product_line(const uint8_t *data, size_t size, us_product_t *product) {
    enum { DECIMAL_FIELD_SIZE = 21 };
    char line[US_SKU_MAX + US_NAME_MAX + 2 * DECIMAL_FIELD_SIZE + 3];
    char *fields[4] = {line};
    int status = US_OK;
    intmax_t price;
    intmax_t stock;

    if (!data || !product) {
        return US_ERR_ARGUMENT;
    }
    if (size >= sizeof(line)) {
        return US_ERR_RANGE;
    }
    if (memchr(data, '\0', size)) {
        return US_ERR_FORMAT;
    }
    if (size > 0 && data[size - 1] == '\n') {
        --size;
        if (size > 0 && data[size - 1] == '\r') {
            --size;
        }
    }
    if (memchr(data, '\r', size) || memchr(data, '\n', size)) {
        return US_ERR_FORMAT;
    }
    memcpy(line, data, size);
    line[size] = '\0';

    for (size_t i = 1; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        char *separator = strchr(fields[i - 1], ',');
        if (!separator || separator == fields[i - 1]) {
            return US_ERR_FORMAT;
        }
        *separator = '\0';
        fields[i] = separator + 1;
    }
    if (strlen(fields[0]) >= US_SKU_MAX || strlen(fields[1]) >= US_NAME_MAX) {
        return US_ERR_RANGE;
    }

    price = parse_decimal(fields[2], INT64_MAX, &status);
    if (status != US_OK) {
        return status;
    }
    stock = parse_decimal(fields[3], INT_MAX, &status);
    if (status != US_OK) {
        return status;
    }
    return us_product_init(product, fields[0], fields[1], (int64_t)price, (int)stock);
}
