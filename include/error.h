#ifndef OPERATIVE_ERROR_H
#define OPERATIVE_ERROR_H
#include <stddef.h>
#include <stdnoreturn.h>

#include "string/string.h"

typedef struct {
    StringView source;
    size_t src_idx;
    size_t len;
} ErrorLocation;

typedef struct {
    ErrorLocation location;
    StringVChain message;
} Error;

noreturn void panicf(const char *format, ...);

noreturn void panic_errno(void);

noreturn void panic(void);

// TODO not only add multiline support (highlight with a > in front of every line)
//      but also take a look at parsing.c and the runtime for some errors that could use that feature
/// Assuming the error is contained in a single line
void report_err(Error err);

#define exhaustive_switch() panicf("Error: switch statement is inexhaustive in %s %d\n", __FILE__, __LINE__)

#define impossible_path() panicf("Error: impossible_path reached in %s %d\n", __FILE__, __LINE__)

#endif //OPERATIVE_ERROR_H
