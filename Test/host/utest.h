/**
 * utest.h - tiny unit test helpers (no external dependency).
 */
#ifndef UTEST_H
#define UTEST_H

#include <stdio.h>

static int ut_checks;
static int ut_failures;

#define CHECK(cond) \
    do { \
        ut_checks++; \
        if (!(cond)) { \
            ut_failures++; \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#define CHECK_EQ(actual, expected) \
    do { \
        unsigned long ut_a = (unsigned long)(actual); \
        unsigned long ut_e = (unsigned long)(expected); \
        ut_checks++; \
        if (ut_a != ut_e) { \
            ut_failures++; \
            printf("  FAIL %s:%d: %s == %s (got 0x%lX, expected 0x%lX)\n", \
                   __FILE__, __LINE__, #actual, #expected, ut_a, ut_e); \
        } \
    } while (0)

#define RUN(fn) \
    do { printf("- %s\n", #fn); fn(); } while (0)

#define UT_RESULT() \
    (printf("%d checks, %d failures\n", ut_checks, ut_failures), (ut_failures != 0) ? 1 : 0)

#endif /* UTEST_H */
