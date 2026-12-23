//
// Created by denis on 7/23/26.
//

#include "string/string.h"

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"

#define DEFAULT_STRING_SIZE 8

struct String {
    size_t len;
    size_t cap;
    uint8_t ptr[];
};

String *alloc_str_cap(const size_t cap) {
    String *str = malloc(sizeof(*str) + cap);
    if (str == NULL) panic_errno();

    str->len = 0;
    str->cap = cap;
    return str;
}

String *alloc_str(void) {
    return alloc_str_cap(DEFAULT_STRING_SIZE);
}

void str_accomodate(String **string, const size_t ideal_cap) {
    assert(string != NULL);
    assert(*string != NULL);
    if ((*string)->cap < ideal_cap) {
        String *new_ptr = realloc(*string, sizeof(String) + ideal_cap * sizeof(*(*string)->ptr));
        if (new_ptr == NULL) panic_errno();
        *string = new_ptr;
        (*string)->cap = ideal_cap;
    }
}

void str_popall(String *string) {
    string->len = 0;
}

void str_push(String **string, const uint32_t character) {
    assert(string != NULL);
    assert(*string != NULL);
    assert(character <= 127);

    if ((*string)->len == (*string)->cap) {
        const size_t new_cap = (*string)->cap ? (*string)->cap * 2 : DEFAULT_STRING_SIZE;
        String *new_ptr = realloc(*string, sizeof(String) + new_cap * sizeof(*(*string)->ptr));
        if (new_ptr == NULL) panic_errno();
        *string = new_ptr;
        (*string)->cap = new_cap;
    }
    (*string)->ptr[(*string)->len++] = character;
}

void str_pushcstr(String **string, const char *cstr) {
    assert(string != NULL);
    assert(*string != NULL);
    assert(cstr != NULL);

    char *ptr;
    uint8_t c;
    for (ptr = (char *) cstr, c = *ptr; c != '\0'; ++ptr, c = *ptr) {
        assert(c <= 127);
        str_push(string, c);
    }
}

void str_pushstr(String **string, const String *new_data) {
    assert(string != NULL);
    assert(*string != NULL);
    assert(new_data != NULL);
    str_accomodate(string, (*string)->len + new_data->len);
    memcpy((*string)->ptr + (*string)->len, new_data->ptr, new_data->len);
    (*string)->len += new_data->len;
}

bool str_pushfile(String **string, FILE *f, const size_t bytes) {
    str_accomodate(string, (*string)->len + bytes);
    size_t consumption = 0;
    while (consumption < bytes) {
        const size_t n = fread((*string)->ptr + consumption, 1, bytes - consumption, f);
        consumption += n;
        if (n == 0) {
            if (ferror(f)) {
                return false;
            }
            if (feof(f)) {
                break;
            }
        }
    }
    (*string)->len += consumption;
    return true;
}

void strvc_push(StringVChain *strvc, const StringView strv) {
    for (size_t i = 0; i < MAX_STRCHAIN_SIZE; i++) {
        const StringView link = strvc->parts[i];
        if (link.impl_len == 0) {
            strvc->parts[i] = strv;
            return;
        }
    }
    assert(false && "Chain is full");
}

String *alloc_str_fromcstr(const char *cstr) {
    assert(cstr != NULL);
    String *s = alloc_str();
    str_pushcstr(&s, cstr);
    return s;
}

String *alloc_str_clone(const String *from) {
    assert(from != NULL);
    String *to = alloc_str_cap(from->cap);
    to->len = from->len;
    memcpy(to->ptr, from->ptr, from->len);
    return to;
}

uint32_t str_char_at(const String *str, const size_t index) {
    assert(str != NULL);
    if (index >= str->len) {
        panicf("String access error: length %zu index %zu", str->len, index);
    }

    return str->ptr[index];
}

size_t str_len(const String *str) {
    assert(str != NULL);
    return str->len;
}

int str_cmp(const String *a, const String *b) {
    assert(a != NULL);
    assert(b != NULL);
    return strv_cmp(strv_fromstr(a), strv_fromstr(b));
}

int str_cmpcstr(const String *str, const char *cstr) {
    return strv_cmpcstr(strv_fromstr(str), cstr);
}

bool str_contains(const String *str, const uint32_t character) {
    return strv_contains(strv_fromstr(str), character);
}

void fprintstr(FILE *stream, const String *str) {
    assert(str->len <= INT_MAX);
    fprintf(stream, "%.*s", str->len, (char *) str->ptr);
}

void free_str(String *s) {
    free(s);
}

StringView strv_fromcstr(const char *cstr) {
    assert(cstr != NULL);

    size_t len = 0;
    char *ptr;
    uint8_t c;
    for (ptr = (char *) cstr, c = *ptr; c != '\0'; ++ptr, c = *ptr) {
        assert(c <= 127);
        len++;
    }
    const StringView strv = (StringView) {.impl_ptr = (uint8_t *) cstr, .impl_len = len};
    return strv;
}

StringView strv_fromstr(const String *str) {
    assert(str != NULL);
    return (StringView) {.impl_ptr = str->ptr, .impl_len = str->len};
}

StringVChain strvc_newempty(void) {
    const StringVChain chain = {0};
    return chain;
}

StringVChain strvc_fromstrv(const StringView strv) {
    StringVChain chain = strvc_newempty();
    strvc_push(&chain, strv);
    return chain;
}

size_t strv_len(const StringView strv) {
    return strv.impl_len;
}

uint32_t strv_char_at(const StringView strv, const size_t index) {
    assert(strv.impl_ptr != NULL);
    if (index >= strv.impl_len) {
        panicf("String access error: length %zu index %zu", strv.impl_len, index);
    }

    return strv.impl_ptr[index];
}

int strv_cmpcstr(const StringView strv, const char *cstr) {
    assert(strv.impl_ptr != NULL);
    assert(cstr != NULL);

    size_t i = 0;
    for (; i < strv.impl_len && cstr[i] != '\0'; i++) {
        assert(strv.impl_ptr[i] <= 127);
        assert(cstr[i] <= 127);
        const int diff = strv.impl_ptr[i] - cstr[i];
        if (diff) {
            return diff;
        }
    }

    // length differences
    if (i == strv.impl_len && cstr[i] != '\0') {
        return -1;
    } else if (i < strv.impl_len && cstr[i] == '\0') {
        return 1;
    } else {
        return 0;
    }
}

int strv_cmp(const StringView a, const StringView b) {
    assert(a.impl_ptr != NULL);
    assert(b.impl_ptr != NULL);

    size_t i = 0;
    for (; i < a.impl_len && i < b.impl_len; i++) {
        assert(a.impl_ptr[i] <= 127);
        assert(b.impl_ptr[i] <= 127);
        const int diff = a.impl_ptr[i] - b.impl_ptr[i];
        if (diff) {
            return diff;
        }
    }

    if (i == a.impl_len && i < b.impl_len) {
        return -1;
    } else if (i < a.impl_len && i == b.impl_len) {
        return 1;
    } else {
        return 0;
    }
}

bool strv_contains(const StringView strv, const uint32_t character) {
    for (size_t i = 0; i < strv.impl_len; i++) {
        const uint8_t c = strv.impl_ptr[i];
        assert(c <= 127);
        if (c == character) {
            return true;
        }
    }
    return false;
}

StringView strv_slice(const StringView strv, const size_t begin, const size_t length) {
    assert(strv.impl_ptr != NULL);
    assert(strv.impl_ptr + begin + length <= strv.impl_ptr + strv.impl_len);
    return (StringView) {.impl_ptr = strv.impl_ptr + begin, .impl_len = length};
}

void fprintstrv(FILE *stream, const StringView strv) {
    assert(strv.impl_len <= INT_MAX);
    // although if you want to print a string with 2 billion characters, you probably got some bigger problems
    fprintf(stream, "%.*s", strv.impl_len, (char *) strv.impl_ptr);
}

void fprintstrvc(FILE *stream, const StringVChain strvc) {
    for (size_t i = 0; i < MAX_STRCHAIN_SIZE; i++)
        if (strvc.parts[i].impl_ptr) fprintstrv(stream, strvc.parts[i]);
}

OptCodepoint escape_value(const uint32_t escape) {
    uint32_t newc;
    switch (escape) {
        case '0':
            newc = 0;
            break;
        case 'a':
            newc = 7;
            break;
        case 'b':
            newc = 8;
            break;
        case 't':
            newc = 9;
            break;
        case 'n':
            newc = 10;
            break;
        case 'v':
            newc = 11;
            break;
        case 'f':
            newc = 12;
            break;
        case 'r':
            newc = 13;
            break;
        case '"':
            newc = 34;
            break;
        case '\\':
            newc = 92;
            break;
        default:
            return (OptCodepoint) {false};
    }
    return (OptCodepoint) {true, newc};
}

OptCodepoint value_escape(const uint32_t value) {
    uint32_t newc;
    switch (value) {
        case 0:
            newc = '0';
            break;
        case 7:
            newc = 'a';
            break;
        case 8:
            newc = 'b';
            break;
        case 9:
            newc = 't';
            break;
        case 10:
            newc = 'n';
            break;
        case 11:
            newc = 'v';
            break;
        case 12:
            newc = 'f';
            break;
        case 13:
            newc = 'r';
            break;
        case 34:
            newc = '"';
            break;
        case 92:
            newc = '\\';
            break;
        default:
            return (OptCodepoint) {false};
    }
    return (OptCodepoint) {true, newc};
}
