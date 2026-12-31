#ifdef __dietlibc__
#define _Exit _exit /* dietlibc has only _exit */
#endif
/*
    Part of the Austral project, under the Apache License v2.0 with LLVM Exceptions.
    See LICENSE file for details.

    SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

/*
 * Austral types
 */

typedef uint8_t   au_unit_t;
typedef uint8_t   au_bool_t;
typedef uint8_t   au_nat8_t;
typedef int8_t    au_int8_t;
typedef uint16_t  au_nat16_t;
typedef int16_t   au_int16_t;
typedef uint32_t  au_nat32_t;
typedef int32_t   au_int32_t;
typedef uint64_t  au_nat64_t;
typedef int64_t   au_int64_t;
typedef size_t    au_index_t;
typedef void*     au_fnptr_t;
typedef uint8_t   au_region_t;

#define nil   0
#define false 0
#define true  1

/*
 * A little hack
 */

#define AU_STORE(ptr, val) (*(ptr) = (val), nil)

/*
 * Pervasive
 */

typedef struct {
  void* data;
  size_t size;
} au_span_t;

au_span_t au_make_span(void* data, size_t size) {
  return (au_span_t){ .data = data, .size = size };
}

au_span_t au_make_span_from_string(const char* data, size_t size) {
  return (au_span_t){ .data = (void*) data, .size = size };
}

void* au_stdout() {
#if defined(__APPLE__)
  extern void* __stdoutp;
  return __stdoutp;
#else
  extern void* stdout;
  return stdout;
#endif
}

void* au_stderr() {
#if defined(__APPLE__)
  extern void* __stderrp;
  return __stderrp;
#elif defined(__FreeBSD__)
  extern void* __stderrp;
  return __stderrp;
#elif defined(__OpenBSD__)
  extern void *__sF;
  return &__sF[2];
#else
  extern void* stderr;
  return stderr;
#endif
}

extern void* au_stdin() {
#if defined(__APPLE__)
  extern void* __stdinp;
  return __stdinp;
#else
  extern void* stdin;
  return stdin;
#endif
}

au_unit_t au_abort_internal(const char* message) {
  extern int fprintf(void* stream, const char* format, ...);
  extern int fflush(void* stream);
  extern void _Exit(int status);

  void* stderr = au_stderr();

  fprintf(stderr, "%s\n", message);
  fflush(stderr);
  _Exit(-1);

  return nil;
}

au_unit_t au_abort(au_span_t message) {
  extern int fprintf(void* stream, const char* format, ...);
  extern int fflush(void* stream);
  extern void _Exit(int status);

  void* stderr = au_stderr();

  fprintf(stderr, "%s\n", (char*) message.data);
  fflush(stderr);
  _Exit(-1);
  return nil;
}

au_unit_t au_printf(const char* format, ...) {
  extern int vprintf(const char* format, va_list arg);

  va_list args;
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
  return nil;
}

void* au_array_index(au_span_t* array, size_t index, size_t elem_size) {
  if (index >= array->size) {
    au_abort_internal("Array index out of bounds.");
  }

  au_index_t offset = 0;
  if (__builtin_mul_overflow(index, elem_size, &offset)) {
    au_abort_internal("Multiplication overflow in array indexing operation.");
  }

  char* data = (char*) array->data;
  char* ptr = data + offset;
  return (void*)(ptr);
}

/*
 * Memory functions
 */

void* au_calloc(size_t size, size_t count) {
  extern void* calloc(size_t count, size_t size);

  return calloc(size, count);
}

void* au_realloc(void* ptr, size_t count) {
  extern void* realloc(void *ptr, size_t size);

  return realloc(ptr, count);
}

void* au_memmove(void* destination, void* source, size_t count) {
  extern void* memmove(void* destination, void* source, size_t count);

  return memmove(destination, source, count);
}

void* au_memcpy(void* destination, void* source, size_t count) {
  extern void* memcpy(void* destination, void* source, size_t count);

  return memcpy(destination, source, count);
}

au_unit_t au_free(void* ptr) {
  extern void free(void* ptr);

  free(ptr);
  return nil;
};

/*
 * CLI functions
 */

static int _au_argc = -1;

static char** _au_argv = NULL;

void au_store_cli_args(int argc, char** argv) {
  // Sanity checks.
  if (argc < 0) {
    au_abort_internal("Entrypoint error: argc is negative.");
  }
  if (argv == NULL) {
    au_abort_internal("Entrypoint error: argv is NULL.");
  }
  // Store values.
  _au_argc = argc;
  _au_argv = argv;
}

size_t au_get_argc() {
  // Sanity check.
  if (_au_argc == -1) {
    au_abort_internal("Prelude error: argc was not set.");
  }
  // Correctness argument: if _au_argc is non-negative, being an `int`, it
  // should fit inside `size_t`.
  size_t argc = (size_t)(_au_argc);
  return argc;
}

size_t _au_bounded_strlen(char* string, size_t bound) {
  size_t size = 0;
  for(size_t idx = 0; idx <= bound; idx++) {
    if (string[idx] == '\0') {
      return size;
    }
    size++;
  }
  au_abort_internal("Command line argument exceeds maximum length of 10 kibibytes.");
}

/* One kibibyte in bytes. */
#define AU_KIBIBYTE 1024
/* The maximum size of each CLI arg. */
#define AU_MAX_ARG_SIZE (10*AU_KIBIBYTE)

au_span_t au_get_nth_arg(size_t n) {
  // Sanity check.
  if (_au_argv == NULL) {
    au_abort_internal("Prelude error: argv was not set.");
  }
  size_t argc = au_get_argc();
  // Check array bounds.
  if (n >= argc) {
    au_abort_internal("Command line argument access out of bounds.");
  }
  // Retrieve the nth argument.
  char* arg = _au_argv[n];
  // Check non-null.
  if (arg == NULL) {
    au_abort_internal("Prelude error: command-line argument is NULL.");
  }
  // Measure the length.
  size_t size = _au_bounded_strlen(arg, AU_MAX_ARG_SIZE);
  // Otherwise, return it.
  au_span_t arg_array = ((au_span_t){ .data = (void*)arg, .size = size });
  return arg_array;
}

/* --- types --- */
typedef struct au_t_Austral_Pervasive__ExitCode_1 au_t_Austral_Pervasive__ExitCode_1;
typedef struct au_t_Austral_Pervasive__RootCapability_2 au_t_Austral_Pervasive__RootCapability_2;
typedef struct au_t_Standard_IO__TerminalCapability_3 au_t_Standard_IO__TerminalCapability_3;
typedef struct au_t_Standard_IO_Terminal__StandardInput_4 au_t_Standard_IO_Terminal__StandardInput_4;
typedef struct au_t_Standard_ByteString__ByteString_5 au_t_Standard_ByteString__ByteString_5;
typedef struct au_t_Standard_StringBuilder__StringBuilder_9 au_t_Standard_StringBuilder__StringBuilder_9;
typedef struct au_t_Austral_Pervasive__Option_10 au_t_Austral_Pervasive__Option_10;
typedef struct au_t_Standard_Buffer__Buffer_15 au_t_Standard_Buffer__Buffer_15;
typedef struct au_t_Austral_Pervasive__Option_22 au_t_Austral_Pervasive__Option_22;
typedef struct au_t_Austral_Pervasive__Option_28 au_t_Austral_Pervasive__Option_28;
enum au_t_Austral_Pervasive__ExitCode_1_tag { au_t_Austral_Pervasive__ExitCode_1_tag_ExitSuccess, au_t_Austral_Pervasive__ExitCode_1_tag_ExitFailure, };
struct au_t_Austral_Pervasive__ExitCode_1 {
    enum au_t_Austral_Pervasive__ExitCode_1_tag tag;
    union {
        struct {
            au_unit_t au_empty;
        } ExitSuccess;
        struct {
            au_unit_t au_empty;
        } ExitFailure;
    } data;
};
struct au_t_Austral_Pervasive__RootCapability_2 {
    au_unit_t value;
};
struct au_t_Standard_IO__TerminalCapability_3 {
    au_unit_t au_empty;
};
struct au_t_Standard_IO_Terminal__StandardInput_4 {
    au_unit_t au_empty;
};
struct au_t_Standard_Buffer__Buffer_15 {
    au_index_t capacity;
    au_index_t size;
    au_nat8_t* array;
};
struct au_t_Standard_ByteString__ByteString_5 {
    au_t_Standard_Buffer__Buffer_15 buf;
};
struct au_t_Standard_StringBuilder__StringBuilder_9 {
    au_t_Standard_Buffer__Buffer_15 buffer;
};
enum au_t_Austral_Pervasive__Option_10_tag { au_t_Austral_Pervasive__Option_10_tag_None, au_t_Austral_Pervasive__Option_10_tag_Some, };
struct au_t_Austral_Pervasive__Option_10 {
    enum au_t_Austral_Pervasive__Option_10_tag tag;
    union {
        struct {
            au_unit_t au_empty;
        } None;
        struct {
            au_nat8_t value;
        } Some;
    } data;
};
enum au_t_Austral_Pervasive__Option_22_tag { au_t_Austral_Pervasive__Option_22_tag_None, au_t_Austral_Pervasive__Option_22_tag_Some, };
struct au_t_Austral_Pervasive__Option_22 {
    enum au_t_Austral_Pervasive__Option_22_tag tag;
    union {
        struct {
            au_unit_t au_empty;
        } None;
        struct {
            au_t_Standard_Buffer__Buffer_15 value;
        } Some;
    } data;
};
enum au_t_Austral_Pervasive__Option_28_tag { au_t_Austral_Pervasive__Option_28_tag_None, au_t_Austral_Pervasive__Option_28_tag_Some, };
struct au_t_Austral_Pervasive__Option_28 {
    enum au_t_Austral_Pervasive__Option_28_tag tag;
    union {
        struct {
            au_unit_t au_empty;
        } None;
        struct {
            au_nat8_t* value;
        } Some;
    } data;
};

/* --- declarations --- */
static au_int32_t au_c_Standard_IO_Terminal__EOF;
static au_index_t au_c_Standard_Buffer__minimum_capacity;
static au_t_Austral_Pervasive__ExitCode_1 au_f_Example_Greet__main(au_t_Austral_Pervasive__RootCapability_2 root);
static au_t_Standard_IO__TerminalCapability_3 au_f_Standard_IO__acquireTerminal(au_t_Austral_Pervasive__RootCapability_2* root);
static au_t_Standard_IO_Terminal__StandardInput_4 au_f_Standard_IO_Terminal__acquireInput(au_t_Standard_IO__TerminalCapability_3* term);
static au_t_Standard_ByteString__ByteString_5 au_f_Standard_IO_Terminal__readLine(au_t_Standard_IO_Terminal__StandardInput_4* stdin);
static au_unit_t au_f_Austral_Pervasive__print_6(au_span_t value);
static au_span_t au_f_Standard_ByteString__getSpan(au_t_Standard_ByteString__ByteString_5* string, au_index_t start, au_index_t final);
static au_index_t au_f_Austral_Pervasive__trappingSubtract_7(au_index_t lhs, au_index_t rhs);
static au_index_t au_f_Standard_ByteString__length(au_t_Standard_ByteString__ByteString_5* string);
static au_unit_t au_f_Austral_Pervasive__printLn_8(au_span_t value);
static au_unit_t au_f_Standard_ByteString__destroyByteString(au_t_Standard_ByteString__ByteString_5 str);
static au_unit_t au_f_Standard_IO_Terminal__releaseInput(au_t_Standard_IO_Terminal__StandardInput_4 stream);
static au_unit_t au_f_Standard_IO__releaseTerminal(au_t_Standard_IO__TerminalCapability_3 term);
static au_unit_t au_f_Austral_Pervasive__surrenderRoot(au_t_Austral_Pervasive__RootCapability_2 cap);
static au_t_Standard_StringBuilder__StringBuilder_9 au_f_Standard_StringBuilder__makeStringBuilder(void);
static au_t_Austral_Pervasive__Option_10 au_f_Standard_IO_Terminal__readByte_11(au_t_Standard_IO_Terminal__StandardInput_4* stream);
static au_unit_t au_f_Standard_StringBuilder__writeByte(au_t_Standard_StringBuilder__StringBuilder_9* builder, au_nat8_t byte);
static au_t_Standard_ByteString__ByteString_5 au_f_Standard_StringBuilder__finalize(au_t_Standard_StringBuilder__StringBuilder_9 builder);
static au_unit_t au_f_Austral_Pervasive__printSpan_12(au_span_t array);
static au_span_t au_f_Standard_Buffer__getSpan_13(au_t_Standard_Buffer__Buffer_15* buf, au_index_t start, au_index_t final);
static au_unit_t au_f_Austral_Pervasive__abort(au_span_t message);
static au_index_t au_f_Standard_Buffer__length_14(au_t_Standard_Buffer__Buffer_15* buf);
static au_unit_t au_f_Standard_Buffer__destroyFree_16(au_t_Standard_Buffer__Buffer_15 buffer);
static au_t_Standard_Buffer__Buffer_15 au_f_Standard_Buffer__allocateEmpty_17(void);
static au_nat8_t* au_f_Standard_IO_Terminal__getStdin(void);
static au_int32_t au_f_Standard_IO_Terminal__fgetc(au_nat8_t* stream);
static au_t_Austral_Pervasive__Option_10 au_f_Austral_Pervasive__toNat8_18(au_int32_t value);
static au_unit_t au_f_Standard_Buffer__insertBack_19(au_t_Standard_Buffer__Buffer_15* buf, au_nat8_t element);
static au_t_Standard_ByteString__ByteString_5 au_f_Standard_ByteString__fromByteBuffer(au_t_Standard_Buffer__Buffer_15 buffer);
static au_span_t au_f_Austral_Memory__span_20(au_nat8_t** ref, au_index_t start, au_index_t final);
static au_unit_t au_f_Austral_Memory__deallocate_21(au_nat8_t* pointer);
static au_t_Austral_Pervasive__Option_22 au_f_Standard_Buffer__safeAllocateEmpty_23(void);
static au_unit_t au_f_Standard_Buffer__insert_24(au_t_Standard_Buffer__Buffer_15* buf, au_index_t pos, au_nat8_t element);
static au_index_t au_f_Austral_Pervasive__trappingAdd_25(au_index_t lhs, au_index_t rhs);
static au_nat8_t* au_f_Austral_Memory__positiveOffset_26(au_nat8_t* pointer, au_index_t offset);
static au_nat8_t* au_f_Austral_Memory__allocateBuffer_27(au_index_t count);
static au_t_Austral_Pervasive__Option_28 au_f_Austral_Memory__nullCheck_29(au_nat8_t* address);
static au_unit_t au_f_Standard_Buffer__bump_30(au_t_Standard_Buffer__Buffer_15* buf);
static au_unit_t au_f_Standard_Buffer__shiftRight_31(au_nat8_t* ptr, au_index_t chunk_start, au_index_t chunk_length, au_index_t count);
static au_unit_t au_f_Austral_Memory__store_32(au_nat8_t* pointer, au_nat8_t value);
static au_nat8_t* au_f_Austral_Memory__nullPointer_33(void);
static au_index_t au_f_Austral_Pervasive__trappingMultiply_34(au_index_t lhs, au_index_t rhs);
static au_nat8_t* au_f_Austral_Memory__resizeArray_35(au_nat8_t* array, au_index_t size);
static size_t au_f_Austral_Memory__arraySizeInBytes(size_t elem_size, au_index_t count);
static au_unit_t au_f_Austral_Memory__memmove_36(au_nat8_t* source, au_nat8_t* destination, size_t count);
static au_index_t au_f_Austral_Memory__sizeToIndex(size_t size);
static size_t au_f_Austral_Pervasive__trappingMultiply_37(size_t lhs, size_t rhs);
static void au_init_constants(void) {
    au_c_Standard_IO_Terminal__EOF = (-1);
    au_c_Standard_Buffer__minimum_capacity = 16;
}

/* --- functions --- */
static au_t_Austral_Pervasive__ExitCode_1 au_f_Example_Greet__main(au_t_Austral_Pervasive__RootCapability_2 root) {
au_t_Austral_Pervasive__RootCapability_2 mutRoot = root;
au_t_Standard_IO__TerminalCapability_3 terminal = au_f_Standard_IO__acquireTerminal((&mutRoot));
au_t_Standard_IO_Terminal__StandardInput_4 input = au_f_Standard_IO_Terminal__acquireInput((&terminal));
au_t_Standard_ByteString__ByteString_5 line = au_f_Standard_IO_Terminal__readLine((&input));
au_f_Austral_Pervasive__print_6(au_make_span_from_string("Hello, ", 7));
au_f_Austral_Pervasive__print_6(au_f_Standard_ByteString__getSpan((&line), 0, au_f_Austral_Pervasive__trappingSubtract_7(au_f_Standard_ByteString__length((&line)), 1)));
au_f_Austral_Pervasive__printLn_8(au_make_span_from_string("!", 1));
au_f_Standard_ByteString__destroyByteString(line);
au_f_Standard_IO_Terminal__releaseInput(input);
au_f_Standard_IO__releaseTerminal(terminal);
au_f_Austral_Pervasive__surrenderRoot(mutRoot);
return ((au_t_Austral_Pervasive__ExitCode_1){ .tag = au_t_Austral_Pervasive__ExitCode_1_tag_ExitSuccess });
}

static au_t_Standard_IO__TerminalCapability_3 au_f_Standard_IO__acquireTerminal(au_t_Austral_Pervasive__RootCapability_2* root) {
return ((au_t_Standard_IO__TerminalCapability_3){ 0 });
}

static au_t_Standard_IO_Terminal__StandardInput_4 au_f_Standard_IO_Terminal__acquireInput(au_t_Standard_IO__TerminalCapability_3* term) {
return ((au_t_Standard_IO_Terminal__StandardInput_4){ 0 });
}

static au_t_Standard_ByteString__ByteString_5 au_f_Standard_IO_Terminal__readLine(au_t_Standard_IO_Terminal__StandardInput_4* stdin) {
au_t_Standard_StringBuilder__StringBuilder_9 sb = au_f_Standard_StringBuilder__makeStringBuilder();
au_bool_t reading = 1;
while (reading) {
{
{ au_t_Austral_Pervasive__Option_10 au_tmp1 = au_f_Standard_IO_Terminal__readByte_11(stdin);
switch (au_tmp1.tag) {
case au_t_Austral_Pervasive__Option_10_tag_Some: {
au_nat8_t byte = au_tmp1.data.Some.value;
{
if (((byte == 13) || (byte == 10))) {
{
reading = 0;
}
} else {
{
au_f_Standard_StringBuilder__writeByte((&sb), byte);
}
}
}
} break;
case au_t_Austral_Pervasive__Option_10_tag_None: {
{
reading = 0;
}
} break;
} }
}
}
return au_f_Standard_StringBuilder__finalize(sb);
}

static au_unit_t au_f_Austral_Pervasive__print_6(au_span_t value) {
return au_f_Austral_Pervasive__printSpan_12(value);
}

static au_span_t au_f_Standard_ByteString__getSpan(au_t_Standard_ByteString__ByteString_5* string, au_index_t start, au_index_t final) {
return au_f_Standard_Buffer__getSpan_13((&(*string).buf), start, final);
}

static au_index_t au_f_Austral_Pervasive__trappingSubtract_7(au_index_t lhs, au_index_t rhs) {
au_index_t result = 0;
au_bool_t did_overflow = __builtin_sub_overflow(lhs, rhs, &result);
if (did_overflow) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("Overflow in trappingSubtract (Index)", 36));
}
}
return result;
}

static au_index_t au_f_Standard_ByteString__length(au_t_Standard_ByteString__ByteString_5* string) {
return au_f_Standard_Buffer__length_14((&(*string).buf));
}

static au_unit_t au_f_Austral_Pervasive__printLn_8(au_span_t value) {
au_f_Austral_Pervasive__print_6(value);
return au_printf("\n");
}

static au_unit_t au_f_Standard_ByteString__destroyByteString(au_t_Standard_ByteString__ByteString_5 str) {
au_t_Standard_ByteString__ByteString_5 au_tmp1 = str;
au_t_Standard_Buffer__Buffer_15 buf = au_tmp1.buf;
au_f_Standard_Buffer__destroyFree_16(buf);
return 0;
}

static au_unit_t au_f_Standard_IO_Terminal__releaseInput(au_t_Standard_IO_Terminal__StandardInput_4 stream) {
au_t_Standard_IO_Terminal__StandardInput_4 au_tmp1 = stream;
return 0;
}

static au_unit_t au_f_Standard_IO__releaseTerminal(au_t_Standard_IO__TerminalCapability_3 term) {
au_t_Standard_IO__TerminalCapability_3 au_tmp1 = term;
return 0;
}

static au_unit_t au_f_Austral_Pervasive__surrenderRoot(au_t_Austral_Pervasive__RootCapability_2 cap) {
au_t_Austral_Pervasive__RootCapability_2 au_tmp1 = cap;
au_unit_t value = au_tmp1.value;
return 0;
}

static au_t_Standard_StringBuilder__StringBuilder_9 au_f_Standard_StringBuilder__makeStringBuilder(void) {
au_t_Standard_Buffer__Buffer_15 buffer = au_f_Standard_Buffer__allocateEmpty_17();
return ((au_t_Standard_StringBuilder__StringBuilder_9){ .buffer = buffer, });
}

static au_t_Austral_Pervasive__Option_10 au_f_Standard_IO_Terminal__readByte_11(au_t_Standard_IO_Terminal__StandardInput_4* stream) {
au_nat8_t* stdin = au_f_Standard_IO_Terminal__getStdin();
au_int32_t res = au_f_Standard_IO_Terminal__fgetc(stdin);
if ((res == au_c_Standard_IO_Terminal__EOF)) {
{
return ((au_t_Austral_Pervasive__Option_10){ .tag = au_t_Austral_Pervasive__Option_10_tag_None });
}
} else {
{
return au_f_Austral_Pervasive__toNat8_18(res);
}
}
}

static au_unit_t au_f_Standard_StringBuilder__writeByte(au_t_Standard_StringBuilder__StringBuilder_9* builder, au_nat8_t byte) {
au_f_Standard_Buffer__insertBack_19((&(*builder).buffer), byte);
return 0;
}

static au_t_Standard_ByteString__ByteString_5 au_f_Standard_StringBuilder__finalize(au_t_Standard_StringBuilder__StringBuilder_9 builder) {
au_t_Standard_StringBuilder__StringBuilder_9 au_tmp1 = builder;
au_t_Standard_Buffer__Buffer_15 buffer = au_tmp1.buffer;
return au_f_Standard_ByteString__fromByteBuffer(buffer);
}

static au_unit_t au_f_Austral_Pervasive__printSpan_12(au_span_t array) {
if ((array.size > 0)) {
{
{ au_index_t au_from1 = 0;
au_index_t au_to1 = au_f_Austral_Pervasive__trappingSubtract_7(array.size, 1);
for (au_index_t i = au_from1; i <= au_to1; i++) {
{
au_printf("%c", (*(au_nat8_t*)au_array_index(&(array), i, sizeof(au_nat8_t))));
}
} }
}
}
return 0;
}

static au_span_t au_f_Standard_Buffer__getSpan_13(au_t_Standard_Buffer__Buffer_15* buf, au_index_t start, au_index_t final) {
if ((start > final)) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("getSpan: start index is greater than final index", 48));
}
}
if ((start >= (buf)->size)) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("getSpan: start index out of bounds", 34));
}
}
if ((final >= (buf)->size)) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("getSpan: end index out of bounds", 32));
}
}
return au_f_Austral_Memory__span_20((&(*buf).array), start, final);
}

static au_unit_t au_f_Austral_Pervasive__abort(au_span_t message) {
return au_abort(message);
}

static au_index_t au_f_Standard_Buffer__length_14(au_t_Standard_Buffer__Buffer_15* buf) {
return (buf)->size;
}

static au_unit_t au_f_Standard_Buffer__destroyFree_16(au_t_Standard_Buffer__Buffer_15 buffer) {
au_t_Standard_Buffer__Buffer_15 au_tmp1 = buffer;
au_index_t capacity = au_tmp1.capacity;
au_index_t size = au_tmp1.size;
au_nat8_t* array = au_tmp1.array;
au_f_Austral_Memory__deallocate_21(array);
return 0;
}

static au_t_Standard_Buffer__Buffer_15 au_f_Standard_Buffer__allocateEmpty_17(void) {
au_t_Austral_Pervasive__Option_22 opt = au_f_Standard_Buffer__safeAllocateEmpty_23();
{ au_t_Austral_Pervasive__Option_22 au_tmp1 = opt;
switch (au_tmp1.tag) {
case au_t_Austral_Pervasive__Option_22_tag_Some: {
au_t_Standard_Buffer__Buffer_15 value = au_tmp1.data.Some.value;
{
return value;
}
} break;
case au_t_Austral_Pervasive__Option_22_tag_None: {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("allocateEmpty: allocation failed", 32));
}
} break;
} }
}

static au_nat8_t* au_f_Standard_IO_Terminal__getStdin(void) {
return au_stdin();
}

static au_int32_t au_f_Standard_IO_Terminal__fgetc(au_nat8_t* stream) {
    extern au_int32_t fgetc(au_nat8_t*);
    return fgetc(stream);
}

static au_t_Austral_Pervasive__Option_10 au_f_Austral_Pervasive__toNat8_18(au_int32_t value) {
if (((value >= 0) && (value <= UINT8_MAX))) {
{
return ((au_t_Austral_Pervasive__Option_10){ .tag = au_t_Austral_Pervasive__Option_10_tag_Some, .data = { .Some = { .value = ((au_nat8_t)(value)), } } });
}
} else {
{
return ((au_t_Austral_Pervasive__Option_10){ .tag = au_t_Austral_Pervasive__Option_10_tag_None });
}
}
}

static au_unit_t au_f_Standard_Buffer__insertBack_19(au_t_Standard_Buffer__Buffer_15* buf, au_nat8_t element) {
au_index_t size = (buf)->size;
return au_f_Standard_Buffer__insert_24(buf, size, element);
}

static au_t_Standard_ByteString__ByteString_5 au_f_Standard_ByteString__fromByteBuffer(au_t_Standard_Buffer__Buffer_15 buffer) {
return ((au_t_Standard_ByteString__ByteString_5){ .buf = buffer, });
}

static au_span_t au_f_Austral_Memory__span_20(au_nat8_t** ref, au_index_t start, au_index_t final) {
au_index_t size = au_f_Austral_Pervasive__trappingAdd_25(au_f_Austral_Pervasive__trappingSubtract_7(final, start), 1);
au_nat8_t* p = (*ref);
au_nat8_t* poffset = au_f_Austral_Memory__positiveOffset_26(p, start);
return au_make_span(poffset, size);
}

static au_unit_t au_f_Austral_Memory__deallocate_21(au_nat8_t* pointer) {
au_free(pointer);
return 0;
}

static au_t_Austral_Pervasive__Option_22 au_f_Standard_Buffer__safeAllocateEmpty_23(void) {
au_nat8_t* addr = au_f_Austral_Memory__allocateBuffer_27(au_c_Standard_Buffer__minimum_capacity);
{ au_t_Austral_Pervasive__Option_28 au_tmp1 = au_f_Austral_Memory__nullCheck_29(addr);
switch (au_tmp1.tag) {
case au_t_Austral_Pervasive__Option_28_tag_Some: {
au_nat8_t* value = au_tmp1.data.Some.value;
{
au_t_Standard_Buffer__Buffer_15 buf = ((au_t_Standard_Buffer__Buffer_15){ .capacity = au_c_Standard_Buffer__minimum_capacity, .size = 0, .array = value, });
return ((au_t_Austral_Pervasive__Option_22){ .tag = au_t_Austral_Pervasive__Option_22_tag_Some, .data = { .Some = { .value = buf, } } });
}
} break;
case au_t_Austral_Pervasive__Option_28_tag_None: {
{
return ((au_t_Austral_Pervasive__Option_22){ .tag = au_t_Austral_Pervasive__Option_22_tag_None });
}
} break;
} }
}

static au_unit_t au_f_Standard_Buffer__insert_24(au_t_Standard_Buffer__Buffer_15* buf, au_index_t pos, au_nat8_t element) {
if ((pos > (buf)->size)) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("insert: index out of range", 26));
}
}
if ((au_f_Austral_Pervasive__trappingAdd_25((buf)->size, 1) == (buf)->capacity)) {
{
au_f_Standard_Buffer__bump_30(buf);
}
}
if (((buf)->size > 0)) {
{
au_f_Standard_Buffer__shiftRight_31((buf)->array, pos, au_f_Austral_Pervasive__trappingSubtract_7((buf)->size, pos), 1);
}
}
au_nat8_t* index_ptr = au_f_Austral_Memory__positiveOffset_26((buf)->array, pos);
au_f_Austral_Memory__store_32(index_ptr, element);
{ au_index_t au_tmp1 = au_f_Austral_Pervasive__trappingAdd_25((buf)->size, 1);
(buf)->size = au_tmp1; }
return 0;
}

static au_index_t au_f_Austral_Pervasive__trappingAdd_25(au_index_t lhs, au_index_t rhs) {
au_index_t result = 0;
au_bool_t did_overflow = __builtin_add_overflow(lhs, rhs, &result);
if (did_overflow) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("Overflow in trappingAdd (Index)", 31));
}
}
return result;
}

static au_nat8_t* au_f_Austral_Memory__positiveOffset_26(au_nat8_t* pointer, au_index_t offset) {
return pointer + offset;
}

static au_nat8_t* au_f_Austral_Memory__allocateBuffer_27(au_index_t count) {
if ((count == 0)) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("allocate called with count of zero", 34));
}
}
return au_calloc(sizeof(au_nat8_t), count);
}

static au_t_Austral_Pervasive__Option_28 au_f_Austral_Memory__nullCheck_29(au_nat8_t* address) {
au_nat8_t* n = au_f_Austral_Memory__nullPointer_33();
if ((address != n)) {
{
au_nat8_t* ptr = address;
au_t_Austral_Pervasive__Option_28 opt = ((au_t_Austral_Pervasive__Option_28){ .tag = au_t_Austral_Pervasive__Option_28_tag_Some, .data = { .Some = { .value = ptr, } } });
return opt;
}
} else {
{
au_t_Austral_Pervasive__Option_28 res = ((au_t_Austral_Pervasive__Option_28){ .tag = au_t_Austral_Pervasive__Option_28_tag_None });
return res;
}
}
}

static au_unit_t au_f_Standard_Buffer__bump_30(au_t_Standard_Buffer__Buffer_15* buf) {
au_index_t new_capacity = au_f_Austral_Pervasive__trappingMultiply_34((buf)->capacity, 2);
au_nat8_t* new_addr = au_f_Austral_Memory__resizeArray_35((buf)->array, new_capacity);
{ au_t_Austral_Pervasive__Option_28 au_tmp1 = au_f_Austral_Memory__nullCheck_29(new_addr);
switch (au_tmp1.tag) {
case au_t_Austral_Pervasive__Option_28_tag_Some: {
au_nat8_t* new_array = au_tmp1.data.Some.value;
{
{ au_index_t au_tmp2 = new_capacity;
(buf)->capacity = au_tmp2; }
{ au_nat8_t* au_tmp3 = new_array;
(buf)->array = au_tmp3; }
return 0;
}
} break;
case au_t_Austral_Pervasive__Option_28_tag_None: {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("bump: allocation failed", 23));
}
} break;
} }
}

static au_unit_t au_f_Standard_Buffer__shiftRight_31(au_nat8_t* ptr, au_index_t chunk_start, au_index_t chunk_length, au_index_t count) {
au_nat8_t* start_ptr = au_f_Austral_Memory__positiveOffset_26(ptr, chunk_start);
size_t chunk_size = au_f_Austral_Memory__arraySizeInBytes(sizeof(au_nat8_t), chunk_length);
au_nat8_t* target_ptr = au_f_Austral_Memory__positiveOffset_26(start_ptr, count);
au_f_Austral_Memory__memmove_36(start_ptr, target_ptr, chunk_size);
return 0;
}

static au_unit_t au_f_Austral_Memory__store_32(au_nat8_t* pointer, au_nat8_t value) {
AU_STORE(pointer, value);
return 0;
}

static au_nat8_t* au_f_Austral_Memory__nullPointer_33(void) {
return NULL;
}

static au_index_t au_f_Austral_Pervasive__trappingMultiply_34(au_index_t lhs, au_index_t rhs) {
au_index_t result = 0;
au_bool_t did_overflow = __builtin_mul_overflow(lhs, rhs, &result);
if (did_overflow) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("Overflow in trappingMultiply (Index)", 36));
}
}
return result;
}

static au_nat8_t* au_f_Austral_Memory__resizeArray_35(au_nat8_t* array, au_index_t size) {
au_index_t total = au_f_Austral_Pervasive__trappingMultiply_34(au_f_Austral_Memory__sizeToIndex(sizeof(au_nat8_t)), size);
return au_realloc(array, total);
}

static size_t au_f_Austral_Memory__arraySizeInBytes(size_t elem_size, au_index_t count) {
size_t count_bytes = count;
size_t size = au_f_Austral_Pervasive__trappingMultiply_37(elem_size, count_bytes);
return size;
}

static au_unit_t au_f_Austral_Memory__memmove_36(au_nat8_t* source, au_nat8_t* destination, size_t count) {
au_memmove(destination, source, count);
return 0;
}

static au_index_t au_f_Austral_Memory__sizeToIndex(size_t size) {
return size;
}

static size_t au_f_Austral_Pervasive__trappingMultiply_37(size_t lhs, size_t rhs) {
size_t result = 0;
au_bool_t did_overflow = __builtin_mul_overflow(lhs, rhs, &result);
if (did_overflow) {
{
au_f_Austral_Pervasive__abort(au_make_span_from_string("Overflow in trappingMultiply (ByteSize)", 39));
}
}
return result;
}

int main(int argc, char** argv) {
    au_store_cli_args(argc, argv);
    au_init_constants();
    au_t_Austral_Pervasive__ExitCode_1 result = au_f_Example_Greet__main((au_t_Austral_Pervasive__RootCapability_2){ .value = 0 });
    return result.tag == au_t_Austral_Pervasive__ExitCode_1_tag_ExitSuccess ? 0 : 1;
}
