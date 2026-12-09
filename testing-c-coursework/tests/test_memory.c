#include "minitest.h"

#include "unishop/files.h"
#include "unishop/storage.h"

#include <string.h>

static void fill(char *buf, size_t n, char c) {
    memset(buf, c, n);
    buf[n - 1] = '\0';
}

/* Переполнение path[128] в us_export_csv */
static void test_san_export_csv_long_path(void) {
    us_repository_t repo;
    char dir[100];
    char fname[80];
    us_repository_init(&repo);
    fill(dir, sizeof(dir), 'd');
    fill(fname, sizeof(fname), 'f');
    int rc = us_export_csv(&repo, dir, fname);
    MT_ASSERT_TRUE(rc != 0);
}

/* Переполнение command[256] в us_backup_file */
static void test_san_backup_long_paths(void) {
    char src[200];
    char dst[200];
    fill(src, sizeof(src), 'a');
    fill(dst, sizeof(dst), 'b');
    int rc = us_backup_file(src, dst);
    MT_ASSERT_TRUE(rc != 0);
}

/* Парсинг строки размером ровно sizeof(buffer) */
static void test_san_parse_exact_buffer(void) {
    uint8_t data[96];
    us_product_t p;
    memset(data, 'A', 96);
    int rc = us_parse_product_line(data, 96, &p);
    MT_ASSERT_TRUE(rc != US_OK);
}

/* Парсинг строки больше buffer */
static void test_san_parse_overflow_buffer(void) {
    uint8_t data[200];
    us_product_t p;
    memset(data, 'B', 200);
    int rc = us_parse_product_line(data, 200, &p);
    MT_ASSERT_TRUE(rc != US_OK);
}

/* Загрузка обрезанного файла */
static void test_san_load_truncated(void) {
    us_repository_t r;
    FILE *f;
    const char *path = "truncated.bin";
    us_repository_init(&r);
    f = fopen(path, "wb");
    if (f) {
        char tiny[4] = "XX";
        fwrite(tiny, 1, 4, f);
        fclose(f);
    }
    int rc = us_repository_load(&r, path);
    MT_ASSERT_TRUE(rc != US_OK);
    remove(path);
}

/* Save/load с валидным magic (если формат исправлен) */
static void test_san_load_no_magic(void) {
    us_repository_t r;
    FILE *f;
    const char *path = "nomagic.bin";
    us_repository_init(&r);
    f = fopen(path, "wb");
    if (f) {
        char garbage[64];
        memset(garbage, 0xFF, 64);
        fwrite(garbage, 1, 64, f);
        fclose(f);
    }
    int rc = us_repository_load(&r, path);
    MT_ASSERT_TRUE(rc != US_OK);
    remove(path);
}

/* Одинаковые данные должны сохраняться одинаково, независимо от старых байтов памяти. */
static void test_save_ignores_unused_memory(void) {
    us_repository_t a, b, loaded;
    us_product_t pa, pb;
    unsigned char bytes_a[sizeof(a)], bytes_b[sizeof(b)];
    FILE *fa, *fb;
    memset(&a, 0xAA, sizeof(a));
    memset(&b, 0xBB, sizeof(b));
    memset(&pa, 0xAA, sizeof(pa));
    memset(&pb, 0xBB, sizeof(pb));
    us_repository_init(&a);
    us_repository_init(&b);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&pa, "SKU", "Product", 123, 4));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&pb, "SKU", "Product", 123, 4));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&a, &pa));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&b, &pb));
    MT_ASSERT_INT_EQ(US_OK, us_repository_save(&a, "save_a.bin"));
    MT_ASSERT_INT_EQ(US_OK, us_repository_save(&b, "save_b.bin"));
    fa = fopen("save_a.bin", "rb");
    fb = fopen("save_b.bin", "rb");
    MT_ASSERT_TRUE(fa != NULL && fb != NULL);
    MT_ASSERT_INT_EQ(sizeof(bytes_a), fread(bytes_a, 1, sizeof(bytes_a), fa));
    MT_ASSERT_INT_EQ(sizeof(bytes_b), fread(bytes_b, 1, sizeof(bytes_b), fb));
    fclose(fa);
    fclose(fb);
    MT_ASSERT_INT_EQ(US_OK, us_repository_load(&loaded, "save_a.bin"));
    remove("save_a.bin");
    remove("save_b.bin");
    MT_ASSERT_TRUE(memcmp(bytes_a, bytes_b, sizeof(bytes_a)) == 0);
    MT_ASSERT_INT_EQ(1, loaded.count);
    MT_ASSERT_STR_EQ("SKU", loaded.products[0].sku);
    MT_ASSERT_STR_EQ("Product", loaded.products[0].name);
    MT_ASSERT_INT_EQ(123, loaded.products[0].price_cents);
    MT_ASSERT_INT_EQ(4, loaded.products[0].stock);
}

int main(void) {
    MT_RUN(test_san_export_csv_long_path);
    MT_RUN(test_san_backup_long_paths);
    MT_RUN(test_san_parse_exact_buffer);
    MT_RUN(test_san_parse_overflow_buffer);
    MT_RUN(test_san_load_truncated);
    MT_RUN(test_san_load_no_magic);
    MT_RUN(test_save_ignores_unused_memory);
    return MT_RESULT();
}
