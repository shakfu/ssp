#pragma once

// CHECK and NEAR for the plain C++ tests: a failure prints its file and line and counts in `failures`;
// main() returns non-zero when any did.

#include <cmath>
#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

// NaN fails
#define NEAR(a, b, tol)                                                                                 \
    do {                                                                                                \
        double a_ = double(a), b_ = double(b);                                                          \
        if (!(std::fabs(a_ - b_) <= (tol))) {                                                           \
            std::fprintf(stderr, "%s:%d: NEAR(%s, %s): %g vs %g\n", __FILE__, __LINE__, #a, #b, a_, b_); \
            failures++;                                                                                 \
        }                                                                                               \
    } while (0)
