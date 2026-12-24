#ifndef VALIDATION_H
#define VALIDATION_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Parse a strict base-10 signed 32-bit int (rejects ERANGE, overflow, trailing chars). */
bool val_parse_int(const char *str, int *out);

/* Parse a strict base-10 size_t within [min_v, max_v] (rejects negatives, ERANGE, trailing chars). */
bool val_parse_size_range(const char *str, size_t min_v, size_t max_v, size_t *out);

/* Parse a finite float (rejects NaN, Inf, ERANGE, trailing chars; accepts '.' or ','). */
bool val_parse_float(const char *str, float *out);

/* Parse a finite double (rejects NaN, Inf, ERANGE, trailing chars; accepts '.' or ','). */
bool val_parse_double(const char *str, double *out);

/* Parse exactly 1 non-whitespace character (rejects empty or multi-char input). */
bool val_parse_char(const char *str, char *out);

/* Parse a non-empty string with length < out_sz after trimming whitespace (rejects truncation). */
bool val_parse_string(const char *str, char *out, size_t out_sz);

#ifdef __cplusplus
}
#endif

#endif /* VALIDATION_H */
