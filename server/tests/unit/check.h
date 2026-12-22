/* Mini-banc de test : chaque échec est affiché, et le programme rend 1.
 * L'ancien banc affichait « ALL TESTS PASSED » même après un échec. */
#ifndef BB_CHECK_H
#define BB_CHECK_H

#include <stdio.h>
#include <string.h>

static int checks, failures;

#define CHECK(condition) \
    do { \
        checks++; \
        if (!(condition)) { \
            failures++; \
            printf("  ÉCHEC %s:%d  %s\n", __FILE__, __LINE__, #condition); \
        } \
    } while (0)
#define CHECK_TEXT(actual, expected) CHECK(strcmp((actual), (expected)) == 0)

static inline int report(const char *suite)
{
    printf("%-12s %d vérifications, %d échec(s)\n", suite, checks, failures);
    return failures ? 1 : 0;
}

#endif
