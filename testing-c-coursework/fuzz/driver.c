/* Standalone deterministic fuzz driver for the libFuzzer-style target
 * (LLVMFuzzerTestOneInput from fuzz_import.c). Used when clang compiler-rt
 * with -fsanitize=fuzzer is unavailable. Each input runs in a forked child so
 * sanitizer aborts are recorded instead of killing the campaign.
 *
 * usage: fuzz_driver <crash-output-dir> <seed> <iterations>
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *templates[] = {
    "SKU1,Widget,250,7",
    "A-2, Testing in C ,4999,10",
    "X,=SUM(1+2),0,0",
    "sku,na,me,further,data,extra",
    "",
    "1,2,3,4"
};

static char out_dir[512];
static int crash_count;

static void record(const uint8_t *data, size_t size) {
    char path[640];
    FILE *f;
    size_t i;
    crash_count++;
    snprintf(path, sizeof(path), "%s/crash-%03d.log", out_dir, crash_count);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "size=%zu\nhex=", size);
        for (i = 0; i < size; ++i) {
            fprintf(f, "%02x", data[i]);
        }
        fprintf(f, "\n");
        fclose(f);
    }
    printf("[crash] #%d size=%zu saved to %s\n", crash_count, size, path);
    fflush(stdout);
}

static void run_one(const uint8_t *data, size_t size) {
    pid_t pid;
    int status = 0;
    fflush(NULL);
    pid = fork();
    if (pid < 0) {
        perror("fork");
        exit(2);
    }
    if (pid == 0) {
        LLVMFuzzerTestOneInput(data, size);
        _exit(0);
    }
    waitpid(pid, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        record(data, size);
    }
}

int main(int argc, char **argv) {
    static const char alphabet[] =
        "0123456789ABCDEFabcxyz,-+@= \t\n\r:;\"'\\";
    uint8_t buf[257];
    int iters, seed, it;
    if (argc != 4) {
        fprintf(stderr, "usage: %s <out-dir> <seed> <iterations>\n", argv[0]);
        return 2;
    }
    snprintf(out_dir, sizeof(out_dir), "%s", argv[1]);
    seed = atoi(argv[2]);
    iters = atoi(argv[3]);
    srand(seed);
    mkdir(out_dir, 0755);
    printf("fuzz campaign: seed=%d iterations=%d target=us_parse_product_line\n",
           seed, iters);
    for (it = 0; it < iters; ++it) {
        size_t size, len, pos;
        int t, k;
        if ((rand() & 1) == 0) {
            t = rand() % (int)(sizeof(templates) / sizeof(templates[0]));
            len = strlen(templates[t]);
            memcpy(buf, templates[t], len);
            if (len && (rand() & 3) == 0) {
                size = (size_t)(rand() % (int)len); /* truncation */
            } else {
                size = len;
            }
            for (k = 0; k < rand() % 4; ++k) {
                if (size == 0) break;
                pos = (size_t)(rand() % (int)size);
                buf[pos] = (uint8_t)alphabet[rand() % (int)sizeof(alphabet)];
            }
        } else {
            size = (size_t)(rand() % 201); /* 0..200 bytes, > 96 buffer edge */
            for (pos = 0; pos < size; ++pos) {
                buf[pos] = (uint8_t)alphabet[rand() % (int)sizeof(alphabet)];
            }
        }
        run_one(buf, size);
    }
    printf("done: %d iterations, %d crashing inputs\n", iters, crash_count);
    return crash_count != 0;
}
