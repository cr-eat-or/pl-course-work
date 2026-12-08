#include "minitest.h"
#include "suites.h"
#include "unishop/files.h"

#include <limits.h>
#if defined(__linux__)
#include <sys/stat.h>
#endif

static void test_repository_init_clears_count(void) {
    us_repository_t repo = {.count = 1};

    us_repository_init(&repo);

    MT_ASSERT_INT_EQ(0, repo.count);
    MT_ASSERT_TRUE(us_repository_find(&repo, "KB-1") == NULL);
}

static void test_repository_put_copies_product(void) {
    us_repository_t repo;
    us_product_t product;
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-1", "Keyboard", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));
    product.stock = 1;

    us_product_t *stored = us_repository_find(&repo, "KB-1");
    MT_ASSERT_TRUE(stored != NULL);
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_INT_EQ(3, stored->stock);
}

static void test_repository_put_replaces_same_sku(void) {
    us_repository_t repo;
    us_product_t product;
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-1", "Old", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-1", "New", 3000, 4));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));

    us_product_t *stored = us_repository_find(&repo, "KB-1");
    MT_ASSERT_TRUE(stored != NULL);
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_STR_EQ("New", stored->name);
    MT_ASSERT_INT_EQ(3000, stored->price_cents);
    MT_ASSERT_INT_EQ(4, stored->stock);
}

static void test_repository_find_requires_exact_sku(void) {
    us_repository_t repo;
    us_product_t product;
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-10", "Keyboard", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));

    MT_ASSERT_TRUE(us_repository_find(&repo, "KB-1") == NULL);
}

static void test_repository_rejects_missing_arguments(void) {
    us_repository_t repo = {0};
    us_product_t product = {0};

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_put(NULL, &product));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_put(&repo, NULL));
    MT_ASSERT_TRUE(us_repository_find(&repo, NULL) == NULL);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_save(&repo, NULL));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_repository_load(&repo, NULL));
    MT_ASSERT_INT_EQ(0, repo.count);
}

static void test_file_operations_reject_missing_arguments(void) {
    const us_repository_t repo = {0};
    us_product_t product;
    const uint8_t line[] = "KB-1,Keyboard,2500,3";

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(NULL, ".", "test.csv"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(&repo, NULL, "test.csv"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_export_csv(&repo, ".", NULL));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_backup_file(NULL, "test.bak"));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_backup_file("test.csv", NULL));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_parse_product_line(NULL, 0, &product));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_parse_product_line(line, sizeof(line) - 1, NULL));
}

static void test_repository_search_table(void) {
    static const struct {
        const char *query;
        size_t count;
        const char *first_sku;
    } rows[] = {
        {"Wireless", 2, "KB-1"},
        {"Mouse", 1, "MS-1"},
        {"Monitor", 0, NULL},
    };
    us_repository_t repo;
    us_product_t product;
    us_product_t results[2];
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-1", "Wireless Keyboard", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "MS-1", "Wireless Mouse", 1500, 5));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));

    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        size_t found = us_repository_search(&repo, rows[i].query, results,
                                             sizeof(results) / sizeof(results[0]));
        MT_ASSERT_INT_EQ(rows[i].count, found);
        if (found != 0) {
            MT_ASSERT_STR_EQ(rows[i].first_sku, results[0].sku);
        }
        if (found == 2) {
            MT_ASSERT_STR_EQ("MS-1", results[1].sku);
        }
    }
}

static void test_parse_product_line_table(void) {
    static const struct {
        const char *line;
        int status;
        int stock;
    } rows[] = {
        {"KB-1,Keyboard,2500,3", US_OK, 3},
        {"KB-1,Keyboard,2500,0", US_OK, 0},
        {"KB-1,Keyboard,2500", US_ERR_FORMAT, 0},
        {"KB-1,Keyboard,price,3", US_ERR_FORMAT, 0},
        {"KB-1,Keyboard,2500,-1", US_ERR_ARGUMENT, 0},
        {"", US_ERR_FORMAT, 0},
    };

    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        us_product_t product;
        int status = us_parse_product_line((const uint8_t *)rows[i].line,
                                           strlen(rows[i].line), &product);
        MT_ASSERT_INT_EQ(rows[i].status, status);
        if (status == US_OK) {
            MT_ASSERT_STR_EQ("KB-1", product.sku);
            MT_ASSERT_STR_EQ("Keyboard", product.name);
            MT_ASSERT_INT_EQ(2500, product.price_cents);
            MT_ASSERT_INT_EQ(rows[i].stock, product.stock);
        }
    }
}

static void test_integration_repository_save_load(void) {
    const char path[] = "unishop-test-repository.bin";
    us_repository_t original = {0};
    us_repository_t loaded = {0};
    us_product_t product = {0};
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "KB-1", "Keyboard", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&original, &product));

    FILE *fixture = fopen(path, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);
    int saved = us_repository_save(&original, path);
    int read_status = us_repository_load(&loaded, path);
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, saved);
    MT_ASSERT_INT_EQ(US_OK, read_status);
    MT_ASSERT_INT_EQ(1, loaded.count);
    us_product_t *stored = us_repository_find(&loaded, "KB-1");
    MT_ASSERT_TRUE(stored != NULL);
    MT_ASSERT_STR_EQ("Keyboard", stored->name);
    MT_ASSERT_INT_EQ(2500, stored->price_cents);
    MT_ASSERT_INT_EQ(3, stored->stock);
}

static void test_repository_save_writes_only_active_fields(void) {
    const char path[] = "unishop-test-snapshot-format.bin";
    const unsigned char expected[] = {
        'U', 'S', 'H', 'P', 1, 1, 2, 4,
        'K', '1', 'K', 'e', 'y', 's',
        0xc4, 0x09, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0
    };
    unsigned char actual[sizeof(expected) + 1];
    us_repository_t repo;
    us_product_t product;
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "K1", "Keys", 2500, 3));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));

    FILE *fixture = fopen(path, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);
    int saved = us_repository_save(&repo, path);
    FILE *snapshot = fopen(path, "rb");
    size_t read = 0;
    if (snapshot) {
        read = fread(actual, 1, sizeof(actual), snapshot);
        fclose(snapshot);
    }
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, saved);
    MT_ASSERT_INT_EQ(sizeof(expected), read);
    MT_ASSERT_TRUE(memcmp(expected, actual, sizeof(expected)) == 0);

    const us_repository_t legacy = {
        .products = {{.sku = "USHP", .name = "Legacy", .price_cents = 19, .stock = 2}},
        .count = 1
    };
    fixture = fopen(path, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    size_t written = fwrite(&legacy, 1, sizeof(legacy), fixture);
    int closed = fclose(fixture);
    int loaded = us_repository_load(&repo, path);
    removed = remove(path);
    MT_ASSERT_INT_EQ(sizeof(legacy), written);
    MT_ASSERT_INT_EQ(0, closed);
    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, loaded);
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_STR_EQ("USHP", repo.products[0].sku);
    MT_ASSERT_INT_EQ(19, repo.products[0].price_cents);
}

static void test_integration_import_repository_export(void) {
    const char path[] = "unishop-test-export.csv";
    const uint8_t line[] = {'K', 'B', '-', '1', ',', 'K', 'e', 'y', 'b', 'o', 'a', 'r', 'd',
                            ',', '2', '5', '0', '0', ',', '3'};
    us_repository_t repo = {0};
    us_product_t product;
    char header[64] = {0};
    char row[64] = {0};
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(line, sizeof(line), &product));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));

    FILE *fixture = fopen(path, "wx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);
    int exported = us_export_csv(&repo, ".", path);
    FILE *csv = fopen(path, "r");
    int rows_read = 0;
    int at_end = 0;
    if (csv != NULL) {
        rows_read += fgets(header, sizeof(header), csv) != NULL;
        rows_read += fgets(row, sizeof(row), csv) != NULL;
        at_end = fgetc(csv) == EOF && feof(csv);
        fclose(csv);
    }
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, exported);
    MT_ASSERT_INT_EQ(2, rows_read);
    MT_ASSERT_STR_EQ("sku,name,price_cents,stock\n", header);
    MT_ASSERT_STR_EQ("KB-1,Keyboard,2500,3\n", row);
    MT_ASSERT_TRUE(at_end);
}

static void test_repository_search_respects_result_capacity(void) {
    us_repository_t repo;
    const us_product_t first = {.sku = "A", .name = "Keyboard"};
    const us_product_t second = {.sku = "B", .name = "Keyboard"};
    us_product_t results[1] = {{.sku = "KEEP"}};

    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &first));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &second));
    MT_ASSERT_INT_EQ(1, us_repository_search(&repo, "Keyboard", results, 1));
    MT_ASSERT_STR_EQ("A", results[0].sku);
    MT_ASSERT_INT_EQ(0, us_repository_search(&repo, "Keyboard", results, 0));
    MT_ASSERT_STR_EQ("A", results[0].sku);
}

static void test_repository_search_preserves_result_on_no_match(void) {
    const us_repository_t repo = {
        .products = {{.sku = "KB-1", .name = "Keyboard"}}, .count = 1
    };
    us_product_t result = {.sku = "KEEP", .stock = 13};

    MT_ASSERT_INT_EQ(0, us_repository_search(&repo, "Mouse", &result, 1));
    MT_ASSERT_STR_EQ("KEEP", result.sku);
    MT_ASSERT_INT_EQ(13, result.stock);
}

static void test_repository_replaces_existing_product_at_capacity(void) {
    us_repository_t repo = {0};
    for (size_t i = 0; i < US_PRODUCTS_MAX; ++i) {
        us_product_t product = {.stock = 1};
        snprintf(product.sku, sizeof(product.sku), "P-%u", (unsigned)i);
        MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));
    }
    us_product_t replacement = {.stock = 5};
    snprintf(replacement.sku, sizeof(replacement.sku), "P-%u", (unsigned)(US_PRODUCTS_MAX - 1));

    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &replacement));
    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, repo.count);
    MT_ASSERT_INT_EQ(5, repo.products[US_PRODUCTS_MAX - 1].stock);
    MT_ASSERT_INT_EQ(1, repo.products[0].stock);
}

static void test_repository_rejects_new_product_at_capacity(void) {
    us_repository_t repo = {.count = US_PRODUCTS_MAX};
    const us_product_t extra = {.sku = "NEW"};
    repo.products[US_PRODUCTS_MAX - 1].stock = 3;

    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_repository_put(&repo, &extra));
    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, repo.count);
    MT_ASSERT_INT_EQ(3, repo.products[US_PRODUCTS_MAX - 1].stock);
}

static void test_repository_save_rejects_empty_path(void) {
    const us_repository_t repo = {0};

    MT_ASSERT_INT_EQ(US_ERR_IO, us_repository_save(&repo, ""));
}

static void test_repository_load_preserves_data_on_open_failure(void) {
    us_repository_t repo = {.products = {{.sku = "KB-1", .stock = 3}}, .count = 1};

    MT_ASSERT_INT_EQ(US_ERR_IO, us_repository_load(&repo, ""));
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_STR_EQ("KB-1", repo.products[0].sku);
    MT_ASSERT_INT_EQ(3, repo.products[0].stock);
}

static void test_repository_load_preserves_data_on_invalid_file(void) {
    const char path[] = "unishop-test-invalid-repository.bin";
    const unsigned char unknown_version[] = {'U', 'S', 'H', 'P', 2, 0};
    const unsigned char truncated_record[] = {'U', 'S', 'H', 'P', 1, 1, 2, 3, 'A'};
    const unsigned char trailing_data[] = {'U', 'S', 'H', 'P', 1, 0, 'X'};
    us_repository_t repo = {.products = {{.sku = "KEEP", .stock = 3}}, .count = 1};
    const us_repository_t oversized = {.count = US_PRODUCTS_MAX + 1};
    us_repository_t unterminated = {.count = 1};
    memset(unterminated.products[0].name, 'X', sizeof(unterminated.products[0].name));
    const struct { const void *data; size_t length; } cases[] = {
        {"short", sizeof("short") - 1},
        {&oversized, sizeof(oversized)},
        {&unterminated, sizeof(unterminated)},
        {unknown_version, sizeof(unknown_version)},
        {truncated_record, sizeof(truncated_record)},
        {trailing_data, sizeof(trailing_data)},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        FILE *fixture = fopen(path, "wbx");
        MT_ASSERT_TRUE(fixture != NULL);
        size_t written = fwrite(cases[i].data, 1, cases[i].length, fixture);
        int closed = fclose(fixture);
        int status = us_repository_load(&repo, path);
        int removed = remove(path);
        MT_ASSERT_INT_EQ(cases[i].length, written);
        MT_ASSERT_INT_EQ(0, closed);
        MT_ASSERT_INT_EQ(0, removed);
        MT_ASSERT_INT_EQ(US_ERR_FORMAT, status);
        MT_ASSERT_INT_EQ(1, repo.count);
        MT_ASSERT_STR_EQ("KEEP", repo.products[0].sku);
        MT_ASSERT_INT_EQ(3, repo.products[0].stock);
    }
}

static void test_repository_snapshot_roundtrip_at_capacity(void) {
    const char path[] = "unishop-test-snapshot-capacity.bin";
    us_repository_t original = {.count = US_PRODUCTS_MAX};
    us_repository_t loaded = {0};

    for (size_t i = 0; i < original.count; ++i) {
        us_product_t *product = &original.products[i];
        snprintf(product->sku, sizeof(product->sku), "P-%u", (unsigned)i);
        memset(product->name, 'A' + (int)(i % 26), sizeof(product->name) - 1);
        product->price_cents = INT64_MAX - (int64_t)i;
        product->stock = INT_MAX - (int)i;
    }

    FILE *fixture = fopen(path, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);
    int saved = us_repository_save(&original, path);
    int status = us_repository_load(&loaded, path);
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, saved);
    MT_ASSERT_INT_EQ(US_OK, status);
    MT_ASSERT_INT_EQ(original.count, loaded.count);
    for (size_t i = 0; i < original.count; ++i) {
        MT_ASSERT_STR_EQ(original.products[i].sku, loaded.products[i].sku);
        MT_ASSERT_STR_EQ(original.products[i].name, loaded.products[i].name);
        MT_ASSERT_INT_EQ(original.products[i].price_cents, loaded.products[i].price_cents);
        MT_ASSERT_INT_EQ(original.products[i].stock, loaded.products[i].stock);
    }
}

static void test_repository_load_rejects_invalid_snapshot_fields(void) {
    const char path[] = "unishop-test-snapshot-fields.bin";
    const unsigned char valid[] = {'U', 'S', 'H', 'P', 1, 1, 1, 1, 'A', 'B',
                                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const struct { size_t length; size_t offset; unsigned char value; } cases[] = {
        {5, 5, 0},                         /* Missing count. */
        {6, 5, US_PRODUCTS_MAX + 1},       /* Excess count. */
        {6, 6, 0},                         /* Missing SKU length. */
        {7, 7, 0},                         /* Missing name length. */
        {8, 6, US_SKU_MAX},                /* SKU too long. */
        {8, 7, US_NAME_MAX},               /* Name too long. */
        {9, 8, 'A'},                       /* Missing name bytes. */
        {sizeof(valid) - 1, 8, 'A'},       /* Truncated numeric fields. */
        {sizeof(valid), 8, 0},             /* Embedded NUL in SKU. */
        {sizeof(valid), 9, 0},             /* Embedded NUL in name. */
        {sizeof(valid), 17, 0x80},         /* Price exceeds INT64_MAX. */
        {sizeof(valid), 21, 0x80},         /* Stock exceeds INT32_MAX. */
        {sizeof(valid), 5, 2},             /* First record valid, second missing. */
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        unsigned char snapshot[sizeof(valid)];
        us_repository_t repo = {.products = {{.sku = "KEEP", .stock = 3}}, .count = 1};
        memcpy(snapshot, valid, sizeof(snapshot));
        snapshot[cases[i].offset] = cases[i].value;
        FILE *fixture = fopen(path, "wbx");
        MT_ASSERT_TRUE(fixture != NULL);
        size_t written = fwrite(snapshot, 1, cases[i].length, fixture);
        int closed = fclose(fixture);
        int status = us_repository_load(&repo, path);
        int removed = remove(path);

        MT_ASSERT_INT_EQ(cases[i].length, written);
        MT_ASSERT_INT_EQ(0, closed);
        MT_ASSERT_INT_EQ(0, removed);
        MT_ASSERT_INT_EQ(US_ERR_FORMAT, status);
        MT_ASSERT_INT_EQ(1, repo.count);
        MT_ASSERT_STR_EQ("KEEP", repo.products[0].sku);
        MT_ASSERT_INT_EQ(3, repo.products[0].stock);
    }
}

static void test_export_csv_rejects_regular_file_as_directory(void) {
    const char path[] = "unishop-test-export-parent";
    const us_repository_t repo = {0};
    FILE *fixture = fopen(path, "wx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);

    int status = us_export_csv(&repo, path, "products.csv");
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_ERR_IO, status);
}

static void test_export_csv_rejects_path_over_capacity(void) {
    const us_repository_t repo = {0};
    char directory[117];
    memset(directory, 'd', sizeof(directory) - 1);
    directory[sizeof(directory) - 1] = '\0';

    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_export_csv(&repo, directory, "products.csv"));
}

#if defined(__linux__)
static void test_export_csv_reports_buffered_write_failure(void) {
    const us_repository_t repo = {0};
    struct stat device;

    MT_ASSERT_TRUE(stat("/dev/full", &device) == 0 && S_ISCHR(device.st_mode));
    MT_ASSERT_INT_EQ(US_ERR_IO, us_export_csv(&repo, "/dev", "full"));
}
#endif

static void test_backup_file_rejects_unavailable_paths(void) {
    const char source[] = "unishop-test-backup-unavailable.bin";
    MT_ASSERT_INT_EQ(US_ERR_IO, us_backup_file("", source));

    FILE *fixture = fopen(source, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    int closed = fclose(fixture);
    int status = us_backup_file(source, "");
    int removed = remove(source);

    MT_ASSERT_INT_EQ(0, closed);
    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_ERR_IO, status);
}

static void test_backup_file_copies_binary_data_with_long_paths(void) {
    const char source[] = "unishop backup source with spaces abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz.bin";
    const char destination[] = "unishop backup destination with spaces abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz.bin";
    const unsigned char expected[] = {'A', 0, '\n', 255};
    unsigned char actual[sizeof(expected) + 1];

    FILE *fixture = fopen(source, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    size_t written = fwrite(expected, 1, sizeof(expected), fixture);
    int closed = fclose(fixture);
    FILE *target = fopen(destination, "wbx");
    if (!target) {
        remove(source);
    }
    MT_ASSERT_TRUE(target != NULL);
    int target_closed = fclose(target);
    int same_path = us_backup_file(source, source);
    int copied = us_backup_file(source, destination);
    FILE *backup = fopen(destination, "rb");
    size_t read = 0;
    if (backup) {
        read = fread(actual, 1, sizeof(actual), backup);
        fclose(backup);
    }
    int target_removed = remove(destination);
    int removed = remove(source);

    MT_ASSERT_INT_EQ(sizeof(expected), written);
    MT_ASSERT_INT_EQ(0, closed);
    MT_ASSERT_INT_EQ(0, target_closed);
    MT_ASSERT_INT_EQ(0, target_removed);
    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, same_path);
    MT_ASSERT_INT_EQ(US_OK, copied);
    MT_ASSERT_INT_EQ(sizeof(expected), read);
    MT_ASSERT_TRUE(memcmp(expected, actual, sizeof(expected)) == 0);
}

static void test_parse_product_line_respects_explicit_size(void) {
    const uint8_t line[] = "KB-1,Keyboard,2500,37";
    us_product_t product;

    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(line, sizeof(line) - 2, &product));
    MT_ASSERT_INT_EQ(3, product.stock);
}

static void test_parse_product_line_preserves_64_bit_price(void) {
    const uint8_t line[] = "KB-1,Keyboard,5000000000,3";
    us_product_t product;

    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(line, sizeof(line) - 1, &product));
    MT_ASSERT_INT_EQ(INT64_C(5000000000), product.price_cents);
}

static void test_repository_search_arguments_table(void) {
    const us_repository_t repo = {
        .products = {{.sku = "KB-1", .name = "Keyboard"}}, .count = 1
    };
    us_product_t result = {0};
    const struct {
        const us_repository_t *repo;
        const char *query;
        us_product_t *result;
        size_t expected;
    } rows[] = {
        {NULL, "Keyboard", &result, 0},
        {&repo, NULL, &result, 0},
        {&repo, "Keyboard", NULL, 0},
        {&repo, "Keyboard", &result, 1},
    };

    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        size_t found = us_repository_search(rows[i].repo, rows[i].query, rows[i].result, 1);
        MT_ASSERT_INT_EQ(rows[i].expected, found);
    }
    MT_ASSERT_STR_EQ("KB-1", result.sku);
}

static void test_parse_product_line_endings_table(void) {
    static const char *const rows[] = {
        "KB-1,Keyboard,2500,3",
        "KB-1,Keyboard,2500,3\n",
        "KB-1,Keyboard,2500,3\r\n",
    };

    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        us_product_t product;
        MT_ASSERT_INT_EQ(US_OK, us_parse_product_line((const uint8_t *)rows[i],
                                                      strlen(rows[i]), &product));
        MT_ASSERT_STR_EQ("KB-1", product.sku);
        MT_ASSERT_STR_EQ("Keyboard", product.name);
        MT_ASSERT_INT_EQ(2500, product.price_cents);
        MT_ASSERT_INT_EQ(3, product.stock);
    }
}

static void test_integration_import_save_load_search(void) {
    const char path[] = "unishop-test-import-roundtrip.bin";
    const uint8_t keyboard[] = "KB-1,Wireless Keyboard,2500,3";
    const uint8_t mouse[] = "MS-1,Wired Mouse,1500,5";
    us_repository_t original = {0};
    us_repository_t loaded = {0};
    us_product_t product = {0};
    us_product_t results[2];

    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(keyboard, sizeof(keyboard) - 1, &product));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&original, &product));
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line(mouse, sizeof(mouse) - 1, &product));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&original, &product));

    FILE *fixture = fopen(path, "wbx");
    MT_ASSERT_TRUE(fixture != NULL);
    fclose(fixture);
    int saved = us_repository_save(&original, path);
    int loaded_status = us_repository_load(&loaded, path);
    int removed = remove(path);

    MT_ASSERT_INT_EQ(0, removed);
    MT_ASSERT_INT_EQ(US_OK, saved);
    MT_ASSERT_INT_EQ(US_OK, loaded_status);
    MT_ASSERT_INT_EQ(2, loaded.count);
    MT_ASSERT_INT_EQ(1, us_repository_search(&loaded, "Wireless", results, 2));
    MT_ASSERT_STR_EQ("KB-1", results[0].sku);
    MT_ASSERT_INT_EQ(2500, results[0].price_cents);
    MT_ASSERT_INT_EQ(3, results[0].stock);
}

static void test_parse_product_line_invalid_fields_table(void) {
    static const struct {
        const char *line;
        int status;
    } rows[] = {
        {"KB-1,Keyboard,-1,3", US_ERR_ARGUMENT},
        {"KB-1,Keyboard,9223372036854775808,3", US_ERR_RANGE},
        {"KB-1,Keyboard,2500,999999999999999999999", US_ERR_RANGE},
        {"KB-1,Keyboard,2500,3items", US_ERR_FORMAT},
        {"KB-1,Keyboard,2500,3,extra", US_ERR_FORMAT},
        {"KB-1,Keyboard,2500,3\nMS-1,Mouse,1500,5", US_ERR_FORMAT},
    };

    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        us_product_t product = {.sku = "KEEP", .price_cents = 17, .stock = 13};
        const uint8_t *line = (const uint8_t *)rows[i].line;
        MT_ASSERT_INT_EQ(rows[i].status, us_parse_product_line(line, strlen(rows[i].line), &product));
        MT_ASSERT_STR_EQ("KEEP", product.sku);
        MT_ASSERT_INT_EQ(17, product.price_cents);
        MT_ASSERT_INT_EQ(13, product.stock);
    }
}

static void test_parse_product_line_accepts_maximum_fields(void) {
    char sku[US_SKU_MAX];
    char name[US_NAME_MAX];
    char line[256];
    us_product_t product;
    memset(sku, 'A', sizeof(sku) - 1);
    memset(name, 'B', sizeof(name) - 1);
    sku[sizeof(sku) - 1] = '\0';
    name[sizeof(name) - 1] = '\0';

    int length = snprintf(line, sizeof(line), "%s,%s,%lld,%d\r\n",
                          sku, name, (long long)INT64_MAX, INT_MAX);
    MT_ASSERT_TRUE(length > 0 && (size_t)length < sizeof(line));
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line((const uint8_t *)line,
                                                 (size_t)length, &product));
    MT_ASSERT_STR_EQ(sku, product.sku);
    MT_ASSERT_STR_EQ(name, product.name);
    MT_ASSERT_INT_EQ(INT64_MAX, product.price_cents);
    MT_ASSERT_INT_EQ(INT_MAX, product.stock);
}

static void test_parse_product_line_rejects_invalid_bytes(void) {
    const uint8_t embedded_nul[] = "A,Name,42,3\0tail";
    const uint8_t embedded_cr[] = "A,Na\rme,42,3";
    const uint8_t empty_name[] = "A,,42,3";
    uint8_t oversized[256];
    us_product_t product = {.sku = "KEEP", .stock = 13};
    memset(oversized, 'X', sizeof(oversized));

    MT_ASSERT_INT_EQ(US_ERR_FORMAT, us_parse_product_line(embedded_nul, sizeof(embedded_nul) - 1, &product));
    MT_ASSERT_INT_EQ(US_ERR_FORMAT, us_parse_product_line(embedded_cr, sizeof(embedded_cr) - 1, &product));
    MT_ASSERT_INT_EQ(US_ERR_FORMAT, us_parse_product_line(empty_name, sizeof(empty_name) - 1, &product));
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_parse_product_line(oversized, sizeof(oversized), &product));
    MT_ASSERT_STR_EQ("KEEP", product.sku);
    MT_ASSERT_INT_EQ(13, product.stock);
}

void run_storage_files_tests(void) {
    MT_RUN(test_repository_init_clears_count);
    MT_RUN(test_repository_put_copies_product);
    MT_RUN(test_repository_put_replaces_same_sku);
    MT_RUN(test_repository_find_requires_exact_sku);
    MT_RUN(test_repository_rejects_missing_arguments);
    MT_RUN(test_file_operations_reject_missing_arguments);
    MT_RUN(test_repository_search_table);
    MT_RUN(test_parse_product_line_table);
    MT_RUN(test_integration_repository_save_load);
    MT_RUN(test_repository_save_writes_only_active_fields);
    MT_RUN(test_integration_import_repository_export);
    MT_RUN(test_repository_search_preserves_result_on_no_match);
    MT_RUN(test_repository_search_respects_result_capacity);
    MT_RUN(test_repository_replaces_existing_product_at_capacity);
    MT_RUN(test_repository_rejects_new_product_at_capacity);
    MT_RUN(test_repository_save_rejects_empty_path);
    MT_RUN(test_repository_load_preserves_data_on_open_failure);
    MT_RUN(test_repository_load_preserves_data_on_invalid_file);
    MT_RUN(test_repository_snapshot_roundtrip_at_capacity);
    MT_RUN(test_repository_load_rejects_invalid_snapshot_fields);
    MT_RUN(test_export_csv_rejects_regular_file_as_directory);
    MT_RUN(test_export_csv_rejects_path_over_capacity);
#if defined(__linux__)
    MT_RUN(test_export_csv_reports_buffered_write_failure);
#endif
    MT_RUN(test_backup_file_copies_binary_data_with_long_paths);
    MT_RUN(test_backup_file_rejects_unavailable_paths);
    MT_RUN(test_parse_product_line_respects_explicit_size);
    MT_RUN(test_parse_product_line_preserves_64_bit_price);
    MT_RUN(test_repository_search_arguments_table);
    MT_RUN(test_parse_product_line_endings_table);
    MT_RUN(test_integration_import_save_load_search);
    MT_RUN(test_parse_product_line_invalid_fields_table);
    MT_RUN(test_parse_product_line_accepts_maximum_fields);
    MT_RUN(test_parse_product_line_rejects_invalid_bytes);
}
