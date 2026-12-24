#include "validation.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char* trim_bounds(const char *str, size_t *out_len) {
    if (!str) {
        if (out_len) *out_len = 0;
        return NULL;
    }
    const char *start = str;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    size_t len = strlen(start);
    while (len > 0 && isspace((unsigned char)start[len - 1])) {
        len--;
    }
    if (out_len) *out_len = len;
    return start;
}

bool val_parse_int(const char *str, int *out) {
    if (!str || !out) return false;
    size_t len = 0;
    const char *start = trim_bounds(str, &len);
    if (!start || len == 0 || len >= 64) return false;

    char buf[64];
    memcpy(buf, start, len);
    buf[len] = '\0';

    errno = 0;
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
        return false;
    }
    *out = (int)v;
    return true;
}

bool val_parse_size_range(const char *str, size_t min_v, size_t max_v, size_t *out) {
    if (!str || !out) return false;
    size_t len = 0;
    const char *start = trim_bounds(str, &len);
    if (!start || len == 0 || len >= 64) return false;
    if (start[0] == '-') return false;

    char buf[64];
    memcpy(buf, start, len);
    buf[len] = '\0';

    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(buf, &end, 10);
    if (end == buf || *end != '\0' || errno == ERANGE) {
        return false;
    }
    if (v < (unsigned long long)min_v || v > (unsigned long long)max_v) {
        return false;
    }
    *out = (size_t)v;
    return true;
}

static bool prepare_float_buf(const char *str, char *buf, size_t buf_sz) {
    size_t len = 0;
    const char *start = trim_bounds(str, &len);
    if (!start || len == 0 || len >= buf_sz) return false;

    for (size_t i = 0; i < len; ++i) {
        buf[i] = (start[i] == ',') ? '.' : start[i];
    }
    buf[len] = '\0';
    return true;
}

bool val_parse_float(const char *str, float *out) {
    if (!str || !out) return false;
    char buf[128];
    if (!prepare_float_buf(str, buf, sizeof(buf))) return false;

    errno = 0;
    char *end = NULL;
    float v = strtof(buf, &end);
    if (end == buf || *end != '\0' || errno == ERANGE || !isfinite(v)) {
        return false;
    }
    *out = v;
    return true;
}

bool val_parse_double(const char *str, double *out) {
    if (!str || !out) return false;
    char buf[128];
    if (!prepare_float_buf(str, buf, sizeof(buf))) return false;

    errno = 0;
    char *end = NULL;
    double v = strtod(buf, &end);
    if (end == buf || *end != '\0' || errno == ERANGE || !isfinite(v)) {
        return false;
    }
    *out = v;
    return true;
}

bool val_parse_char(const char *str, char *out) {
    if (!str || !out) return false;
    size_t len = 0;
    const char *start = trim_bounds(str, &len);
    if (!start || len != 1) return false;
    *out = start[0];
    return true;
}

bool val_parse_string(const char *str, char *out, size_t out_sz) {
    if (!str || !out || out_sz < 2) return false;
    size_t len = 0;
    const char *start = trim_bounds(str, &len);
    if (!start || len == 0 || len >= out_sz) return false;
    memcpy(out, start, len);
    out[len] = '\0';
    return true;
}
