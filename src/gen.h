/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#ifndef GEN_H
#define GEN_H
#include <stdio.h>
/* Write the C program for the loaded modules. The first `builtins` modules are
 * the built-in ones. entry_module may be NULL. */
void generate(FILE *out, const char *entry_module, const char *entry_name, int builtins);
/* What to add to the C compiler command, after generate. */
const char *gen_libraries(void);
#endif
