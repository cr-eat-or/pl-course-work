#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static void write_seed(const char *dir, const char *name, const char *content) {
    char path[128];
    FILE *f;
    sprintf(path, "%s/%s", dir, name);
    f = fopen(path, "wb");
    if (f) {
        fwrite(content, 1, strlen(content), f);
        fclose(f);
    }
}

static void write_binary_seed(const char *dir, const char *name,
                              const void *content, size_t size) {
    char path[128];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    f = fopen(path, "wb");
    if (f) {
        fwrite(content, 1, size, f);
        fclose(f);
    }
}

int main(void) {
    const char *dir = "corpus";
    mkdir(dir, 0755);

    write_seed(dir, "001_basic.csv", "AB,Keyboard,1500,10");
    write_seed(dir, "002_zero.csv", "Z,Item,0,0");
    write_seed(dir, "003_empty_name.csv", "A,,100,5");
    write_seed(dir, "004_empty_sku.csv", ",Name,100,5");
    write_seed(dir, "005_negative_price.csv", "N,Neg,-50,3");
    write_seed(dir, "006_negative_stock.csv", "N,NegStock,100,-2");
    write_seed(dir, "007_long_sku.csv", "TOOLONGSKU123456789,Test,100,5");
    write_seed(dir, "008_long_name.csv", "A,This name is intentionally made very long to exceed the buffer limits of the product name field for testing purposes,100,5");
    write_seed(dir, "009_only_commas.csv", ",,,");
    write_seed(dir, "010_no_commas.csv", "noparsinghere");
    write_seed(dir, "011_max_values.csv", "AB,Max,9223372036854775807,2147483647");
    write_seed(dir, "012_min_values.csv", "AB,Min,-9223372036854775808,-2147483648");
    write_seed(dir, "013_special_chars.csv", "A#1,It\"em,100,5");
    write_seed(dir, "014_newline.csv", "AB,Line\nBreak,100,5");
    write_seed(dir, "015_formula.csv", "=SUM(A1),Inject,100,5");
    {
        static const char data[] = "A\0B,C,1,2";
        write_binary_seed(dir, "016_null_bytes.csv", data, sizeof(data) - 1);
    }
    write_seed(dir, "017_extra_fields.csv", "A,B,100,5,extra,junk");
    write_seed(dir, "018_semicolons.csv", "A;B;100;5");
    write_seed(dir, "019_spaces.csv", "  A  ,  B  ,  100  ,  5  ");
    write_seed(dir, "020_tab.csv", "A\tB\t100\t5");

    printf("Generated 20 seed files in %s/\n", dir);
    return 0;
}
