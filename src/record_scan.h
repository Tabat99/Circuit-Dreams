/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Checked numeric and text conversions for LG1 records. */
#ifndef CD_RECORD_SCAN_H
#define CD_RECORD_SCAN_H
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* Scan the small format subset used by LG1 records. Return -1 on a
 * conversion error even after a matching prefix. Callers use %c to detect
 * trailing data, so an out-of-range conversion must never look like EOF. */
static int cd_record_scan(const char *input, const char *format, ...) {
    int count = 0;
    va_list arguments;
    va_start(arguments, format);
    while (*format) {
        if (isspace((unsigned char)*format)) {
            while (isspace((unsigned char)*format)) ++format;
            while (isspace((unsigned char)*input)) ++input;
            continue;
        }
        if (*format != '%') {
            if (*input != *format) break;
            ++input;
            ++format;
            continue;
        }
        ++format;
        bool skip = *format == '*';
        if (skip) ++format;
        size_t width = 0;
        while (isdigit((unsigned char)*format))
            width = width * 10 + (unsigned)(*format++ - '0');
        bool wide = *format == 'l';
        if (wide) ++format;
        char kind = *format++;
        if (kind != 'c')
            while (isspace((unsigned char)*input)) ++input;
        if (!*input) break;
        char *end;
        errno = 0;
        if (kind == 's') {
            size_t length = 0;
            while (input[length] && !isspace((unsigned char)input[length]) &&
                   (!width || length < width))
                ++length;
            if (!skip) {
                if (!width) goto invalid;
                char *out = va_arg(arguments, char *);
                memcpy(out, input, length);
                out[length] = 0;
            }
            input += length;
        } else if (kind == 'c' && !width && !skip && !wide) {
            *va_arg(arguments, char *) = *input++;
        } else if (kind == 'u' && !wide && !skip) {
            if (*input == '-') goto invalid;
            unsigned long value = strtoul(input, &end, 10);
            if (end == input) break;
            if (errno == ERANGE || value > UINT_MAX ||
                (width && (size_t)(end - input) > width)) goto invalid;
            *va_arg(arguments, unsigned *) = (unsigned)value;
            input = end;
        } else if (kind == 'd' && !width && !wide && !skip) {
            long value = strtol(input, &end, 10);
            if (end == input) break;
            if (errno == ERANGE || value < INT_MIN || value > INT_MAX) goto invalid;
            *va_arg(arguments, int *) = (int)value;
            input = end;
        } else if (kind == 'f' && !width && !skip) {
            if (wide) {
                double value = strtod(input, &end);
                if (end == input) break;
                if (errno == ERANGE || !isfinite(value)) goto invalid;
                *va_arg(arguments, double *) = value;
            } else {
                float value = strtof(input, &end);
                if (end == input) break;
                if (errno == ERANGE || !isfinite(value)) goto invalid;
                *va_arg(arguments, float *) = value;
            }
            input = end;
        } else {
            goto invalid;
        }
        if (!skip) ++count;
    }
    va_end(arguments);
    return count;
invalid:
    va_end(arguments);
    return -1;
}
#endif
