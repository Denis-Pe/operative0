#include <assert.h>
#include <stdnoreturn.h>

#include "parsing.h"
#include "runtime/env.h"
#include "runtime/value.h"
#include "seq.h"
#include "string/string.h"
#include "surface.h"

enum EvalResultType {
    EVAL_VAL,
    EVAL_ERR,
};

typedef struct {
    enum EvalResultType type;

    union {
        Value as_val;
        Error as_err;
    };
} EvalResult;

Value frozen(const Value form) {
    return form;
}

EvalResult eval_ast(Block, ScopeBindings *root_bindings);

EvalResult eval_form(const Value form, const Runtime rt) {
    Value result;
    LookupResult lr;

    switch (form.type) {
        case TYPE_WORD:
            lr = lookup(*rt.fstack, rt.factive, form.as_word);
            if (lr.is_bound) {
                result = lr.value;
            } else {
                StringVChain chain = strvc_newempty();
                strvc_push(&chain, strv_fromcstr("Error: evaluated word `"));
                strvc_push(&chain, form.as_word);
                strvc_push(&chain, strv_fromcstr("` is unbound."));
                return (EvalResult) {.type = EVAL_ERR, .as_err = (Error) {.location = {0}, .message = chain}};
            }
            break;
        case TYPE_BLOCK:
            result = frozen(form);
            break;
        case TYPE_STRING: // self-evaluating forms
        case TYPE_LITWORD:
        case TYPE_DOUBLE:
        case TYPE_INT:
        case TYPE_NIL:
        case TYPE_OP:
            result = form;
            break;
    }

    return (EvalResult) {.type = EVAL_VAL, .as_val = result};
}

EvalResult eval_ast(const Block root, ScopeBindings *root_bindings) {
    EvalResult result;
    Value value = (Value) {.type = TYPE_NIL};
    FrameStack fstack = alloc_fstack();
    Operative root_op = (Operative) {.type = OP_FUNCTION, .expected_args = 0, .as_function = root};
    Frame root_frame = (Frame) {.bindings = root_bindings,
                                .cstack = alloc_cstack(),
                                .op = root_op,
                                .parent_idx = (OptSize) {false},
                                .walk_idx = 0};
    Frame new_frame;
    ScopeBindings *new_bindings;
    Operative op;
    fstack_push(&fstack, &root_frame);
    Frame *f = fstack_peek(&fstack);

    while (f) {
        CallStack *cstack = &f->cstack;
        Call *c = cstack_peek(cstack);
        Runtime rt = {&fstack, f};

        Block tree = f->op.as_function; // builtins executed instantly below
        size_t i = f->walk_idx++;
        if (i == tree.len) {
            if (cstack->len != 0) {
                fprintf(stderr,
                        "Error: the following block's last operative is incomplete. Expected %zu arguments, got %zu\n",
                        c->args.len, c->args_taken);
                fprintval(stderr, (Value) {TYPE_BLOCK, .as_block = tree});
                panicf("");
            }
            if (fstack.len > 1) {
                free(f->bindings->ptr);
                free(f->bindings);
            }
            free(cstack->ptr);
            fstack_pop(&fstack);
            f = fstack_peek(&fstack);
            if (f && ((c = cstack_peek(&f->cstack)))) {
                // worth noting: I think even if functions have an empty call stack, and even if there are several of
                // them nested, `value` is propagated up the chain of frames. Needs thorough testing
                c->args.values[c->args_taken++] = value;
            }
            continue;
        }

        result = eval_form(tree.values[i], rt);
        if (result.type == EVAL_ERR) {
            free_runtime(fstack);
            return result;
        }
        value = result.as_val;
        switch (value.type) {
            case TYPE_OP:
                op = value.as_op;
                Call newc = (Call) {
                    op,
                    alloc_block_clean(op.expected_args),
                    0,
                };
                cstack_push(cstack, &newc);
                c = cstack_peek(cstack);
                break;
            default:
                if (c) {
                    // if args_taken was already there, the call would've been executed below in the previous iteration
                    c->args.values[c->args_taken++] = value;
                }
                break;
        }

        while (c && c->args_taken == c->args.len) {
            op = c->op;
            switch (op.type) {
                case OP_BUILTIN:
                    value = op.as_builtin(rt, *c);
                    free_block_shallow(c->args);
                    cstack_pop(cstack);
                    c = cstack_peek(cstack);
                    if (c) c->args.values[c->args_taken++] = value;
                    break;
                case OP_FUNCTION:
                    new_bindings = malloc(sizeof(ScopeBindings));
                    if (new_bindings == NULL) panic_errno();
                    *new_bindings = alloc_bindings();
                    new_frame =
                        (Frame) {.bindings = new_bindings,
                                 .op = op,
                                 .parent_idx = (OptSize) {true, 0},
                                 /* TODO the parent would be set at the point of its definition, i.e. in the builtin
                                      so a function defined in a frame would have its parent set to the active frame */
                                 .walk_idx = 0};
                    fstack_push(&fstack, &new_frame);
                    f = &fstack.ptr[fstack.len - 2];
                    cstack = &f->cstack;
                    c = cstack_peek(cstack);
                    free_block_shallow(c->args);
                    cstack_pop(cstack);
                    c = cstack_peek(cstack);
                    break;
                default:
                    exhaustive_switch();
            }
        }

        f = fstack_peek(&fstack);
    }

    free(fstack.ptr);
    result.as_val = value;

    return result;
}

Value identity(Runtime rt, Call curr) {
    (void) rt;
    return curr.args.values[0];
}

Value def(Runtime rt, Call curr) {
    Value *args = curr.args.values;
    Value ret = {0};
    if (args[0].type != TYPE_LITWORD) {
        panicf("`def` called with no litword as the first argument\n");
    }
    bind(rt.factive->bindings, args[0].as_word, args[1]);
    return ret;
}

void bi(ScopeBindings *bindings, const char *name, const size_t args, const BuiltInOp op) {
    bind(bindings, strv_fromcstr(name),
         (Value) {.type = TYPE_OP, .as_op = (Operative) {.type = OP_BUILTIN, .expected_args = args, .as_builtin = op}});
}

ScopeBindings default_builtins(void) {
    ScopeBindings b = alloc_bindings();
    bi(&b, "identity", 1, identity);
    bi(&b, "def", 2, def);
    return b;
}

int execute_file(const char *path) {
    StringView src;
    String *file_content = read_file(path);
    if (file_content == NULL) {
        panicf("Unable to continue. Encountered error while reading file %s\n", path);
    }
    src = strv_fromstr(file_content);
    const TokensResult tokensres = tokenize(src);
    if (!tokensres.isok) {
        report_err(tokensres.err);
        free_str(file_content);
        return EXIT_FAILURE;
    }
    const Tokens tokens = tokensres.res;
    const BlockResult rootres = parse_tokens((TokensSlice) {tokens.ptr, tokens.len}, src);
    if (!rootres.isok) {
        report_err(rootres.err);
        free_tokens(tokens);
        free_str(file_content);
        return EXIT_FAILURE;
    }
    const Block root = rootres.res;
    ScopeBindings builtins = default_builtins();
    const EvalResult r = eval_ast(root, &builtins);
    if (r.type == EVAL_ERR) {
        report_err(r.as_err);
        free_tokens(tokens);
        free_block(root);
        free_str(file_content);
        return EXIT_FAILURE;
    }
    const Value v = r.as_val;
    printval(v);
    printf("\n");

    free_tokens(tokens);
    free_block(root);
    free(builtins.ptr);
    if (file_content) free_str(file_content);

    return EXIT_SUCCESS;
}

typedef struct {
    String *src;
    Block tree;
} ReplEntry;

DECLARE_SEQ(REntries, rentries, ReplEntry)
DEFINE_SEQ(REntries, rentries, ReplEntry)

void free_repl(REntries entries) {
    for (size_t i = 0; i < entries.len; i++) {
        free_str(entries.ptr[i].src);
        free_block(entries.ptr[i].tree);
    }
    free(entries.ptr);
}

void repl(void) {
    ScopeBindings root_bindings = default_builtins();
    String *repl_input;
    REntries entries = alloc_rentries();

    printf("Operative v0\n");
    while (true) {
        repl_input = alloc_str();
        printf("> ");
        char c = (char) getc(stdin);
        while (c != '\n' && !(ferror(stdin) || feof(stdin))) {
            str_push(&repl_input, c);
            c = (char) getc(stdin);
        }
        if (ferror(stdin)) {
            if (errno == EINTR) {
                free_repl(entries);
                free_str(repl_input);
                free(root_bindings.ptr);
                return;
            }
            panicf("A fundamental error was encountered while reading stdin. Unable to reliably continue.");
        }
        if (str_cmpcstr(repl_input, "exit") == 0) {
            free_repl(entries);
            free_str(repl_input);
            free(root_bindings.ptr);
            return;
        }

        const StringView src = strv_fromstr(repl_input);
        const TokensResult tokensres = tokenize(src);
        if (!tokensres.isok) {
            report_err(tokensres.err);
            free_str(repl_input);
            continue;
        }
        const Tokens tokens = tokensres.res;
        const BlockResult rootres = parse_tokens((TokensSlice) {tokens.ptr, tokens.len}, src);
        if (!rootres.isok) {
            report_err(rootres.err);
            free_str(repl_input);
            free_tokens(tokens);
            continue;
        }
        const Block root = rootres.res;
        const ReplEntry entry = (ReplEntry) {repl_input, root};
        rentries_push(&entries, &entry);

        const EvalResult r = eval_ast(root, &root_bindings);
        if (r.type == EVAL_ERR) {
            report_err(r.as_err);
            free_tokens(tokens);
            continue;
        }
        const Value v = r.as_val;
        printval(v);
        printf("\n");

        free_tokens(tokens);

        if (feof(stdin)) {
            free(root_bindings.ptr);
            free_repl(entries);
            return;
        }
    }
}

int main(const int argc, char *argv[]) {
    if (argc == 2) {
        return execute_file(argv[1]);
    }
    repl();
    return EXIT_SUCCESS;
}
