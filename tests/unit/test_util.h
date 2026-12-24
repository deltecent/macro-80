/* Small unit-test helpers. */
#ifndef MACRO80_TEST_UTIL_H
#define MACRO80_TEST_UTIL_H

#include <stdio.h>
#include <string.h>

static int test_failures = 0;
static int test_checks = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        test_checks++;                                                         \
        if (!(cond)) {                                                         \
            test_failures++;                                                   \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
        }                                                                      \
    } while (0)

#define CHECK_INT(got, want)                                                   \
    do {                                                                       \
        long g_ = (long)(got), w_ = (long)(want);                              \
        test_checks++;                                                         \
        if (g_ != w_) {                                                        \
            test_failures++;                                                   \
            fprintf(stderr, "  FAIL %s:%d: %s: got %ld, want %ld\n", __FILE__, \
                    __LINE__, #got, g_, w_);                                   \
        }                                                                      \
    } while (0)

#define CHECK_STR(got, want)                                                   \
    do {                                                                       \
        const char *g_ = (got), *w_ = (want);                                  \
        test_checks++;                                                         \
        if (strcmp(g_, w_) != 0) {                                             \
            test_failures++;                                                   \
            fprintf(stderr, "  FAIL %s:%d: %s: got \"%s\", want \"%s\"\n",     \
                    __FILE__, __LINE__, #got, g_, w_);                         \
        }                                                                      \
    } while (0)

#define TEST_MAIN_RETURN()                                                     \
    do {                                                                       \
        fprintf(stderr, "%d checks, %d failures\n", test_checks,               \
                test_failures);                                                \
        return test_failures != 0;                                             \
    } while (0)

#endif
