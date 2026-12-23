//
// Created by denis on 9/7/26.
//

#include "runtime/value.h"

#include <stdlib.h>
#include <string.h>

#include "error.h"

Block alloc_block(const size_t size) {
    const size_t values_size = size ? sizeof(Value) * size : 1;
    const size_t spans_size = size ? sizeof(SourceSpan) * size : 1;
    Value *values = malloc(values_size);
    SourceSpan *spans = malloc(spans_size);
    if (values == NULL || spans == NULL) {
        panic_errno();
    }
    return (Block) {values, spans, size};
}

Block alloc_block_clean(const size_t size) {
    const size_t real_size = size ? size : 1;
    Value *values = calloc(real_size, sizeof(Value));
    SourceSpan *spans = calloc(real_size, sizeof(SourceSpan));
    if (values == NULL || spans == NULL) {
        panic_errno();
    }
    return (Block) {values, spans, size};
}

void fprintval(FILE *stream, const Value v) {
    switch (v.type) {
        case TYPE_NIL:
            fprintf(stream, "NIL");
            break;
        case TYPE_LITWORD:
            fprintf(stream, "'");
            fprintstrv(stream, v.as_word);
            break;
        case TYPE_WORD:
            fprintstrv(stream, v.as_word);
            break;
        case TYPE_STRING:
            fprintf(stream, "\"");
            for (size_t i = 0; i < str_len(v.as_string); i++) {
                const uint32_t raw = str_char_at(v.as_string, i);
                const OptCodepoint maybe_esc = value_escape(raw);
                if (maybe_esc.is_there) fprintf(stream, "\\");
                fprintf(stream, "%c", maybe_esc.is_there ? maybe_esc.value : raw);
            }
            fprintf(stream, "\"");
            break;
        case TYPE_DOUBLE:
            fprintf(stream, "%lf", v.as_double);
            break;
        case TYPE_INT:
            fprintf(stream, "%lld", v.as_integer);
            break;
        case TYPE_BLOCK:
            fprintf(stream, "[");
            if (v.as_block.len) {
                fprintval(stream, v.as_block.values[0]);
            }
            for (size_t i = 1; i < v.as_block.len; i++) {
                fprintf(stream, " ");
                fprintval(stream, v.as_block.values[i]);
            }
            fprintf(stream, "]");
            break;
        case TYPE_OP:
            switch (v.as_op.type) {
                case OP_BUILTIN:
                    fprintf(stream, "(BUILTIN @ %p)", (void *) (uintptr_t) v.as_op.as_builtin);
                    break;
                case OP_FUNCTION:
                    fprintf(stream, "(FUN BLOCK @ %p with length %zu)", (void *) v.as_op.as_function.values,
                            v.as_op.as_function.len);
                    break;
                default:
                    exhaustive_switch();
            }
            break;
    }
}

void printval(const Value v) {
    fprintval(stdout, v);
}

void free_value(Value v) {
    switch (v.type) {
        case TYPE_BLOCK:
            free_block(v.as_block);
            break;
        case TYPE_STRING:
            free_str(v.as_string);
            break;
        default:
            break;
    }
}

void free_span(const SourceSpan s) {
    (void) s;
}

void free_block(Block b) {
    for (size_t i = 0; i < b.len; i++) {
        free_value(b.values[i]);
        free_span(b.spans[i]);
    }
    free(b.values);
    free(b.spans);
}

void free_block_shallow(Block b) {
    free(b.values);
    free(b.spans);
}
