// Small string helpers shared by the UI. (From KaiRadio.)
#pragma once

#include <stdbool.h>
#include <stddef.h>

// Case-insensitive ASCII comparison, for sorting names.
int utilCompareNames(const char *a, const char *b);
// Reads one UTF-8 code point and advances *s. Bad bytes read as '?'.
// Never reads past a terminating NUL.
unsigned utilNextCodePoint(const char **s);
// Formats a time of day: "21:47" or "9:47 PM".
void utilFormatClock(char *out, size_t size, int hour, int minute, bool use_24h);
