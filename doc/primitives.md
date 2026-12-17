# Primitive Forms

These forms are part of the C core, could change as Operative evolves, the signatures especially so.

- `do block!`
- `fun block! block!`
- `length block!`
- `at block! int!`
- `put block! int! _`
- `block`
- `push block! _`
- `typeof`
- `promote _`
- `owned? _`
- `do-next block! int!`
- `def lit-word! _`
- `set lit-word! _`
- `call fun! block! env`
- `arity fun!`
- `tagbody block!`
    - `goto lit-word!`
- `if _ block! block!`
- `cload string!` - load library
- `cref string! block!` - reference library object
- `poke !ptr _`
- `peek! !ptr`
- `+`, `-`, `/`, `*`, `=`, `>`, `<`, `>=`, `<=` - all are binary and operate on numeric values

# Builtin Variables

- `*env*`
- `*caller*`