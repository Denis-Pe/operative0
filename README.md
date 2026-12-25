# operative0

## What

Operative's goal is to explore the semantic reach of a language built around a minimal core.
The core lacks features like garbage collection and polymorphic dispatch,
aiming toward implementing these features in itself.

## Compatibility

Only tested in Debian 13 and Windows 11

## How do I use it?

Requirements:

- CMake 3.20 or higher
- C11-capable compiler

Otherwise, the standard CMake commands can be used. A `Makefile` with utility shortcuts is also available.

## A prototype?

If this is a prototype, what is the ideal version of it? Operative0 is a tree-walker,
while the non-v0 version would mostly involve tackling the challenges of a runtime in which
a minimal, low-level core makes sense, i.e., LLVM and AOT compilation. Operative0
aims to explore only the semantics of the language.