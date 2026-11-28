#ifndef COMMON_UTIL_H
#define COMMON_UTIL_H

/* Parse a non-negative decimal integer. Returns 0 on success, -1 on error. */
int parse_nonneg_int(const char *s, int *out);

/* Print "error: <message>" on one line to stderr and exit with status 1. */
void die(const char *fmt, ...);

#endif
