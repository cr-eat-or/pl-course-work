#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define MAX_INPUT 256
#define CORPUS_DIR "corpus"
#define CRASH_DIR "crashes"

extern int fuzz_target(const uint8_t *data, size_t size);

static uint8_t *corpus_entries[64];
static size_t corpus_sizes[64];
static int corpus_count = 0;

static void load_corpus(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *ent;
    if (!d) {
        printf("NOTE: corpus dir '%s' not found, generating fresh\n", dir);
        return;
    }
    while ((ent = readdir(d)) != NULL && corpus_count < 64) {
        char path[256];
        FILE *f;
        long sz;
        uint8_t *buf;
        size_t n;
        if (ent->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", dir, ent->d_name);
        f = fopen(path, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || sz > MAX_INPUT) { fclose(f); continue; }
        buf = (uint8_t *)malloc((size_t)sz);
        n = fread(buf, 1, (size_t)sz, f);
        fclose(f);
        if (n == (size_t)sz) {
            corpus_entries[corpus_count] = buf;
            corpus_sizes[corpus_count] = (size_t)sz;
            corpus_count++;
        } else {
            free(buf);
        }
    }
    closedir(d);
    printf("Loaded %d corpus entries from %s/\n", corpus_count, dir);
}

static void save_crash(const uint8_t *data, size_t size, int reason) {
    char path[64];
    FILE *f;
    mkdir(CRASH_DIR, 0755);
    sprintf(path, CRASH_DIR "/crash_%zu_%d.bin", size, reason);
    f = fopen(path, "wb");
    if (f) {
        fwrite(data, 1, size, f);
        fclose(f);
        printf("[CRASH] saved %s (size=%zu, reason=%d)\n", path, size, reason);
    }
}

static size_t gen_from_corpus(uint8_t *buf, unsigned *seed) {
    int idx;
    size_t i;
    if (corpus_count == 0) {
        buf[0] = 'X';
        return 1;
    }
    *seed = *seed * 1103515245u + 12345u;
    idx = (int)(*seed % (unsigned)corpus_count);
    memcpy(buf, corpus_entries[idx], corpus_sizes[idx]);
    *seed = *seed * 1103515245u + 12345u;
    if (*seed % 4 != 0) {
        size_t pos = *seed % corpus_sizes[idx];
        *seed = *seed * 1103515245u + 12345u;
        buf[pos] = (uint8_t)((*seed >> 16) & 0xFF);
    }
    return corpus_sizes[idx];
}

static size_t gen_structured(uint8_t *buf, unsigned *seed) {
    static const char *skus[] = {"AB", "SKU1", "X", "", "TOOLONGSKU123456789", "A"};
    static const char *names[] = {"Item", "Product Name", "", "A very long name that goes on"};
    static const char *seps[] = {",", ",", ";;", ",", ","};
    int idx = (int)(*seed % 6);
    int nidx = (int)(*seed % 4);
    int sidx = (int)(*seed % 5);
    int price = (int)(*seed % 100000) - 5000;
    int stock = (int)(*seed % 1000) - 100;
    return (size_t)sprintf((char *)buf, "%s%s%s%s%d%s%d",
                           skus[idx], seps[sidx], names[nidx], seps[sidx],
                           price, seps[sidx], stock);
}

static size_t gen_random(uint8_t *buf, unsigned *seed) {
    size_t len;
    size_t i;
    *seed = *seed * 1103515245u + 12345u;
    len = 1 + (*seed % MAX_INPUT);
    for (i = 0; i < len; ++i) {
        *seed = *seed * 1103515245u + 12345u;
        buf[i] = (uint8_t)((*seed >> 16) & 0xFF);
    }
    return len;
}

int main(int argc, char **argv) {
    unsigned long iterations = 0;
    unsigned long max_iters = 1000000;
    time_t start, now;
    unsigned seed;
    uint8_t buf[MAX_INPUT + 1];
    size_t len;
    pid_t pid;
    int status;
    unsigned long crashes = 0;
    unsigned long timeout_s = 900;
    int strategy;

    if (argc > 1) max_iters = strtoul(argv[1], NULL, 10);
    if (argc > 2) timeout_s = (unsigned long)strtoul(argv[2], NULL, 10);

    load_corpus(CORPUS_DIR);

    seed = (unsigned)time(NULL) ^ (unsigned)getpid();
    start = time(NULL);

    printf("Fuzz driver: pid=%d, seed=%u, max_iters=%lu, timeout=%lus\n",
           getpid(), seed, max_iters, timeout_s);
    fflush(stdout);

    while (iterations < max_iters) {
        now = time(NULL);
        if ((unsigned long)(now - start) >= timeout_s) {
            printf("TIMEOUT reached at iteration %lu\n", iterations);
            break;
        }
        seed ^= (unsigned)(iterations * 2654435761u);
        strategy = (int)(seed % 4);
        if (strategy == 0) {
            len = gen_structured(buf, &seed);
        } else if (strategy == 1) {
            len = gen_random(buf, &seed);
        } else {
            len = gen_from_corpus(buf, &seed);
        }
        seed = seed * 1103515245u + 12345u;

        pid = fork();
        if (pid == 0) {
            alarm(2);
            if (fuzz_target(buf, len) != 0) {
                _exit(42);
            }
            _exit(0);
        } else if (pid > 0) {
            waitpid(pid, &status, 0);
            if (WIFSIGNALED(status)) {
                save_crash(buf, len, WTERMSIG(status));
                crashes++;
            } else if (WIFEXITED(status) && WEXITSTATUS(status) == 42) {
                save_crash(buf, len, 100);
                crashes++;
            }
        }
        iterations++;
        if (iterations % 100000 == 0) {
            printf("Progress: %lu iters, %lu crashes, %lds elapsed\n",
                   iterations, crashes, (long)(time(NULL) - start));
            fflush(stdout);
        }
    }

    printf("DONE: iterations=%lu, crashes=%lu, time=%lds\n",
           iterations, crashes, (long)(time(NULL) - start));
    return crashes > 0 ? 1 : 0;
}
