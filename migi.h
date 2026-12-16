#ifndef MIGI_AMALGAM_H
#define MIGI_AMALGAM_H

/*
Some files are disabled by default. To enable them define the following:
  - random.h         -> #define MIGI_INCLUDE_RANDOM
  - filepath.h       -> #define MIGI_INCLUDE_FILESYSTEM
  - dynamic_string.h -> #define MIGI_INCLUDE_FILESYSTEM
  - dir_walker.h     -> #define MIGI_INCLUDE_FILESYSTEM
  - filesystem.h     -> #define MIGI_INCLUDE_FILESYSTEM
  - process.h        -> #define MIGI_INCLUDE_PROCESS
*/

#if COMPILER_MSVC
// Disabling microsoft's "security" warnings
// https://learn.microsoft.com/en-us/cpp/c-runtime-library/security-features-in-the-crt?view=msvc-170#eliminating-deprecation-warnings
    #define _CRT_SECURE_NO_WARNINGS
#endif

#ifndef MIGI_CORE_H
#define MIGI_CORE_H

#include <stdarg.h>
#include <stdio.h>     // needed for prints in asserts
#include <stdbool.h>
#include <stdint.h>
#include <string.h>    // needed for mem_* functions


#ifdef MIGI_ENABLE_SANITIZERS
    #include <sanitizer/asan_interface.h>
#endif


// Determining OS, compiler, and architecture
// Taken from: https://github.com/EpicGames/raddebugger/blob/master/src/base/base_context_cracking.h
//
// Clang
#if defined(__clang__)
    #define COMPILER_CLANG 1

#if defined(_WIN32)
    #define OS_WINDOWS 1
#elif defined(__gnu_linux__) || defined(__linux__)
    #define OS_LINUX 1
#elif defined(__APPLE__) && defined(__MACH__)
    #define OS_MAC 1
#else
    #error Unsupported compiler/OS combo
#endif

#if defined(__amd64__) || defined(__amd64) || defined(__x86_64__) || defined(__x86_64)
    #define ARCH_X64 1
#elif defined(i386) || defined(__i386) || defined(__i386__)
    #define ARCH_X86 1
#elif defined(__aarch64__)
    #define ARCH_ARM64 1
#elif defined(__arm__)
    #define ARCH_ARM32 1
#else
    #error Unsupported architecture
#endif


// MSVC
#elif defined(_MSC_VER)
    #define COMPILER_MSVC 1

#if defined(_WIN32)
    #define OS_WINDOWS 1
#else
    #error Unsupported compiler/OS combo (cursed usage of MSVC outside of windows)
#endif

#if defined(_M_AMD64)
    #define ARCH_X64 1
#elif defined(_M_IX86)
    #define ARCH_X86 1
#elif defined(_M_ARM64)
    #define ARCH_ARM64 1
#elif defined(_M_ARM)
    #define ARCH_ARM32 1
#else
    #error Unsupported architecture
#endif


// GCC
#elif defined(__GNUC__) || defined(__GNUG__)
    #define COMPILER_GCC 1

#if defined(__gnu_linux__) || defined(__linux__)
    #define OS_LINUX 1
#elif defined(_WIN32)
    #define OS_WINDOWS 1  // mingw
#else
    #error Unsupported OS/compiler combo
#endif

#if defined(__amd64__) || defined(__amd64) || defined(__x86_64__) || defined(__x86_64)
    #define ARCH_X64 1
#elif defined(i386) || defined(__i386) || defined(__i386__)
    #define ARCH_X86 1
#elif defined(__aarch64__)
    #define ARCH_ARM64 1
#elif defined(__arm__)
    #define ARCH_ARM32 1
#else
    #error Unsupported architecture
#endif

#else
    #error Unsupported compiler
#endif

// Most things are shared between both gcc and clang
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
    #define COMPILER_GCC_OR_CLANG 1
#endif

#if defined(COMPILER_GCC) && defined(OS_WINDOWS)
    #define COMPILER_MINGW 1
#endif

#if defined(ARCH_X64)
    #define ARCH_64BIT 1
#elif defined(ARCH_X86)
    #define ARCH_32BIT 1
#endif

#if ARCH_ARM32 || ARCH_ARM64 || ARCH_X64 || ARCH_X86
    #define ARCH_LITTLE_ENDIAN 1
#else
    #error Endianness of this architecture cannot be understood
#endif



typedef uint8_t byte;

// TODO: make these function like macros to prevent ambiguity with the order of operations
// For example 2/4*MS == (2/4)*MS but 2/(4*MS) is what is generally expected
#define KB 1024ull
#define MB (1024ull*KB)
#define GB (1024ull*MB)
#define TB (1024ull*GB)
#define PB (1024ull*TB)

#define MS (1000ull)
#define US (1000ull*MS)
#define NS (1000ull*US)
#define PS (1000ull*NS)
#define FS (1000ull*PS)

#define align_of(type) _Alignof(type)
#define type_of(type) __typeof__(type)
#define bool_to_str(cond) ((cond)? S("true"): S("false"))
#define bool_to_cstr(cond) ((cond)? "true": "false")

// Obtains a pointer to the parent struct from a pointer to a member element
#define parent_of(T, member_name, elem) (T *)((uintptr_t)(elem) - offsetof(T, member_name))

// Array with a single element that decays to a pointer
// Needed for calls like `hashmap_put(&h, 1, foo)`, since `&1` is invalid
// NOTE: `type_of(value)` cannot be used here since if `value` is a c-string,
// then `type_of(value)` returns `char[1][LEN(cstr)]` instead of `char**`
#define address_of(typevar, value) ((type_of(typevar)[1]){value})


#if COMPILER_GCC_OR_CLANG
    #define migi_crash() __builtin_trap()
#elif COMPILER_MSVC
    #define migi_crash() __debugbreak()
#else
    #define migi_crash() (*(volatile int *)0 = 0)
#endif

#ifndef MIGI_DISABLE_ASSERTS
    #define assert(expr)                                                                   \
        (!(expr))?                                                                         \
            (fprintf(stderr, "%s:%d: assertion `%s` failed\n", __FILE__, __LINE__, #expr), \
            migi_crash())                                                                  \
        : (void)0

    #define assertf(expr, ...)                                                               \
        (!(expr))?                                                                           \
            (fprintf(stderr, "%s:%d: assertion `%s` failed: \"", __FILE__, __LINE__, #expr), \
            fprintf(stderr, __VA_ARGS__),                                                    \
            fprintf(stderr, "\"\n"),                                                         \
            migi_crash())                                                                    \
        : (void)0

// NOTE: Use avow when the application should fail even if asserts are disabled
// For example, if the memory allocator fails for some reason.
    #define avow assertf

#else
// assert is implemented as an expression and so it must be replaced by the
// expression passed in this also keeps the expression even if asserts are
// disabled
    #define assert(expr) ((void)(expr))
    #define assertf(expr, ...) ((void)(expr))

// fallback to slightly simpler implementation when asserts are disabled
   #define avow(expr, ...)                                                               \
        (!(expr)                                                                         \
         ? fprintf(stderr, "%s:%d: assertion `%s` failed\n", __FILE__, __LINE__, #expr), \
           migi_crash()                                                                  \
         : (void)0)
#endif

#define crash_with_message(...)                      \
    (fprintf(stderr, "%s:%d: ", __FILE__, __LINE__), \
    fprintf(stderr, __VA_ARGS__),                    \
    fprintf(stderr, "\n"),                           \
    migi_crash())

#define static_assert(expr, msg) _Static_assert(expr, msg)
#define todo() crash_with_message("%s: not yet implemented!", __func__)
#define todof(...) crash_with_message(__VA_ARGS__)
#define incomplete() static_assert(false, "incomplete")
#define incomplete_msg(msg) static_assert(false, (msg))

// todo() which returns an expression of any type instead of the regular void expression
// Eg.: `int x = todo_expr(int);` will compile but crash at runtime
// Eg.: `int x = todo_exprf(int, "`%s` doesnt have a value!", "x");` is also the same
#define todo_expr(type) (todo(), (type){0})
#define todof_expr(type, ...) (todof(__VA_ARGS__), (type){0})

// GCC defines `unreachable` in stddef.h since C23 (why squat this name???!!!!)
// TODO: rename migi_unreachable to unreachable_code
#if OS_WINDOWS
    #define migi_unreachable() (crash_with_message("%s: migi_unreachable!", __func__), __assume(0))
    #define migi_unreachablef(...)  (crash_with_message(__VA_ARGS__), __assume(0))
#else
    #define migi_unreachable() crash_with_message("%s: migi_unreachable!", __func__)
    #define migi_unreachablef(...) crash_with_message(__VA_ARGS__)
#endif

#define unused(a) ((void)a)

#if COMPILER_GCC_OR_CLANG
    #define no_optimize_begin()     \
        _Pragma("GCC push_options") \
        _Pragma("GCC optimize(\"O0\")")

    #define no_optimize_end() _Pragma("GCC pop options")

#elif COMPILER_MSVC
    #define no_optimize_begin() __pragma(optimize("", off))
    #define no_optimize_end()   __pragma(optimize("", on))
#endif


#if COMPILER_GCC_OR_CLANG
    #define breakpoint() asm("int3")
#elif COMPILER_MSVC
    #define breakpoint() __debugbreak()
#else
    #error "breakpoint() not supported for this compiler"
#endif


// NOTE: memory_first_poisoned() returns a pointer to the first poisoned byte
// in the region, or NULL if the region was not poisoned
#ifdef MIGI_ENABLE_SANITIZERS
    #define memory_poison(mem, size)         __asan_poison_memory_region((mem), (size))
    #define memory_unpoison(mem, size)       __asan_unpoison_memory_region((mem), (size))
    #define memory_first_poisoned(mem, size) __asan_region_is_poisoned((mem), (size))
#else
    #define memory_poison(mem, size)         (unused((mem)), unused((size)))
    #define memory_unpoison(mem, size)       (unused((mem)), unused((size)))
    #define memory_first_poisoned(mem, size) NULL
#endif


// Useful for defining bit flags or selecting a particular bit
#define bit(n) (1ULL << (n))

// Fill n bits (Eg. bit_fill(4) == 0b1111)
#define bit_fill(n) (assertf(n < 64, "bit_fill: number must be lower than 64"), (1ULL << (n)) - 1ULL)


// Basic definitions so that migi_string.h doesnt need to always be included
typedef struct {
    char *data;
    size_t length;
} Str;

// TODO: find what other basic string functions should instead be here
#define S(str_lit)  ((Str){(str_lit), sizeof((str_lit)) - 1})
#define SArg(sv) (int)(sv).length, (sv).data
#define str_zero() ((Str){0})

static Str str_from(char *data, size_t length) {
    return (Str){
        .data   = data,
        .length = length
    };
}


typedef struct {
    Str *data;
    size_t length;
} StrSpan;
#define str_span(...) span(Str, StrSpan, __VA_ARGS__)
#define str_span_new(arena, ...) span_new((arena), Str, StrSpan, __VA_ARGS__)




typedef enum {
    Ordering_Eq =  0, // left == right
    Ordering_Gt =  1, // left > right
    Ordering_Lt = -1, // left < right
} Ordering;


#define macro__concat(A, B) A ## B
#define macro_concat(A, B) macro__concat(A, B)
#define make_unique(a) macro_concat(a, __LINE__)

// Converts a name to a string literal
// Eg: stringify(FOO) -> "FOO"
#define stringify__impl(x) #x
#define stringify(x) stringify__impl(x)

// Checks that `obj` is a pointer to `type`
// This can be helpful to typecheck macros which take in a pointer and a type to
// ensure that they are the same. See `ring_buffer.h` for an example
// NOTE: Use like: check_type(int, int_arr)
#define check_type(type, obj) (1 == 0)? (type *)0: (obj)

// Same as check_type but uses the value to compare instead
#define check_type_value(type, obj) (void)((1 == 0)? (type){0}: (obj))


// Allows typechecking of printf-like format arguments
// `format_index` - index of format string in parameters
// `vararg_index` - index of var arg start in parameters
#if COMPILER_GCC_OR_CLANG
    #ifdef __MINGW_PRINTF_FORMAT
        #define migi_printf_format(format_index, vararg_index) __attribute__ ((format (__MINGW_PRINTF_FORMAT, format_index, vararg_index)))
    #else
        #define migi_printf_format(format_index, vararg_index) __attribute__ ((format (printf, format_index, vararg_index)))
    #endif
#else
    // TODO: implement windows version
    #define migi_printf_format(format_index, vararg_index)
#endif

#if COMPILER_GCC_OR_CLANG
    #define threadvar __thread
#elif COMPILER_MSVC
    #define threadvar __declspec(thread)
#else
    #error "threadvar is not supported for compiler"
#endif


#define mem_swap(a, b)   \
do {                     \
    type_of(a) temp = a; \
    a = b;               \
    b = temp;            \
} while(0)

// Incrementally shift command line arguments
#define shift_args(argc, argv) ((argc--), *(argv)++)
#define array_shift(array) (*(array)++)

#define array_len(array) (sizeof(array) / sizeof(*(array)))

// Creates a Span (any struct with a data and length) from an 
// array designated initializer and allocates the data on an arena
#define span_new(arena, T, SpanT, ...)                                                                \
    (SpanT){                                                                                          \
        .data = arena_copy_bytes(arena, (T[]){__VA_ARGS__}, sizeof((T[]){__VA_ARGS__}), align_of(T)), \
        .length = sizeof((T[]){__VA_ARGS__}) / sizeof(T),                                             \
    }

// Creates a Span (any struct with a data and length) from an array designated initializer
#define span(T, SpanT, ...)                               \
    (SpanT){                                              \
        .data = (T[]){__VA_ARGS__},                       \
        .length = sizeof((T[]){__VA_ARGS__}) / sizeof(T), \
    }

// Print an array with a pointer and a length. The printf
// format string for the type needs to be passed in as well
#define array_print(arr, length, fmt)                   \
do {                                                    \
    printf("[");                                        \
    for (size_t i = 0; i < (length) - 1; i++) {         \
        printf(fmt", ", (arr)[i]);                      \
    }                                                   \
    if ((length) > 0) printf(fmt, (arr)[(length) - 1]); \
    printf("]\n");                                      \
} while (0)


#define list_print(head, type, item, ...)           \
do {                                                \
    printf("[");                                    \
    type *item = (head);                            \
    for (; item && item->next; item = item->next) { \
        printf(__VA_ARGS__);                        \
        printf(", ");                               \
    }                                               \
    if (item) printf(__VA_ARGS__);                  \
    printf("]\n");                                  \
} while (0)


#define mem_eq_array(a, b, length) \
    (memcmp((a), (b), sizeof(*(a))*(length)) == 0)

#define mem_eq(a, b) mem_eq_array(a, b, 1)

#define mem_clear_array(mem, length) \
    (memset((mem), 0, sizeof(*(mem))*(length)))

#define mem_clear(mem) mem_clear_array(mem, 1)

// Push an element into a span
// WARNING: This is kinda unsafe since it doesnt care
// about the underlying memory of the span so overflow
// checks need to be done before calling this macro
#define span_push(span, item) \
    (span)->data[(span)->length++] = (item)

// Iterate over a span *by reference*
// Should be used like span_foreach(&span, i) { ... }
// NOTE: Get the current index using `item - span->data`
#define span_foreach(span, item)                      \
    for (type_of((span)->data) (item) = (span)->data; \
        item < (span)->data + (span)->length;         \
        item++)

// TODO: see where this can be used
// Same as span_foreach but for C-Arrays
#define array_foreach(array, item)            \
    for (type_of(*(array)) *(item) = (array); \
        item < (array) + array_len((array));  \
        item++)



// Slightly cursed macros that probably shouldn't be used much

// Defers execution of the passed in expression until the
// end of the block. 
// NOTE: Using `break` in this version of defer will return early
// from the block, skipping execution of the deferred expression. Using
// `return` will also have a similar effect, so use with care.
#define defer_block(expr)                   \
    for (int make_unique(DEFER_TEMP_) = 0;  \
             make_unique(DEFER_TEMP_) != 1; \
             make_unique(DEFER_TEMP_)++, expr)

// Return false if the expression passed is false
// Also takes variable arguments that are run before returning
// Useful for propagating errors up the call stack
#define return_if_false(expr, ...) \
    if (!(expr)) {                 \
        __VA_ARGS__;               \
        return false;              \
    }

// Version of return_if_false that supports returning
// custom values. For instance, this may be useful
// when returning error codes from main instead of booleans.
#define return_val_if_false(expr, val, ...) \
    if (!(expr)) {                          \
        __VA_ARGS__;                        \
        return val;                         \
    }

// Set `result` to a value and goto the `end` label
// Useful for cleaning up stuff before exiting
#define goto_end_with(expr) \
do {                        \
    result = expr;          \
    goto end;               \
} while (0)



// Logging functions
typedef enum {
    Log_Debug,
    Log_Info,
    Log_Warning,
    Log_Error,

    Log_Count,
} LogLevel;

const char *global_log_level_names[] = {
    [Log_Debug]   = "DEBUG",
    [Log_Info]    = "INFO",
    [Log_Warning] = "WARNING",
    [Log_Error]   = "ERROR",
};
static_assert(array_len(global_log_level_names) == Log_Count, "the number of log levels has changed");

#ifdef MIGI_DEBUG_LOGS
    threadvar LogLevel MIGI_GLOBAL_LOG_LEVEL = Log_Debug;
#else
    threadvar LogLevel MIGI_GLOBAL_LOG_LEVEL = Log_Info;
#endif

// TODO: check if running in a tty, and use ansi colour escape codes in that case
// `context` is usually the name of the function (passed in as __func__) calling migi_log
// If it's NULL then it is not printed
migi_printf_format(5, 6)
static void migi_log_opt(LogLevel level, const char *file, int line, const char *context, const char *fmt, ...) {
    if (level < MIGI_GLOBAL_LOG_LEVEL) return;

    if (level == Log_Debug) {
        fprintf(stderr, "%s:%d: ", file, line);
    }

    fprintf(stderr, "[%s] ", global_log_level_names[level]);

    if (context) fprintf(stderr, "%s: ", context);

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
}

// Returns the previous log level
static LogLevel migi_log_set_level(LogLevel level) {
    LogLevel prev_log_level = MIGI_GLOBAL_LOG_LEVEL;
    MIGI_GLOBAL_LOG_LEVEL = level;
    return prev_log_level;
}

// migi_log_with_ctx will print the name of the function where the logger was called
#define migi_log_with_ctx(level, ...) migi_log_opt(level, __FILE__, __LINE__, __func__, __VA_ARGS__)
#define migi_log(level, ...) migi_log_opt(level, __FILE__, __LINE__, NULL, __VA_ARGS__)

#define log_debug(...) migi_log_opt(Log_Debug, __FILE__, __LINE__, NULL, __VA_ARGS__)
#define log_info(...) migi_log_opt(Log_Info, __FILE__, __LINE__, NULL, __VA_ARGS__)
#define log_warning(...) migi_log_opt(Log_Warning, __FILE__, __LINE__, NULL, __VA_ARGS__)
#define log_error(...) migi_log_opt(Log_Error, __FILE__, __LINE__, NULL, __VA_ARGS__)

#endif // MIGI_CORE_H

#ifndef MIGI_MATH_H
#define MIGI_MATH_H

// General math functions and constants

#include <stdint.h>
#include <stdbool.h>
#include <math.h>


// These constants are not part of the C standard (not even e and pi!)
// so its best to just define them in one place manually

#define E        2.71828182845904523536   // lim(n -> inf) [ (1 + 1/n)^n ]
#define PI       3.14159265358979323846   // ln(-1)/i
#define TAU      6.28318530717958647693   // 2*pi
#define PHI      1.61803398874989484820   // the spin itself
#define SQRT2    1.41421356237309504880   // sqrt(2)
#define LOG2E    1.44269504088896340736   // log2(e)
#define LOG10E   0.434294481903251827651  // log10(e)
#define LN2      0.693147180559945309417  // ln(2)
#define LN10     2.30258509299404568402   // ln(10)


#define min_of(a, b) ((a) < (b)? (a): (b))
#define max_of(a, b) ((a) > (b)? (a): (b))
#define between(value, start, end) ((start) <= (value) && (value) <= (end))

// Ensure value is clamped at the top or bottom
// Simply min/max by another name but useful in context
#define clamp_top(a, b) min_of((a), (b))
#define clamp_bottom(a, b) max_of((a), (b))

// Return value if it lies in [low, high], otherwise return the respective end (low or high)
#define clamp(value, low, high) clamp_bottom(clamp_top((value), (high)), (low))

// like modulo but wraps-around to `b - 1` if result is negative
#define remainder(a, b) ((a) - (b) * ((a) / (b)))

#define abs_difference(a, b) ((a) > (b)? (a) - (b): (b) - (a))


// Returns `n` if its already a power of two
static uint64_t next_power_of_two(uint64_t n);

// Return the number of bytes needed to align `value` to the next multiple of `align_to`
// align_up_pow2_amt(9, 8) = 7 [9 + 7 = 16 (next multiple of 8)]
// NOTE: `align_to` should be a power of 2
static uint64_t align_up_pow2_amt(uint64_t value, uint64_t align_to);

// Return the number of bytes needed to align `value` to the previous multiple of `align_to`
// align_down_pow2_amt(21, 8) = 5 [21 - 5 = 16 (prev multiple of 8)]
// NOTE: `align_to` should be a power of 2
static uint64_t align_down_pow2_amt(uint64_t value, uint64_t align_to);

// Align up `value` to the next multiple of `align_to`
// Returns `value` if it is already aligned
// align_up_pow2(9, 8) = 16 [next multiple of 8]
// NOTE: `align_to` should be a power of 2
static uint64_t align_up_pow2(uint64_t value, uint64_t align_to);

// Align down `value` to the previous multiple of `align_to`
// Returns `value` if it is already aligned
// align_down_pow2(21, 8) = 16 [prev multiple of 8]
// NOTE: `align_to` should be a power of 2
static uint64_t align_down_pow2(uint64_t value, uint64_t align_to);

// Rotate `x` by `k` (x <<< k)
static uint64_t rotate_left(const uint64_t x, int k);

// Calculates log2 in constant time
// NOTE: `value` must be greater than 0
static int log2_64(uint64_t value);
static int log2_32(uint32_t value);

// Relative and absolute Tolerances for isclose
typedef struct {
    double rel_tol; // defaults to 1e-9
    double abs_tol; // defaults to 0.0
} IsCloseOpt;

// Checks whether two doubles are almost equal
static bool isclose_opt(double a, double b, IsCloseOpt opt);

// Default values
#define isclose(a, b, ...) isclose_opt((a), (b), \
    (IsCloseOpt){ .rel_tol = 1e-9, .abs_tol = 0.0, __VA_ARGS__ })



static uint64_t next_power_of_two(uint64_t n) {
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    n++;
    return n;
}


static uint64_t align_up_pow2_amt(uint64_t value, uint64_t align_to) {
    return -value & (align_to - 1);
}

static uint64_t align_down_pow2_amt(uint64_t value, uint64_t align_to) {
    return value & (align_to - 1);
}

static uint64_t align_up_pow2(uint64_t value, uint64_t align_to) {
    return value + align_up_pow2_amt(value, align_to);
}

static uint64_t align_down_pow2(uint64_t value, uint64_t align_to) {
    return value - align_down_pow2_amt(value, align_to);
}

// From: https://docs.python.org/3/whatsnew/3.5.html#pep-485-a-function-for-testing-approximate-equality
static bool isclose_opt(double a, double b, IsCloseOpt opt) {
    return fabs(a - b) <= max_of(opt.rel_tol * max_of(fabs(a), fabs(b)), opt.abs_tol);
}

static uint64_t rotate_left(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}


// Both log2_64 and log2_32 taken from: https://stackoverflow.com/a/11398748
const int tab64[64] = {
    63,  0, 58,  1, 59, 47, 53,  2,
    60, 39, 48, 27, 54, 33, 42,  3,
    61, 51, 37, 40, 49, 18, 28, 20,
    55, 30, 34, 11, 43, 14, 22,  4,
    62, 57, 46, 52, 38, 26, 32, 41,
    50, 36, 17, 19, 29, 10, 13, 21,
    56, 45, 25, 31, 35, 16,  9, 12,
    44, 24, 15,  8, 23,  7,  6,  5
};

static int log2_64(uint64_t value) {
    value |= value >> 1;
    value |= value >> 2;
    value |= value >> 4;
    value |= value >> 8;
    value |= value >> 16;
    value |= value >> 32;
    return tab64[((uint64_t)((value - (value >> 1))*0x07EDD5E59A4E28C2)) >> 58];
}

const int tab32[32] = {
     0,  9,  1, 10, 13, 21,  2, 29,
    11, 14, 16, 18, 22, 25,  3, 30,
     8, 12, 20, 28, 15, 17, 24,  7,
    19, 27, 23,  6, 26,  5,  4, 31
};

int log2_32 (uint32_t value)
{
    value |= value >> 1;
    value |= value >> 2;
    value |= value >> 4;
    value |= value >> 8;
    value |= value >> 16;
    return tab32[(uint32_t)(value*0x07C4ACDD) >> 27];
}

#endif // ifndef MIGI_MATH_H

#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

// Returns current timestamp in nanoseconds
// The beginning of the epoch is system-dependant
static uint64_t timer_now();

// Read the CPU timer (rdtsc instruction)
// The resolution of the timer is unspecified, use estimate_cpu_timer_freq for that
static uint64_t timer_now_cpu();

// Sleep until target (in nanoseconds)
// Target must be an absolute time, Eg. sleep_until(timer_nanos() + 1*NS) to sleep 1 sec
// This is done to make the timer much more accurate than regular sleeping
// Returns the current time after waking up
static uint64_t sleep_until(uint64_t target_nanos);

#if OS_WINDOWS

#include <intrin.h>
#include <windows.h>

static uint64_t get_os_timer_freq(void) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return freq.QuadPart;
}

static uint64_t read_os_timer(void) {
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

static uint64_t timer_now() {
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);

    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }

    uint64_t secs  = time.QuadPart / freq.QuadPart;
    uint64_t nanos = (time.QuadPart % freq.QuadPart) * (NS / freq.QuadPart);
    return (secs * NS) + nanos;
}

static uint64_t sleep_until(uint64_t target_nanos) {
    unused(target_nanos);
    todof("implement for windows");
}

#elif OS_LINUX

#include <x86intrin.h>
#include <sys/time.h>
#include <time.h>

static uint64_t get_os_timer_freq(void) {
    return 1000000;
}

static uint64_t read_os_timer(void) {
    struct timeval value;
    gettimeofday(&value, 0);

    uint64_t result = get_os_timer_freq()*(uint64_t)value.tv_sec + (uint64_t)value.tv_usec;
    return result;
}

static uint64_t timer_now() {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec * NS) + now.tv_nsec;
}

// Taken from: https://www.youtube.com/watch?v=rMBtprggzuQ
static uint64_t sleep_until(uint64_t target_nanos) {
    // sleep for target_nanos - 2us
    struct timespec deadline = {
        .tv_sec  = (target_nanos - 2*US) / NS,
        .tv_nsec = (target_nanos - 2*US) % NS,
    };
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, NULL);

    // busy wait the final 2us
    uint64_t last;
    do {
        last = timer_now();
    } while (last < target_nanos);
    return last;
}

#else
#error "Unsupported OS"
#endif

static uint64_t read_cpu_timer(void) {
    return __rdtsc();
}

static uint64_t timer_now_cpu(void) {
    return __rdtsc();
}

static uint64_t estimate_cpu_timer_freq(void) {
    uint64_t milliseconds_to_wait = 100;
    uint64_t os_freq = get_os_timer_freq();

    uint64_t cpu_start = read_cpu_timer();
    uint64_t os_start = read_os_timer();
    uint64_t os_end = 0;
    uint64_t os_elapsed = 0;
    uint64_t os_wait_time = os_freq * milliseconds_to_wait / 1000;
    while(os_elapsed < os_wait_time) {
        os_end = read_os_timer();
        os_elapsed = os_end - os_start;
    }

    uint64_t cpu_end = read_cpu_timer();
    uint64_t cpu_elapsed = cpu_end - cpu_start;

    uint64_t cpu_freq = 0;
    if(os_elapsed) {
        cpu_freq = os_freq * cpu_elapsed / os_elapsed;
    }

    return cpu_freq;
}


#endif // ! TIMING_H


// TODO: needs some modifications to bring it up to the current standards
// TODO: add a `end_profiling` function which simply clears
// the timestamp state and returns them without printing anything
// TODO: doesnt compile on windows msvc

#ifndef PROFILER_H
#define PROFILER_H

static void begin_profiling();
static void end_profiling_and_print_stats();

#include <stdio.h>
#include <inttypes.h>
#include <string.h>


#define MAX_TIMESTAMPS 4096

typedef struct {
    uint64_t bytes_count;
    uint64_t start_time;
    uint64_t elapsed_inclusive;
    uint64_t elapsed_exclusive;
    uint64_t hits;
    const char *name;
} ProfilerTimestamp;

typedef struct {
    ProfilerTimestamp timestamps[MAX_TIMESTAMPS];
    uint64_t start_time;
    uint64_t end_time;
} Profiler;

static Profiler global_profiler = {0};
static uint64_t global_parent_index = 0;

#if !COMPILER_GCC_OR_CLANG
    #pragma message("profiler.h: This compiler is not supported as there is no __attribute__(cleanup)")
#endif

#if defined(ENABLE_PROFILING) && COMPILER_GCC_OR_CLANG

typedef struct {
    uint64_t start_time;
    uint64_t elapsed_inclusive;
    uint64_t timestamp_index;
    uint64_t timestamp_parent_index;
    const char *name;
} ProfilerTimestampTemp;


static ProfilerTimestampTemp start_block(uint64_t index, const char *name, uint64_t bytes_count) {
    ProfilerTimestampTemp tp = {
        .elapsed_inclusive = global_profiler.timestamps[index].elapsed_inclusive,
        .timestamp_index = index,
        .timestamp_parent_index = global_parent_index,
        .name = name
    };
    global_profiler.timestamps[index].bytes_count = bytes_count;
    global_parent_index = tp.timestamp_index;
    tp.start_time = read_cpu_timer();
    return tp;
}

static void end_block(ProfilerTimestampTemp *tp) {
    uint64_t elapsed = read_cpu_timer() - tp->start_time;
    ProfilerTimestamp *saved_ts = &global_profiler.timestamps[tp->timestamp_index];

    saved_ts->elapsed_inclusive = tp->elapsed_inclusive + elapsed;
    saved_ts->elapsed_exclusive += elapsed;
    global_profiler.timestamps[tp->timestamp_parent_index].elapsed_exclusive -= elapsed;

    saved_ts->hits += 1;
    saved_ts->name = tp->name;
    global_parent_index = tp->timestamp_parent_index;
}

#define CONCAT_INNER(a, b) a##b
#define CONCAT(a, b) CONCAT_INNER(a, b)

#define TIME_BANDWIDTH(name, bytes) \
    __attribute__((cleanup(end_block))) ProfilerTimestampTemp CONCAT(PROFILER_TIMESTAMP_, __LINE__) = start_block(__COUNTER__ + 1, (name), (bytes))

#define TIME_BLOCK(name) TIME_BANDWIDTH((name), 0)
#define TIME_FUNCTION TIME_BLOCK(__func__)
#define TIME_FUNCTION_BANDWIDTH(size) TIME_BANDWIDTH(__func__, (size))

#define EMPTY()
#define DEFER(...) __VA_ARGS__ EMPTY()
#define EVAL(...) __VA_ARGS__

#define PROFILER_END static_assert(EVAL(DEFER(__COUNTER__)) < MAX_TIMESTAMPS, "More timestamps were added than allowed. Either increase MAX_TIMESTAMPS or reduce profile points")

static void print_timestamps(uint64_t total, uint64_t cpu_freq) {
    for (size_t i = 1; i < MAX_TIMESTAMPS; i++) {
        ProfilerTimestamp ts = global_profiler.timestamps[i];
        if (ts.elapsed_inclusive) {
            printf("%s [%"PRIu64"]: %"PRIu64" (%.2f%%",
                   ts.name, ts.hits,
                   ts.elapsed_exclusive,
                   (double)ts.elapsed_exclusive/(double)total * 100);
            if (ts.elapsed_inclusive != ts.elapsed_exclusive) {
                printf(", %.2f%% w/children)", (double)ts.elapsed_inclusive/(double)total * 100);
            } else {
                putchar(')');
            }
            if (ts.bytes_count) {
                double bytes_count_mb = (double)ts.bytes_count/(1024.0*1024.0);
                double elapsed_seconds = (double)ts.elapsed_inclusive / (double)cpu_freq;
                double throughput_gbps = (double)ts.bytes_count / (1024.0*1024.0*1024.0*elapsed_seconds);
                printf(" (%.3fMB at %.2f GB/s)", bytes_count_mb, throughput_gbps);
            }
            putchar('\n');
        }
    }
}


#else

#define TIME_FUNCTION
#define TIME_FUNCTION_BANDWIDTH(size)
#define TIME_BLOCK(...)
#define print_timestamps(...)
#define PROFILER_END

#endif  // ENABLE_PROFILING


static void begin_profiling() {
    // Reset previous recordings
    memset(&global_profiler, 0, sizeof(global_profiler));
    memset(&global_profiler.timestamps, 0, sizeof(*global_profiler.timestamps)*MAX_TIMESTAMPS);
    global_parent_index = 0;

    global_profiler.start_time = read_cpu_timer();
}

static void end_profiling_and_print_stats() {
    global_profiler.end_time = read_cpu_timer();
    uint64_t total = global_profiler.end_time - global_profiler.start_time;

    uint64_t cpu_freq = estimate_cpu_timer_freq();
    if (cpu_freq) {
        double total_time = (double)total/(double)cpu_freq;
        if (total_time < 1) {
            printf("Total Time: %.4fms\n", 1000.0 * total_time);
        } else {
            printf("Total Time: %.4fs\n", total_time);
        }
    }
    print_timestamps(total, cpu_freq);
}


#endif // PROFILER_H


#ifndef MIGI_MEMORY_H
#define MIGI_MEMORY_H

#include <stddef.h>
#include <stdio.h>

#if OS_WINDOWS
    #include <windows.h>
#endif


#define align_up_page_size(n) (align_up_pow2((n), memory_page_size()))
#define align_down_page_size(n) (align_down_pow2((n), memory_page_size()))

static size_t memory_page_size();
static void *memory_reserve(size_t size);
static void memory_release(void *mem, size_t size);

// NOTE: memory_commit and memory_decommit must be passed in addresses aligned to the OS page boundary
static void *memory_commit(void *mem, size_t size);
static void memory_decommit(void *mem, size_t size);
static void *memory_alloc(size_t size);

#if OS_WINDOWS

static size_t memory_page_size() {
    SYSTEM_INFO info = {0};
    GetSystemInfo(&info);
    return info.dwPageSize;
}

static void *memory_reserve(size_t size) {
    TIME_FUNCTION;
    void *mem = VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS);
    assertf(mem != NULL, "%s: failed to map memory: %ld", __func__, GetLastError());
    return mem;
}

static void memory_release(void *mem, size_t size) {
    TIME_FUNCTION;
    // not needed by VirtualFree
    (void)size;
    BOOL ret = VirtualFree(mem, 0, MEM_RELEASE);
    assertf(ret != 0, "%s: failed to unmap memory: %ld", __func__, GetLastError());
}

static void *memory_commit(void *mem, size_t size) {
    void *committed_mem = VirtualAlloc(mem, size, MEM_COMMIT, PAGE_READWRITE);
    assertf(committed_mem != NULL, "%s: failed to commit memory: %ld", __func__, GetLastError());
    return committed_mem;
}

static void memory_decommit(void *mem, size_t size) {
    TIME_FUNCTION;
    // VirtualFree has special case behaviour for `size` = 0 and fails
    // if that case is not met with `487: Attempt to access invalid address.`
    if (size == 0) return;
    BOOL ret = VirtualFree(mem, size, MEM_DECOMMIT);
    assertf(ret != 0, "%s: failed to decommit memory: %ld", __func__, GetLastError());
}

static void *memory_alloc(size_t size) {
    TIME_FUNCTION;
    void *mem = VirtualAlloc(NULL, size, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE);
    assertf(mem != NULL, "%s: failed to allocate memory: %ld", __func__, GetLastError());
    return mem;
}

#else

#include <unistd.h>
#include <sys/mman.h>
#include <errno.h>

static size_t memory_page_size() {
    return getpagesize();
}

static void *memory_reserve(size_t size) {
    TIME_FUNCTION;
    void *mem = mmap(0, size, PROT_NONE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    avow(mem != MAP_FAILED, "%s: failed to map memory: %s", __func__, strerror(errno));
    return mem;
}

static void memory_release(void *mem, size_t size) {
    TIME_FUNCTION;
    int ret = munmap(mem, size);
    avow(ret != -1, "%s: failed to unmap memory: %s", __func__, strerror(errno));
}

static void *memory_commit(void *mem, size_t size) {
    TIME_FUNCTION;
    int ret = mprotect(mem, size, PROT_READ|PROT_WRITE);
    avow(ret != -1, "%s: failed to commit memory: %s", __func__, strerror(errno));
    return mem;
}

static void memory_decommit(void *mem, size_t size) {
    TIME_FUNCTION;
    madvise(mem, size, MADV_DONTNEED);
    int ret = mprotect(mem, size, PROT_NONE);
    avow(ret != -1, "%s: failed to decommit memory: %s", __func__, strerror(errno));
}

static void *memory_alloc(size_t size) {
    TIME_FUNCTION;
    void *mem = mmap(0, size, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    avow(mem != MAP_FAILED, "%s: failed to decommit memory: %s", __func__, strerror(errno));
    return mem;
}


#endif
#endif // MIGI_MEMORY_H

#ifndef MIGI_ARENA_H
#define MIGI_ARENA_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>


// TODO: Add a memory debugger mode which puts blocks of poisoned regions between each allocation to catch overflows
// The only issue is that it should be configurable on a per allocation basis, since certain functions (eg. sb_push)
// expect the arena to allocate back to back regions

// Use malloc/free instead of OS memory mapping
#ifdef ARENA_USE_MALLOC
    #include <stdlib.h>
    #define arena__reserve(size)        (malloc((size)))
    #define arena__commit(mem, size)    (unused((mem)), unused((size)))
    #define arena__decommit(mem, size)  (unused((mem)), unused((size)))
    #define arena__release(mem, size)   (free((mem)))

    // NOTE: On GCC/Clang, `align_of(max_align_t)` is 16 (probably due
    // to `long double`), however MSVC doesnt define max_align_t, but the
    // maximum possible alignment is 8 (due to `double`).
    // 16 is a good default regardless as it supports everything, and
    // malloc aligns to 16 bit boundaries as well.
    #define arena__alignment() (16)
#else
    #define arena__reserve(size)        memory_reserve(size)
    #define arena__commit(mem, size)    memory_commit(mem, size)
    #define arena__decommit(mem, size)  memory_decommit(mem, size)
    #define arena__release(mem, size)   memory_release(mem, size)
    #define arena__alignment()          memory_page_size()
#endif

#ifndef ARENA_DEFAULT_RESERVE_SIZE
    #define ARENA_DEFAULT_RESERVE_SIZE 256*MB
#endif

#ifndef ARENA_DEFAULT_COMMIT_SIZE
    #define ARENA_DEFAULT_COMMIT_SIZE 1*MB
#endif


// NOTE: The default type is Linear
typedef enum {
    Arena_Linear = 0,
    Arena_Chained,
    Arena_Static,
} ArenaType;

typedef struct Arena Arena;
struct Arena {
    ArenaType type;

    size_t position;
    size_t committed;
    size_t reserved;

    size_t commit_size;
    size_t reserve_size;

    Arena *prev;
    Arena *current;
    byte data[];
};

typedef struct {
    size_t commit_size;
    size_t reserve_size;
    size_t type;
} ArenaOptions;

typedef struct {
    Arena *arena;
    Arena *current;
    size_t position;
} Temp;

#define arena_init(...)                             \
    arena__init((ArenaOptions){                     \
        .commit_size = ARENA_DEFAULT_COMMIT_SIZE,   \
        .reserve_size = ARENA_DEFAULT_RESERVE_SIZE, \
        .type = Arena_Linear,                       \
        __VA_ARGS__                                 \
    }, NULL, 0)

static Arena *arena_init_static(void *backing_buffer, size_t backing_buffer_size);
static void arena_free(Arena *arena);

#define arena_new(arena, type) \
    (type *)arena_push_bytes_opt((arena), sizeof(type), align_of(type), (ArenaPushOpt){ .zeroed=true })

#define arena_push(arena, type, length, ...) \
    (type *)arena_push_bytes_opt((arena), (length)*sizeof(type), align_of(type), (ArenaPushOpt){ .zeroed=true, __VA_ARGS__})

#define arena_push_bytes(arena, size, align, ...) \
    arena_push_bytes_opt((arena), (size), (align), (ArenaPushOpt){ .zeroed=true, __VA_ARGS__})

#define arena_pop(arena, type, length) \
    arena_pop_bytes((arena), (length)*sizeof(type));


typedef struct {
    bool zeroed;
} ArenaPushOpt;

static void *arena_push_bytes_opt(Arena *arena, size_t size, size_t align, ArenaPushOpt opt);
static void arena_pop_bytes(Arena *arena, size_t size);

#define arena_realloc(arena, type, old, old_length, new_length) \
    (type *)arena_realloc_bytes((arena), (old), (old_length)*sizeof(type), (new_length)*sizeof(type), align_of(type))

static void *arena_realloc_bytes(Arena *arena, void *old, size_t old_size, size_t new_size, size_t align);

#define arena_copy(arena, type, mem, length) \
    (type *)arena_copy_bytes((arena), (void *)(mem), (length)*sizeof(type), align_of(type))

static void *arena_copy_bytes(Arena *arena, void *mem, size_t size, size_t align);

static void arena_reset(Arena *arena);

static Temp arena_save(Arena *arena);
static void arena_rewind(Temp checkpoint);

// Create a temporary region within the arena
// NOTE: Using `break` will return early without rewinding the checkpoint
// Using `continue` will also return early but will rewind the checkpoint
#define arena_region(a, temp)         \
    for (Temp temp = arena_save((a)); \
        temp.arena;                   \
        arena_rewind(temp), temp.arena = NULL)


// Thread local global arenas
// Each is alternated between being the "main" and "temporary" storage
// 2 arenas are enough for most cases
threadvar Arena *MIGI_GLOBAL_TEMP_ARENAS[2] = {0};
static Temp arena_temp_excluding(Arena **conflicts, size_t conflicts_length);
static void arena_temp_release(Temp c);


// Convenience macros
// MSVC doesnt support empty compound literals, so these need to be separate
//
// TODO: this "convenience" macro has a very high chance of shooting you in the 
// foot since you forget about passing in a reference to the arena parameter of the
// current function by always defaulting to using it.
// However the alternative of always writing (NULL, 0) is both annoying and will also
// train you to ignore the arena parameter in the cases where you need to pass it in.
// Think more about what could be done here to make it less error prone
#define arena_temp() arena_temp_excluding(NULL, 0)

#define arena_temp_excl(...)                         \
    arena_temp_excluding((Arena *[]){ __VA_ARGS__ }, \
        sizeof((Arena *[]){ __VA_ARGS__ }) / sizeof(Arena *))


static Arena *arena__init(ArenaOptions opt, void *backing_buffer, size_t backing_buffer_size) {
    byte *mem = backing_buffer;
    size_t reserved = backing_buffer_size;
    size_t committed = backing_buffer_size;
    size_t reserve_size = backing_buffer_size;
    size_t commit_size = backing_buffer_size;

    // backing buffer was not provided
    if (!mem) {
        // align to page size or max_align_t if using malloc
        size_t align = arena__alignment();
        reserve_size = align_up_pow2(opt.reserve_size, align);
        // commit_size must not be greater than reserve_size
        commit_size = clamp_top(align_up_pow2(opt.commit_size, align), reserve_size);

        mem = arena__reserve(reserve_size);
        reserved = reserve_size;
        arena__commit(mem, commit_size);
        memory_poison(mem + sizeof(Arena), commit_size - sizeof(Arena));
        committed = commit_size;
    }

    // ensures that the contents are always aligned properly (64 should always be aligned)
    static_assert(sizeof(Arena) == 64, "arena header size should be 64 bytes");
    assertf(committed >= sizeof(Arena), "arena header must fit within allocation");

    // plant the header at the beginning of the allocation
    Arena *arena = (Arena *)mem;
    arena->current = arena;
    arena->position = sizeof(Arena);
    arena->prev = NULL;

    arena->reserved = reserved;
    arena->committed = committed;

    // TODO: Change the default reserve sizes depending on if the arena is chained or linear.
    arena->commit_size  = commit_size;
    arena->reserve_size = reserve_size;

    arena->type = opt.type;
    return arena;
}

static Arena *arena_init_static(void *backing_buffer, size_t backing_buffer_size) {
    return arena__init((ArenaOptions){.type = Arena_Static}, backing_buffer, backing_buffer_size);
}

static void *arena_push_bytes_opt(Arena *arena, size_t size, size_t align, ArenaPushOpt opt) {
    Arena *current = arena->current;
    size_t alloc_start = align_up_pow2(current->position, align);
    size_t alloc_end = alloc_start + size;

    // allocate new block for chained arena if it doesn't fit
    if (current->type == Arena_Chained && alloc_end > current->reserved) {
        // increase the reservation if the allocation size is bigger
        size_t commit_size = current->commit_size;
        size_t reserve_size = current->reserve_size;
        size_t effective_size = sizeof(Arena) + size;
        if (effective_size > reserve_size) {
            reserve_size = align_up_pow2(effective_size, align);
            commit_size = align_up_pow2(effective_size, align);
        }
        Arena *next = arena__init((ArenaOptions){
            .commit_size = commit_size,
            .reserve_size = reserve_size,
            .type = current->type
        }, NULL, 0);
        next->prev = current;
        current = next;
        arena->current = current;

        // update allocation offsets for the new block
        alloc_start = align_up_pow2(current->position, align);
        alloc_end = alloc_start + size;
    }

    bool committed = false;
    // commit memory if needed
    if (current->type != Arena_Static && alloc_end > current->committed) {
        size_t new_committed = clamp_top(align_up_pow2(alloc_end, current->commit_size), current->reserved);
        arena__commit((byte *)current + current->committed, new_committed - current->committed);
        committed = true;
        current->committed = new_committed;
        memory_poison((byte *)current + current->position, current->committed - current->position);
    }
    avow(alloc_end <= current->reserved, "%s: out of memory", __func__);

    byte *mem = (byte *)current + alloc_start;
    memory_unpoison(mem, size);

#ifndef ARENA_USE_MALLOC
    // If memory was just committed the OS has already cleared it,
    // so there is no need to clear it again
    if (opt.zeroed && !committed) mem_clear_array(mem, size);
#else
    // Commit operation in malloc mode doesnt do anything,
    // so the memory must always be cleared unless zeroed is false
    unused(committed);
    if (opt.zeroed) mem_clear_array(mem, size);
#endif

    current->position = alloc_end;
    return mem;
}

static void *arena_copy_bytes(Arena *arena, void *mem, size_t size, size_t align) {
    if (!mem) {
        return arena_push_bytes_opt(arena, size, align, (ArenaPushOpt){.zeroed=true});
    }
    return memcpy(arena_push_bytes_opt(arena, size, align, (ArenaPushOpt){.zeroed=false}), mem, size);
}

// TODO: try adding a arena_pop_to_bytes which pops to a certain index
// from the beginning of the arena
static void arena_pop_bytes(Arena *arena, size_t size) {
    Arena *current = arena->current;
    if (current->type == Arena_Chained) {
        while (current->prev && size + sizeof(Arena) >= current->position) {
            size = size + sizeof(Arena) - current->position;

            Arena *temp = current;
            current = current->prev;
            arena__release(temp, temp->reserved);
        }
        arena->current = current;
    }

    // account for overflow during pop
    size_t new_position = current->position - size;
    new_position = clamp(new_position, sizeof(Arena), current->position);

    // decommit excess region
    if (current->type != Arena_Static) {
        size_t new_committed = align_up_pow2(new_position, current->commit_size);
        arena__decommit((byte *)current + new_committed, current->committed - new_committed);
        current->committed = new_committed;
    }
    memory_poison((byte *)current + new_position, current->position - new_position);
    current->position = new_position;
}

static void *arena_realloc_bytes(Arena *arena, void *old, size_t old_size, size_t new_size, size_t align) {
    // behave like arena_push_bytes if old doesnt exist
    if (old == NULL || old_size == 0) return arena_push_bytes_opt(arena, new_size, align, (ArenaPushOpt){.zeroed=true});
    if (new_size <= old_size) return old;

    Arena *current = arena->current;
    // extend previous allocation if it was the same as `old`
    // TODO: maybe see if there are other ways to do this, since comparing the pointers 
    // after adding new_size may potentially overflow the LHS and lead to UB
    if (old_size <= current->position) {
        size_t old_offset = current->position - old_size;
        if ((byte *)current + old_offset == old && old_offset + new_size <= current->reserved) {
            current->position += new_size - old_size;

            if (current->position > current->committed) {
                size_t new_committed = align_up_pow2(current->position, current->commit_size);
                arena__commit((byte *)current + current->committed, new_committed - current->committed);
                current->committed = new_committed;
            }
            return old;
        }
    }
    return memcpy(arena_push_bytes_opt(arena, new_size, align, (ArenaPushOpt){.zeroed=false}), old, old_size);
}

// TODO: Should this poison the memory as well? If so then functions like
// sb_to_str shouldnt actually reset the underlying arena, as that would make
// the resulting string unusable. But maybe resetting the arena shouldnt have
// been done implicitly in the first place.
static void arena_reset(Arena *arena) {
    Arena *current = arena->current;
    while (current->prev) {
        Arena *temp = current;
        current = current->prev;
        arena__release(temp, temp->reserved);
    }
    current->position = sizeof(Arena);
    arena->current = current;
}

static void arena_free(Arena *arena) {
    Arena *current = arena->current;
    // no need to free the static arena as the buffer was provided by the user
    if (current->type == Arena_Static) {
        memory_unpoison((byte *)current, current->reserved);
        mem_clear_array((byte *)current, current->reserved);
    } else {
        while (current) {
            Arena *temp = current;
            current = current->prev;
            // NOTE: If the memory is not unpoisoned before being released,
            // then ASan still thinks it owns the memory, and if it is later
            // mapped to some other process (most likely the C runtime itself
            // during cleanup/shutdown), it will trip up ASan.
            memory_unpoison(temp, temp->reserved);
            arena__release(temp, temp->reserved);
        }
    }
}

static Temp arena_save(Arena *arena) {
    return (Temp) {
        .arena = arena,
        .current = arena->current,
        .position = arena->current->position
    };
}

// TODO: this should poison the memory after rewinding
static void arena_rewind(Temp tmp) {
    // TODO: assert that the current position is after the temp's
    assert(tmp.arena);
    assert(tmp.current);

    Arena *current = tmp.arena->current;
    // newer blocks may need to be freed for chained arenas
    while (current && current != tmp.current) {
        Arena *temp = current;
        current = current->prev;
        arena__release(temp, temp->reserved);
    }
    tmp.arena->current = current;

    size_t new_position = tmp.position;
    // decommit excess region
    if (current->type != Arena_Static) {
        size_t new_committed = align_up_pow2(new_position, current->commit_size);
        arena__decommit((byte *)current + new_committed, current->committed - new_committed);
        current->committed = new_committed;
    }
    current->position = new_position;
}


static Temp arena_temp_excluding(Arena **conflicts, size_t conflicts_length) {
    int64_t index = -1;
    for (int64_t i = 0; i < (int64_t)array_len(MIGI_GLOBAL_TEMP_ARENAS); i++) {
        bool has_conflict = false;
        for (size_t j = 0; j < conflicts_length; j++) {
            if (MIGI_GLOBAL_TEMP_ARENAS[i] == conflicts[j]) {
                has_conflict = true;
                break;
            }
        }
        if (!has_conflict) {
            index = i;
            break;
        }
    }

    if (index == -1) {
        return (Temp){0};
    }

    Arena **selected = &MIGI_GLOBAL_TEMP_ARENAS[index];
    if (!*selected) {
        *selected = arena_init();
    }

    return arena_save(*selected);
}


static void arena_temp_release(Temp t) {
    arena_rewind(t);
}

#endif // MIGI_ARENA_H

#ifndef MIGI_STRING_H
#define MIGI_STRING_H

#include <float.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// NOTE: Cannot use S macro here since compound literals are apparently not constants on MSVC
const Str ASCII_WHITESPACES = {.data = " \n\r\t\v\f", .length = 6};

// The range is end exclusive
static Str str_from_range(char *start, char *end);

static Str str_from_cstr(const char *cstr);
static char *str_to_cstr(Arena *arena, Str str);

static Str str_copy(Arena *arena, Str str);

// "StringBuilder at home"
// Concatenates `tail` to the end of `head` if that was the last allocation,
// otherwise copies both `head` and `tail` to a new continuous allocation.
// Returns the concatenated string, so it can be chained.
static Str str_cat(Arena *arena, Str head, Str tail);

typedef enum {
    Eq_IgnoreCase = bit(0),
} StrEqOpt;

static bool str_eq_opt(Str a, Str b, StrEqOpt flags);
#define str_eq(a, b) str_eq_opt((a), (b), 0)
static bool str_eq_cstr(Str a, const char *b, StrEqOpt flags);

// Returns a negative number if a < b, a positive number if a > b, and 0 if equal
static int str_cmp(Str a, Str b, StrEqOpt flags);

// Check if string matches any element of an array
// NOTE: __VA_ARGS__ cannot be empty in str_eq_any for msvc compatibility
bool str_eq_any_span(Str to_match, StrSpan matches);
#define str_eq_any(to_match, ...) \
    str_eq_any_span((to_match), span(Str, StrSpan, __VA_ARGS__))


// Slice string into [start, end) (exclusive range)
// Out of bounds accesses are clamped to the length of the string itself
// The above property holds true for the following 4 functions as well
static Str str_slice(Str str, size_t start, size_t end);

// Skip `amount` characters from beginning of string
// str_skip("abcde", 2) => "cde"
static Str str_skip(Str str, size_t amount);

// Take `amount` characters from beginning of string
// str_take("abcde", 2) => "ab"
static Str str_take(Str str, size_t amount);

// Drop `amount` characters from end of string
// str_drop("abcde", 2) => "abc"
static Str str_drop(Str str, size_t amount);

// TODO: find where this can be used

// Lift `amount` characters from end of string
// str_lift("abcde", 2) => "de"
static Str str_lift(Str str, size_t amount);


// Advance `str` by `amount` characters.
// Returns the cut off portion of `str`.
// Str str = S("string")
// str_advance(&str, 3) => S("str"), `str` becomes S("ing")
static Str str_advance(Str *str, size_t amount);


typedef enum {
    Find_Reverse         = bit(0),      // Returns the last match
    Find_IgnoreCase      = bit(1),
    Find_Any             = bit(2),      // Search for each character in needle separately
} StrFindOpt;

// Find `needle` within `haystack`
// NOTE: Failure to find returns 1 past the last index searched
// For forwards it is `haystack.length`
// For reverse it is `-1`
static int64_t str_find_opt(Str haystack, Str needle, StrFindOpt flags);
#define str_find(haystack, needle) str_find_opt((haystack), (needle), 0)

// Returns index of `suffix` in `str`, -1 if not found
static int64_t str_find_suffix(Str str, Str suffix);

static bool str_starts_with(Str str, Str prefix);
static bool str_ends_with(Str str, Str suffix);

// Slice off the prefix from the string if it exists
static Str str_chop_prefix(Str str, Str prefix);

// Slice off the suffix from the string if it exists
static Str str_chop_suffix(Str str, Str suffix);


// Function type for str_skip_while_ functions
// Gets passed in a character of the string and an optional `void *data`
typedef bool (str_skip_while_func) (char ch, void *data);

typedef enum {
    SkipWhile_Reverse = bit(0),
} SkipWhileOpt;

// Skips characters from start (or end) of string as long as the passed in function returns true
// The `data` argument is passed into the `skip_char` function to emulate a closure
static Str str_skip_while(Str str, str_skip_while_func *func, void *data, SkipWhileOpt flags);

// Skips from start of string as long as one of the elements of `chars` are present
static Str str_skip_chars(Str str, Str chars, SkipWhileOpt flags);

static Str str_trim(Str str);
static Str str_trim_left(Str str);
static Str str_trim_right(Str str);

#define char_is_upper(ch) between((ch), 'A', 'Z')
#define char_is_lower(ch) between((ch), 'a', 'z')
char char_to_upper(char ch);
char char_to_lower(char ch);

static bool str_is_lower(Str str);
static bool str_is_upper(Str str);
static Str str_to_lower(Arena *arena, Str str);
static Str str_to_upper(Arena *arena, Str str);
static Str str_to_lower_inplace(Str *str);
static Str str_to_upper_inplace(Str *str);
static Str str_reverse(Arena *arena, Str str);
static Str str_replace(Arena *arena, Str str, Str find, Str replace_with);

typedef struct {
    Str head;
    Str tail;
    bool found;
} StrCut;

typedef enum {
    // Start search from the end instead
    Cut_Reverse   = bit(0),

    // Splits up to the first occurrence of any of the characters of delimiter
    // Always returns the nearest match if multiple characters are found
    // Eg: str_split_chars_next("a+-b", "-+") will return "a", then "", and finally "b"
    Cut_Any   = bit(1),
} StrCutOpt;

// Cuts string into `head` and `tail` by splitting at the first occurence of `cut_at`
// If both `str` and `cut_at` are empty, then cut is still considered as `found`
// `head` contains `str` when no split is `found`
static StrCut str_cut_opt(Str str, Str cut_at, StrCutOpt flags);
#define str_cut(str, delim) str_cut_opt((str), (delim), 0)


// Loop through each split, (accessed by `cut.split`) of repeated `str_cut`s
// until there are no more matches
// TODO: rename split to str
#define strcut_foreach_opt(str, delim, flags, cut)                   \
    for (struct { StrCut _cut; int _count; Str split; }              \
        cut = {str_cut_opt((str), (delim), (flags)), 0, {0}};        \
        cut.split = cut._cut.head, cut._count < 1;                   \
        cut._cut.found                                               \
            ? cut._cut = str_cut_opt(cut._cut.tail, delim, flags), 0 \
            : cut._count++)

#define strcut_foreach(str, delim, cut) strcut_foreach_opt((str), (delim), 0, (cut))

static uint64_t str_hash_fnv(Str string, uint64_t seed);
static uint64_t str_hash(Str string);

// Create formatted string on an arena
migi_printf_format(2, 3) static Str strf(Arena *arena, const char *fmt, ...);

// Helper function for string formatting
static Str str__format(Arena *arena, const char *fmt, va_list args);


// Parse i64 from string
static bool i64_from_str_ex(Str string, int64_t *result);
// Convenience function that returns 0 on parse error
static int64_t i64_from_str(Str string);




static Str str_from_range(char *start, char *end) {
    return str_from(start, end - start);
}

static Str str_from_cstr(const char *cstr) {
    size_t length = (cstr == NULL)? 0: strlen(cstr);
    return str_from((char *)cstr, length);
}

static char *str_to_cstr(Arena *arena, Str str) {
    char *cstr = arena_push(arena, char, str.length + 1, .zeroed=false);
    if (str.data) {
        memcpy(cstr, str.data, str.length);
    }
    cstr[str.length] = 0;
    return cstr;
}


static Str str_copy(Arena *arena, Str str) {
    return str_from(arena_copy(arena, char, str.data, str.length), str.length);
}

static Str str_cat(Arena *arena, Str head, Str tail) {
    Arena *current = arena->current;
    if ((byte *)current + current->position != (byte *)head.data + head.length) {
        head = str_copy(arena, head);
    }
    head.length += str_copy(arena, tail).length;
    return head;
}

char char_to_upper(char ch) {
    if (between(ch, 'a', 'z')) ch -= ('a' - 'A');
    return ch;
}

char char_to_lower(char ch) {
    if (between(ch, 'A', 'Z')) ch += ('a' - 'A');
    return ch;
}

static bool str_eq_opt(Str a, Str b, StrEqOpt flags) {
    if (a.length != b.length) return false;

    // Prevents using memcmp with potentially NULL pointers
    if (a.length == 0) return true;

    if (!(flags & Eq_IgnoreCase)) return mem_eq_array(a.data, b.data, a.length);

    for (size_t i = 0; i < a.length; i++) {
        if (char_to_lower(a.data[i]) != char_to_lower(b.data[i])) return false;
    }
    return true;
}

// TODO: can the logic be simplified further?
// Since Ordering is an int, the value itself doesnt matter
static int str_cmp(Str a, Str b, StrEqOpt flags) {
    // Prevents using memcmp with NULL pointers
    if ( a.data && !b.data)  return Ordering_Gt;
    if (!a.data &&  b.data)  return Ordering_Lt;
    if (!a.data && !b.data)  return Ordering_Eq;

    // TODO: should this be called StrEq_IgnoreCase instead?
    if (!(flags & Eq_IgnoreCase)) {
        if (a.length == b.length) return memcmp(a.data, b.data, a.length);
    }

    for (size_t i = 0; i < min_of(a.length, b.length); i++) {
        char a_char, b_char;
        if (flags & Eq_IgnoreCase) {
            a_char = char_to_lower(a.data[i]);
            b_char = char_to_lower(b.data[i]);
        } else {
            a_char = a.data[i];
            b_char = b.data[i];
        }

        if (a_char > b_char) {
            return Ordering_Gt;
        } else if (a_char < b_char) {
            return Ordering_Lt;
        }
    }

    if (a.length > b.length) return Ordering_Gt;
    if (a.length < b.length) return Ordering_Lt;
    return Ordering_Eq;
}

static bool str_eq_cstr(Str a, const char *b, StrEqOpt flags) {
    return str_eq_opt(a, str_from_cstr(b), flags);
}

bool str_eq_any_span(Str to_match, StrSpan matches) {
    for (size_t i = 0; i < matches.length; i++) {
        if (str_eq(to_match, matches.data[i])) {
            return true;
        }
    }
    return false;
}

static bool str__eq_ignore_case(const char *a, const char *b, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (char_to_upper(a[i]) != char_to_upper(b[i])) {
            return false;
        }
    }
    return true;
}

static int64_t str_find_opt(Str haystack, Str needle, StrFindOpt flags) {
    if (needle.length == 0 && haystack.length == 0) return 0;

    // TODO: can this be made faster?
    // Currently is very slow for needles bigger than 2 or 3 characters
    if (flags & Find_Any) {
        int64_t first_match = INT64_MAX;
        int64_t last_match = INT64_MIN;
        for (size_t i = 0; i < needle.length; i++) {
            Str ch = str_from(&needle.data[i], 1);
            int64_t index = str_find_opt(haystack, ch, flags & ~Find_Any);
            last_match = max_of(last_match, index);
            first_match = min_of(first_match, index);
        }
        return (flags & Find_Reverse)? last_match: first_match;
    } 

    if (flags & Find_Reverse) {
        int64_t i = haystack.length - needle.length;
        for (; i >= 0; i--) {
            if (flags & Find_IgnoreCase) {
                if (str__eq_ignore_case(haystack.data + i, needle.data, needle.length)) return i;
            } else {
                if (mem_eq_array(haystack.data + i, needle.data, needle.length)) return i;
            }
        }
        return i;
    } else {
        for (int64_t i = 0; i <= (int64_t)haystack.length - (int64_t)needle.length; i++) {
            if (flags & Find_IgnoreCase) {
                if (str__eq_ignore_case(haystack.data + i, needle.data, needle.length)) return i;
            } else {
                if (mem_eq_array(haystack.data + i, needle.data, needle.length)) return i;
            }
        }
        return haystack.length;
    }
}


static Str str_slice(Str str, size_t start, size_t end) {
    start = clamp_top(start, str.length);
    end   = clamp_top(end, str.length);
    Str result = {
        .data   = str.data + start,
        .length = end - start
    };
    assertf(result.length <= str.length, "str_slice: sliced string has greater length, probably due to overflow");
    return result;
}

static Str str_skip(Str str, size_t amount) {
    return str_slice(str, amount, str.length);
}

static Str str_take(Str str, size_t amount) {
    return str_slice(str, 0, amount);
}

static Str str_drop(Str str, size_t amount) {
    return str_slice(str, 0, str.length - amount);
}

static Str str_lift(Str str, size_t amount) {
    return str_slice(str, str.length - amount, str.length);
}

static Str str_advance(Str *str, size_t amount) {
    Str result = str_take(*str, amount);
    *str = str_skip(*str, amount);
    return result;
}

static int64_t str_find_suffix(Str str, Str suffix) {
    if (suffix.length > str.length) return -1;

    size_t start = str.length - suffix.length;
    bool match = str_eq(str_slice(str, start, str.length), suffix);
    if (match) {
        return start;
    } else {
        return -1;
    }
}

static bool str_starts_with(Str str, Str prefix) {
    if (prefix.length > str.length) return false;
    return str_eq(str_slice(str, 0, prefix.length), prefix);
}

static bool str_ends_with(Str str, Str suffix) {
    return str_find_suffix(str, suffix) != -1;
}

static Str str_chop_prefix(Str str, Str prefix) {
    if (!str_starts_with(str, prefix)) {
        return str;
    }
    return str_skip(str, prefix.length);
}

static Str str_chop_suffix(Str str, Str suffix) {
    return str_take(str, str_find_suffix(str, suffix));
}

static Str str_skip_while(Str str, str_skip_while_func *skip_char, void *data, SkipWhileOpt flags) {
    while (str.length > 0) {
        size_t skip_index = (flags & SkipWhile_Reverse)? str.length - 1: 0;
        if (!skip_char(str.data[skip_index], data)) break;

        // Only skip forward if not in reverse mode
        str.data += !(flags & SkipWhile_Reverse);
        str.length--;
    }
    return str;
}

// Special case for `str_skip_while`
// Probably the most common use for skipping in a string
static bool str__is_equal_chars(char ch, void *data) {
    Str chars = *(Str *)data;
    for (size_t i = 0; i < chars.length; i++) {
        if (ch == chars.data[i]) return true;
    }
    return false;
}

static Str str_skip_chars(Str str, Str chars, SkipWhileOpt flags) {
    return str_skip_while(str, str__is_equal_chars, &chars, flags);
}

static Str str_trim_left(Str str) {
    return str_skip_chars(str, ASCII_WHITESPACES, 0);
}

static Str str_trim_right(Str str) {
    return str_skip_chars(str, ASCII_WHITESPACES, SkipWhile_Reverse);
}

static Str str_trim(Str str) {
    return str_trim_left(str_trim_right(str));
}


static bool str_is_lower(Str str) {
    for (size_t i = 0; i < str.length; i++) {
        if (!char_is_lower(str.data[i])) return false;
    }
    return true;
}

static bool str_is_upper(Str str) {
    for (size_t i = 0; i < str.length; i++) {
        if (!char_is_upper(str.data[i])) return false;
    }
    return true;
}

static Str str_to_lower(Arena *arena, Str str) {
    char *lower = arena_push(arena, char, str.length, .zeroed=false);
    for (size_t i = 0; i < str.length; i++) {
        if (between(str.data[i], 'A', 'Z')) {
            lower[i] = str.data[i] + 32;
        } else {
            lower[i] = str.data[i];
        }
    }
    return str_from(lower, str.length);
}

static Str str_to_upper(Arena *arena, Str str) {
    char *upper = arena_push(arena, char, str.length, .zeroed=false);
    for (size_t i = 0; i < str.length; i++) {
        if (between(str.data[i], 'a', 'z')) {
            upper[i] = str.data[i] - 32;
        } else {
            upper[i] = str.data[i];
        }
    }
    return str_from(upper, str.length);
}

static Str str_to_lower_inplace(Str *str) {
    for (size_t i = 0; i < str->length; i++) {
        if (between(str->data[i], 'A', 'Z')) {
            str->data[i] = str->data[i] + 32;
        } else {
            str->data[i] = str->data[i];
        }
    }
    return *str;
}

static Str str_to_upper_inplace(Str *str) {
    for (size_t i = 0; i < str->length; i++) {
        if (between(str->data[i], 'a', 'z')) {
            str->data[i] = str->data[i] - 32;
        } else {
            str->data[i] = str->data[i];
        }
    }
    return *str;
}


static Str str_reverse(Arena *arena, Str str) {
    char *reversed = arena_push(arena, char, str.length, .zeroed=false);
    for (size_t i = 0; i < str.length; i++) {
        reversed[str.length - i - 1] = str.data[i];
    }
    return str_from(reversed, str.length);
}


static Str str_replace(Arena *arena, Str str, Str find, Str replace_with) {
    size_t max_length = (replace_with.length != 0)
        ? replace_with.length * (str.length + 2)
        : str.length;
    char *replaced = arena_push(arena, char, max_length, .zeroed=false);
    char *replaced_at = replaced;

    if (find.length == 0) {
        span_foreach(&str, ch) {
            memcpy(replaced_at, replace_with.data, replace_with.length);
            replaced_at += replace_with.length;
            memcpy(replaced_at, ch, 1);
            replaced_at += 1;
        }
        memcpy(replaced_at, replace_with.data, replace_with.length);
        replaced_at += replace_with.length;
    } else {
        while (true) {
            size_t index = str_find_opt(str, find, 0);
            if (index == str.length) {
                memcpy(replaced_at, str.data, str.length); // TODO: use-after-poison on this memcpy
                replaced_at += str.length;
                break;
            }

            memcpy(replaced_at, str.data, index);
            replaced_at += index;
            memcpy(replaced_at, replace_with.data, replace_with.length);
            replaced_at += replace_with.length;
            str = str_skip(str, index + find.length);
        }
    }


    size_t actual_length = replaced_at - replaced;
    arena_pop(arena, char, max_length - actual_length);
    return str_from(replaced, actual_length);
}


static StrCut str_cut_opt(Str str, Str cut_at, StrCutOpt flags) {
    StrCut cut = {0};
    StrFindOpt find_flags = (flags & Cut_Reverse)? Find_Reverse: 0;

    int64_t cut_index = 0;
    int64_t cut_length = 0;

    if (flags & Cut_Any) {
        cut_index = str_find_opt(str, cut_at, find_flags|Find_Any);
        cut_length = 1;
    } else {
        cut_index = str_find_opt(str, cut_at, find_flags);
        cut_length = cut_at.length;
    }

    if (flags & Cut_Reverse) {
        cut.head = str_skip(str, cut_index + cut_length);
        cut.tail = str_take(str, cut_index);
        cut.found = (str.length == 0 && cut_length == 0) || cut_index > -1;
    } else {
        cut.head = str_take(str, cut_index);
        cut.tail = str_skip(str, cut_index + cut_length);
        cut.found = (str.length == 0 && cut_length == 0) || (size_t)cut_index < str.length;
    }

    return cut;
}


static uint64_t str_hash_fnv(Str string, uint64_t seed) {
    uint64_t h = seed? seed: 0x100;
    for (size_t i = 0; i < string.length; i++) {
        h ^= string.data[i] & 255;
        h *= 1111111111111111111;
    }
    return h;
}

static uint64_t str_hash(Str string) {
    return str_hash_fnv(string, 0);
}

static Str str__format(Arena *arena, const char *fmt, va_list args) {
    va_list args_saved;
    va_copy(args_saved, args);

    int reserved = 1024;
    char *mem = arena_push(arena, char, reserved, .zeroed=false);
    int actual = vsnprintf(mem, reserved, fmt, args);
    // vsnprintf doesnt count the null terminator
    actual += 1;

    if (actual > reserved) {
        arena_pop(arena, char, reserved);
        mem = arena_push(arena, char, actual);
        vsnprintf(mem, actual, fmt, args_saved);
    } else if (actual < reserved) {
        arena_pop(arena, char, reserved - actual);
    }
    // pop off the null terminator
    arena_pop(arena, char, 1);

    va_end(args_saved);
    // actual includes the null terminator
    return str_from(mem, actual - 1);
}

migi_printf_format(2, 3) static Str strf(Arena *arena, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    Str result = str__format(arena, fmt, args);
    va_end(args);
    return result;
}


static bool i64_from_str_ex(Str string, int64_t *result) {
    int64_t num = 0;
    bool negative = false;
    if (str_starts_with(string, S("-"))) {
        negative = true;
        str_advance(&string, 1);
    } else if (str_starts_with(string, S("+"))) {
        str_advance(&string, 1);
    }

    for (; string.length != 0 && between(string.data[0], '0', '9'); str_advance(&string, 1)) {
        num = num*10 + string.data[0] - '0';
    }
    if (string.length != 0) return false;
    if (negative) num *= -1;

    *result = num;
    return true;
}


static int64_t i64_from_str(Str string) {
    int64_t result = 0;
    i64_from_str_ex(string, &result);
    return result;
}


#endif // MIGI_STRING_H

#ifndef MIGI_STRING_BUILDER_H
#define MIGI_STRING_BUILDER_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>


typedef struct {
    Arena *arena;
    char *data;
    int64_t length;
    bool owns_arena;
} StrBuilder;


// Convenience function which allows pushing in any supported type
// NOTE: `bool` and `char` literals are both converted to int, so
// they will not work. They must be passed through variables in order
// to dispatch to the respective function.
// Interestingly, GCC (not even clang) seems to support `bool` literals.
#define sb_push(sb, elem)                    \
    _Generic((elem),                         \
        Str:                sb_push_str,     \
        char *:             sb_push_cstr,    \
        const char *:       sb_push_cstr,    \
        StrSpan:            sb_push_strspan, \
        bool:               sb_push_bool,    \
        char:               sb_push_char,    \
        signed char:        sb_push_i64,     \
        unsigned char:      sb_push_u64,     \
        short:              sb_push_i64,     \
        unsigned short:     sb_push_u64,     \
        int:                sb_push_i64,     \
        unsigned int:       sb_push_u64,     \
        long:               sb_push_i64,     \
        unsigned long:      sb_push_u64,     \
        long long:          sb_push_i64,     \
        unsigned long long: sb_push_u64,     \
        float:              sb_push_f64,     \
        double:             sb_push_f64,     \
        default:            sb_push_ptr      \
    )((sb), (elem))



static void sb_push_bool(StrBuilder *sb, bool to_push);
static void sb_push_char(StrBuilder *sb, char to_push);
static void sb_push_i64(StrBuilder *sb, int64_t to_push);
static void sb_push_u64(StrBuilder *sb, uint64_t to_push);
static void sb_push_f64(StrBuilder *sb, double to_push);
static void sb_push_str(StrBuilder *sb, Str string);
static void sb_push_cstr(StrBuilder *sb, const char *cstr);
static void sb_push_ptr(StrBuilder *sb, const void *ptr);
static void sb_push_buffer(StrBuilder *sb, const char *buf, size_t length);
static void sb_push_strspan(StrBuilder *sb, StrSpan str_span);
migi_printf_format(2, 3) static void sb_pushf(StrBuilder *sb, const char *fmt, ...);


// Create a string builder from a string
// Optionally, the arena for the builder can also be passed in.
// NOTE: If `string` was the last allocation on `opt.arena`, then no
// extra copying is done by the builder since it uses the same
// arena as it's backing store.
typedef struct {
    Arena *arena;
} SBFromOpt;

static StrBuilder sb_from_str_opt(Str string, SBFromOpt opt);
#define sb_from_str(string, ...) sb_from_str_opt((string), (SBFromOpt){__VA_ARGS__})


typedef struct {
    bool no_reset; // Whether to reset the string builder after creating the Str or cstr.
} StrBuilderOpt;

static Str sb_to_str_opt(StrBuilder *sb, StrBuilderOpt opt);
static const char *sb_to_cstr_opt(StrBuilder *sb, StrBuilderOpt opt);

#define sb_to_str(sb, ...)            sb_to_str_opt((sb), (StrBuilderOpt){__VA_ARGS__})
#define sb_to_cstr(sb, ...)           sb_to_cstr_opt((sb), (StrBuilderOpt){__VA_ARGS__})


// NOTE: `sb_reset` also resets the arena if it is owned by the string builder.
// If it doesn't own the arena (was created with `StrBuilder sb = {.arena=a};`),
// then this function simply sets the builder's `length` to 0 and `data` to
// point to the end of the arena. This keeps all previous allocations while also
// resetting the state of the builder.
void sb_reset(StrBuilder *sb);
void sb_free(StrBuilder *sb);

typedef struct {
    Temp temp;
    char *data;
    int64_t length;
    bool owns_arena;
} StrBuilderTemp;
StrBuilderTemp sb_save(StrBuilder *sb);
void sb_rewind(StrBuilder *sb, StrBuilderTemp temp);



// This needs to be a function (and not a macro) due to the weird rules on _Generic
static void sb__push_no_match(StrBuilder *sb, void *elem) {
    unused(sb);
    unused(elem);
    crash_with_message("sb_push: no types matched");
}

// TODO: make this a public function that returns the new string builder
static void sb__init(StrBuilder *sb) {
    if (!sb->data || sb->length == 0) {
        if (!sb->arena) {
            sb->arena      = arena_init(.type=Arena_Linear);
            sb->owns_arena = true;
        }
        assertf(sb->arena->type != Arena_Chained, "StrBuilder cannot work on chained arenas");
        sb->data = (char *)((byte *)sb->arena + sb->arena->position);
    }
    assertf(sb->arena->data + sb->arena->position - sizeof(*sb->arena) == (byte *)(sb->data + sb->length),
            "Arena was used to allocate in between pushes to StrBuilder");
}


static void sb_push_i64(StrBuilder *sb, int64_t to_push) {
    char tmp[64];
    size_t i = array_len(tmp);

    int64_t num = to_push > 0? to_push: -to_push;
    do {
        tmp[--i] = '0' + num % 10;
        num /= 10;
    } while (num > 0);

    if (to_push < 0) {
        tmp[--i] = '-';
    }
    sb_push_buffer(sb, &tmp[i], array_len(tmp) - i);
}

static void sb_push_u64(StrBuilder *sb, uint64_t to_push) {
    char tmp[64];
    size_t i = array_len(tmp);

    do {
        tmp[--i] = '0' + to_push % 10;
        to_push /= 10;
    } while (to_push > 0);

    sb_push_buffer(sb, &tmp[i], array_len(tmp) - i);
}

static void sb_push_hex(StrBuilder *sb, uint64_t to_push) {
    char tmp[64];
    size_t i = array_len(tmp);

    static char *digits = "0123456789ABCDEF";
    do {
        tmp[--i] = digits[to_push % 16];
        to_push /= 16;
    } while (to_push > 0);

    sb_push_buffer(sb, &tmp[i], array_len(tmp) - i);
}


// Taken from: https://nullprogram.com/blog/2023/02/13/#float-formatting
static void sb_push_f64(StrBuilder *sb, double to_push) {
    int64_t prec = 1000000;  // i.e. 6 decimals

    if (to_push < 0) {
        sb_push_char(sb, '-');
        to_push = -to_push;
    }

    to_push += 0.5 / prec;  // round last decimal
    if (to_push >= (double)(-1UL>>1)) {  // out of long range?
        sb_push_str(sb, S("inf"));
    } else {
        int64_t integral   = (int64_t)to_push;
        int64_t fractional = ((int64_t)to_push - integral)*prec;
        sb_push_i64(sb, integral);
        sb_push_char(sb, '.');
        for (int64_t i = prec/10; i > 1; i /= 10) {
            if (i > fractional) {
                sb_push_char(sb, '0');
            }
        }
        sb_push_i64(sb, fractional);
    }
}

static void sb_push_bool(StrBuilder *sb, bool to_push) {
    if (to_push) {
        sb_push_str(sb, S("true"));
    } else {
        sb_push_str(sb, S("false"));
    }
}

static void sb_push_ptr(StrBuilder *sb, const void *ptr) {
    sb_push_str(sb, S("0x"));
    sb_push_hex(sb, (uintptr_t)ptr);
}

static void sb_push_char(StrBuilder *sb, char to_push) {
    sb_push_buffer(sb, &to_push, 1);
}

static void sb_push_null(StrBuilder *sb) {
    char null = '\0';
    sb_push_buffer(sb, &null, 1);
}

static void sb_push_str(StrBuilder *sb, Str string) {
    sb_push_buffer(sb, string.data, string.length);
}

static void sb_push_cstr(StrBuilder *sb, const char *cstr) {
    if (!cstr) return;
    size_t length = strlen(cstr);
    sb_push_buffer(sb, cstr, length);
}

static void sb_push_strspan(StrBuilder *sb, StrSpan str_span) {
    span_foreach(&str_span, str) {
        sb_push_str(sb, *str);
    }
}

static void sb_push_buffer(StrBuilder *sb, const char *buf, size_t length) {
    if (length == 0) return;
    sb__init(sb);
    arena_copy(sb->arena, char, buf, length);
    sb->length += length;
}

// NOTE: sb_pushf doesnt append a null terminator at the end
// of the format string unlike regular sprintf
static void sb_pushf(StrBuilder *sb, const char *fmt, ...) {
    // This function could have passed the result of `str__format` into
    // `sb_push_buffer`. However that will cause an extra copy of the formatted
    // string. So instead it simply performs the formatting directly into
    // the arena, and extends the length by the same amount.
    sb__init(sb);
    va_list args;
    va_start(args, fmt);
    sb->length += str__format(sb->arena, fmt, args).length;
    va_end(args);
}


void sb_reset(StrBuilder *sb) {
    if (sb->owns_arena) {
        arena_reset(sb->arena);
    }
    sb->data = (char *)((byte *)sb->arena + sb->arena->position);
    sb->length = 0;
}

void sb_free(StrBuilder *sb) {
    if (sb->owns_arena) arena_free(sb->arena);
    mem_clear(sb);
}

static StrBuilder sb_from_str_opt(Str string, SBFromOpt opt) {
    StrBuilder sb = {0};
    bool copy_string = true;
    if (opt.arena) {
        assertf(opt.arena->type != Arena_Chained, "StrBuilder cannot work on chained arenas");
        sb.arena = opt.arena;
        if ((byte *)sb.arena + sb.arena->position == (byte *)string.data + string.length) {
            sb.data   = string.data;
            sb.length = string.length;
            copy_string = false;
        }
    }
    if (copy_string) sb_push_str(&sb, string);
    return sb;
}

static Str sb_to_str_opt(StrBuilder *sb, StrBuilderOpt opt) {
    Str str = str_from(sb->data, sb->length);
    if (!opt.no_reset) sb_reset(sb);
    return str;
}

// NOTE: The cstring returned from this function is not separately allocated
// and is destroyed after a subsequent push onto the string builder
static const char *sb_to_cstr_opt(StrBuilder *sb, StrBuilderOpt opt) {
    sb_push_null(sb);
    const char *cstr = (const char *)sb->data;
    arena_pop(sb->arena, char, 1);
    memory_unpoison(cstr, sb->length + 1);
    sb->length--;
    if (!opt.no_reset) sb_reset(sb);
    return cstr;
}



StrBuilderTemp sb_save(StrBuilder *sb) {
    return (StrBuilderTemp){
        .temp         = arena_save(sb->arena),
        .data         = sb->data,
        .length       = sb->length,
        .owns_arena   = sb->owns_arena,
    };
}

void sb_rewind(StrBuilder *sb, StrBuilderTemp temp) {
    arena_rewind(temp.temp);
    sb->data         = temp.data;
    sb->arena        = temp.temp.arena;
    sb->owns_arena   = temp.owns_arena;
    sb->length       = temp.length;
}

#endif // MIGI_STRING_BUILDER_H

// TODO: rename to lists.h


#ifndef MIGI_LISTS_H
#define MIGI_LISTS_H

#include <stddef.h>
#include <string.h>

// Singly Linked Stack
#define stack_push(head, node)     \
    ((head)                        \
        ? ((node)->next = (head)), \
          ((head) = (node))        \
        : ((head) = (node)))

#define stack_pop(head)         \
    ((head)                     \
        ? (head) = (head)->next \
        : (head))

// Singly Linked Queue
#define queue_push(head, tail, node) \
    ((tail)                          \
        ? ((tail)->next = (node)),   \
          ((tail) = (node))          \
        : ((tail) = (head) = (node)))

#define queue_pop(head, tail)     \
    (((head) != (tail))           \
        ? ((head) = (head)->next) \
        : ((head) = (tail) = NULL))


// Singly Linked List
// Insert node after `after` and returns the inserted `node`
// NOTE: after shouldnt be NULL
#define sll_insert_after(tail, after, node) \
    (((node)->next = (after)->next),        \
    ((after)->next = (node)),               \
    ((after) == (tail))                     \
        ? ((tail) = (node)), (node)         \
        : (node))


// Doubly Linked Deque
#define dll_push_head(head, tail, node) \
    ((head)                             \
        ? ((node)->next = (head)),      \
          ((head)->prev = (node)),      \
          ((head) = (node))             \
        : ((head) = (tail) = (node)))

#define dll_push_tail(head, tail, node) \
    ((tail)                             \
        ? ((node)->prev = (tail)),      \
          ((tail)->next = (node)),      \
          ((tail) = (node))             \
        : ((tail) = (head) = (node)))

#define dll_pop_head(head, tail)  \
    (((head) != (tail))           \
        ? ((head) = (head)->next) \
        : ((head) = (tail) = NULL))

#define dll_pop_tail(head, tail)  \
    (((head) != (tail))           \
        ? ((tail) = (tail)->prev) \
        : ((head) = (tail) = NULL))


// Insert node after `after` and returns the inserted `node`
#define dll_insert_after(head, tail, after, node) \
    (((node)->next = (after)->next),               \
    ((node)->prev = (after)),                     \
                                                  \
    (after)->next                                 \
        ? ((after)->next->prev = (node)), (void)0 \
        : (void)0,                                \
    ((after)->next = (node)),                     \
                                                  \
    ((after) == (tail))                           \
        ? ((tail) = (node)), (node)               \
        : (node))


// Insert node before `before` and returns the inserted `node`
#define dll_insert_before(head, tail, before, node) \
    (((node)->next = (before)),                      \
    ((node)->prev = (before)->prev),                \
                                                    \
    (before)->prev                                  \
        ? ((before)->prev->next = (node)), (void)0  \
        : (void)0,                                  \
    ((before)->prev = (node)),                      \
                                                    \
    ((before) == (head))                            \
        ? ((head) = (node)), (node)                 \
        : (node))



// Replace `node` with `node_new`
// NOTE: doesn't modify the next/prev pointers of `node`
#define dll_replace(head, tail, node, node_new)      \
    ((node_new)->next = (node)->next,                \
    (node_new)->prev = (node)->prev,                 \
    (node)->next                                     \
        ? ((node)->next->prev = (node_new)), (void)0 \
        : (void)0,                                   \
    (node)->prev                                     \
        ? ((node)->prev->next = (node_new)), (void)0 \
        : (void)0)


// Remove `node` from linked list
// NOTE: doesn't modify the next/prev pointers of `node`
#define dll_remove(head, tail, node)                   \
    ((node)->next                                      \
        ? ((node)->next->prev = (node)->prev), (void)0 \
        : (void)0,                                     \
    (node)->prev                                       \
        ? ((node)->prev->next = (node)->next), (void)0 \
        : (void)0,                                     \
    ((node) == (head))                                 \
        ? ((head) = (node)->next), (void)0             \
        : (void)0,                                     \
    ((node) == (tail))                                 \
        ? ((tail) = (node)->prev), (void)0             \
        : (void)0)


// Iterate over a linked list
#define list_foreach(head, item) \
    for (type_of(head) (item) = (head); (item); (item) = (item)->next)


// StrList (Linked List of Strings)
typedef struct StrNode StrNode;
struct StrNode {
    Str string;
    StrNode *next;
};

typedef struct {
    StrNode *head, *tail;
    size_t length;
    size_t total_size;
} StrList;

static StrList strlist_from_str(Arena *a, Str str);
static StrList strlist_from_span(Arena *a, StrSpan str);

static Str strlist_push(Arena *a, StrList *list, Str str);
static Str strlist_push_char(Arena *a, StrList *list, char ch);
static Str strlist_push_cstr(Arena *a, StrList *list, const char *cstr);
static Str strlist_push_buffer(Arena *a, StrList *list, char *str, size_t length);
migi_printf_format(3, 4) static Str strlist_pushf(Arena *a, StrList *list, const char *fmt, ...);
static StrList strlist_extend(StrList *list, StrList *extend_with);
static Str strlist_pop(StrList *list);

#define strlist_foreach(strlist, node) list_foreach((strlist)->head, (node))

static Str strlist_to_str(Arena *a, StrList *list);
static StrSpan strlist_to_span(Arena *a, StrList *list);
static Str strlist_join(Arena *a, StrList *list, Str join_with);
static void strlist_replace(Arena *a, StrList *list, Str find, Str replace_with);
static void strlist_reset(StrList *list);

typedef enum {
    // Skip empty strings
    Split_SkipEmpty = bit(0),

    // Treat delimiter as a list of characters, where
    // splitting is done any time one of them appear
    Split_Any       = bit(1),
} SplitOpt;

// Splits a string by delimiter, pushing each chunk onto a StrList
static StrList str_split_opt(Arena *a, Str str, Str delimiter, SplitOpt flags);
#define str_split(arena, str, delim) str_split_opt((arena), (str), (delim), 0)

static StrList strlist_split_opt(Arena *a, StrList *list, Str delimiter, SplitOpt flags);
#define strlist_split(arena, strlist, delim) strlist_split_opt((arena), (strlist), (delim), 0)


// ArrayList (Chunked Linked List)

#define ARRAYLIST_DEFAULT_CAP 64
#define ARRAYLIST_ALIGN 8

#define ArrayList(type)  \
struct {                 \
    type *head;          \
    type *tail;          \
    size_t total_length; \
}

#define arrlist_init_capacity(arena, list, cap)                                   \
do {                                                                              \
    type_of((list)->head) next = arena_new((arena), type_of(*(list)->head));      \
    next->data = arena_push_bytes_opt((arena), sizeof(next->data[0])*(cap),       \
                                 ARRAYLIST_ALIGN, (ArenaPushOpt){.zeroed=true} ); \
    next->capacity = (cap);                                                       \
    queue_push((list)->head, (list)->tail, next);                                 \
} while(0)


#define arrlist_add(arena, list, n)                                 \
do {                                                                \
    type_of((list)->tail) tail = (list)->tail;                      \
                                                                    \
    if (!tail || tail->length >= tail->capacity) {                  \
        size_t capacity = ARRAYLIST_DEFAULT_CAP;                    \
        if (tail && tail->capacity != 0) capacity = tail->capacity; \
                                                                    \
        arrlist_init_capacity((arena), (list), capacity);           \
        tail = (list)->tail;                                        \
    }                                                               \
    tail->data[tail->length++] = n;                                 \
    (list)->total_length++;                                         \
} while (0)


static StrList strlist_from_str(Arena *a, Str str) {
    StrList list = {0};
    strlist_push(a, &list, str);
    return list;
}

static StrList strlist_from_span(Arena *a, StrSpan span) {
    StrList list = {0};
    span_foreach(&span, str) {
        strlist_push(a, &list, *str);
    }
    return list;
}

static Str strlist_push(Arena *a, StrList *list, Str str) {
    StrNode *node = arena_new(a, StrNode);
    node->string = str;
    queue_push(list->head, list->tail, node);
    list->total_size += str.length;
    list->length += 1;
    return node->string;
}

static Str strlist_push_char(Arena *a, StrList *list, char ch) {
    char *data = arena_new(a, char);
    *data = ch;
    return strlist_push(a, list, str_from(data, 1));
}

static Str strlist_push_cstr(Arena *a, StrList *list, const char *cstr) {
    return strlist_push(a, list, str_from_cstr(cstr));
}

static Str strlist_push_buffer(Arena *a, StrList *list, char *str, size_t length) {
    char *data = arena_copy(a, char, str, length);
    return strlist_push(a, list, str_from(data, length));
}

// NOTE: strlist_pushf doesnt append a null terminator at the end
// of the format string unlike regular sprintf
static Str strlist_pushf(Arena *a, StrList *list, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    Str string = str__format(a, fmt, args);
    va_end(args);
    return strlist_push(a, list, string);
}

// TODO: reset the strlist afterwards
static Str strlist_to_str(Arena *a, StrList *list) {
    char *mem = arena_push(a, char, list->total_size, .zeroed=false);
    char *dest = mem;
    for (StrNode *node = list->head; node != NULL; node = node->next) {
        memcpy(dest, node->string.data, node->string.length);
        dest += node->string.length;
    }
    return str_from(mem, list->total_size);
}

static StrSpan strlist_to_span(Arena *a, StrList *list) {
    Str *slice = arena_push(a, Str, list->length, .zeroed=false);

    size_t i = 0;
    strlist_foreach(list, node) {
        slice[i++] = node->string;
    }

    return (StrSpan){
        .data = slice,
        .length = list->length
    };
}

static StrList strlist_extend(StrList *list, StrList *extend_with) {
    if (extend_with->length == 0) return *list;

    // Update the head as well for an empty StrList
    if (list->length == 0) {
        list->head = extend_with->head;
    } else {
        list->tail->next = extend_with->head;
    }
    list->tail = extend_with->tail;

    list->length += extend_with->length;
    list->total_size += extend_with->total_size;
    return *list;
}

static Str strlist_pop(StrList *list) {
    if (!list->head) return str_zero();

    Str popped = list->head->string;
    queue_pop(list->head, list->tail);
    list->length -= 1;
    list->total_size -= popped.length;
    return popped;
}

static Str strlist_join(Arena *a, StrList *list, Str join_with) {
    if (list->length == 0) return str_zero();
    size_t total_size = list->total_size + (list->length - 1) * join_with.length;
    char *mem = arena_push(a, char, total_size, .zeroed=false);

    char *dest = mem;
    StrNode *node = list->head;
    for (; node->next; node = node->next) {
        memcpy(dest, node->string.data, node->string.length);
        dest += node->string.length;

        memcpy(dest, join_with.data, join_with.length);
        dest += join_with.length;
    }
    memcpy(dest, node->string.data, node->string.length);
    return str_from(mem, total_size);
}


static StrList str_split_opt(Arena *a, Str str, Str delimiter, SplitOpt flags) {
    StrList strings = {0};
    if (delimiter.length == 0) {
        for (size_t i = 0; i < str.length; i++) {
            strlist_push(a, &strings, str_from(&str.data[i], 1));
        }
        return strings;
    }

    StrCutOpt cut_flags = (flags & Split_Any)? Cut_Any: 0;
    strcut_foreach_opt(str, delimiter, cut_flags, cut) {
        if (cut.split.length != 0 || !(flags & Split_SkipEmpty)) {
            strlist_push(a, &strings, cut.split);
        }
    }
    return strings;
}

// TODO: implement special parsing for empty delimiter like `str_split`
static StrList strlist_split_opt(Arena *a, StrList *list, Str delimiter, SplitOpt flags) {
    StrList strings = {0};
    if (delimiter.length == 0) return strings;

    strlist_foreach(list, node) {
        StrList splits = str_split_opt(a, node->string, delimiter, flags);
        strlist_extend(&strings, &splits);
    }
    return strings;
}

static void strlist_replace(Arena *a, StrList *list, Str find, Str replace_with) {
    size_t total_size = 0;
    size_t length = 0;
    StrNode *prev_node = NULL;

    StrNode *node = list->head;
    while (node) {
        Str string = node->string;
        StrNode *node_next = node->next;

        StrNode *head = NULL;
        StrNode *tail = NULL;
        size_t find_index = str_find(string, find);
        if (find_index == string.length) {
            total_size += string.length;
            length += 1;
            prev_node = node;
            node = node->next;
            continue;
        }

        bool first = true;
        do {
            Str before = str_take(string, find_index);
            string = str_skip(string, find_index + find.length);
            find_index = str_find(string, find);

            if (before.length != 0) {
                StrNode *before_node = arena_new(a, StrNode);
                before_node->string = before;
                queue_push(head, tail, before_node);
                total_size += before.length;
                length += 1;
            }

            // reuse the current node the first time around
            StrNode *replace_node = first? node: arena_new(a, StrNode);
            replace_node->string = replace_with;
            queue_push(head, tail, replace_node);
            total_size += replace_with.length;
            length += 1;

            first = false;
        } while(find_index < string.length);

        if (string.length > 0) {
            StrNode *end = arena_new(a, StrNode);
            end->string = string;
            queue_push(head, tail, end);
            total_size += string.length;
            length += 1;
        }

        if (prev_node) {
            prev_node->next = head;
        } else {
            list->head = head;
        }
        tail->next = node_next;
        prev_node = tail;
        node = node_next;
    }
    list->total_size = total_size;
    list->length = length;
}

static void strlist_reset(StrList *list) {
    mem_clear(list);
}

#endif // MIGI_LISTS_H

#ifndef MIGI_HASHMAP_H
#define MIGI_HASHMAP_H

#define ENABLE_PROFILING



// NOTE: HASHMAP_INIT_CAP *must* always be a power of two or bad things will happen
#ifndef HASHMAP_INIT_CAP
   #define HASHMAP_INIT_CAP 32
#endif
static_assert(HASHMAP_INIT_CAP >= 2 && (HASHMAP_INIT_CAP & (HASHMAP_INIT_CAP - 1)) == 0, "HASHMAP_INIT_CAP must be a power of 2 and at least 2");

// Any number in the range (0, 1.0) (both exclusive) should work
// A load factor of 1.0 is not supported as atleast 1 empty spot must
// exist at the end, for hashmap_pop to use it as a temporary variable
// for swap-removal and then return to caller
#ifndef HASHMAP_LOAD_FACTOR
   #define HASHMAP_LOAD_FACTOR 0.70
#endif
static_assert(HASHMAP_LOAD_FACTOR > 0.0 && HASHMAP_LOAD_FACTOR < 1.0, "HASHMAP_LOAD_FACTOR must be in the range (0.0, 1.0) (both exclusive)");

typedef struct {
    int max_probe_length;   // tracks the maximum probe length of a search in the hashmap's lifetime
    int total_collisions;   // tracks all the collisions in the hashmap's lifetime
 } HashMapStats;

typedef struct {
    uint64_t hash;
    uint64_t index;         // index of an entry in the `pairs` array, the 0 index is reserved for the default value
} HashMapEntry;

typedef uint64_t (*HashMapHashFn)(void *data, size_t size);
typedef bool (*HashMapEqFn)(void *a, void *b, size_t size);

// Optional tracking of statistics
#ifdef HASHMAP_COLLECT_STATS
    #define HASHMAP__HEADER    \
        HashMapEntry *entries; \
        size_t size;           \
        size_t capacity;       \
        size_t _temp_index;    \
        HashMapHashFn hash_fn; \
        HashMapEqFn eq_fn;     \
        HashMapStats stats;
#else
    #define HASHMAP__HEADER    \
        HashMapEntry *entries; \
        size_t size;           \
        size_t capacity;       \
        size_t _temp_index;    \
        HashMapHashFn hash_fn; \
        HashMapEqFn eq_fn;
#endif

typedef struct {
    HASHMAP__HEADER
} HashMapHeader;

#define HashMap(k, v)       \
    union {                 \
        HashMapHeader _h;   \
        struct {            \
            HASHMAP__HEADER \
            struct {        \
                k key;      \
                v value;    \
            } *pairs;       \
        };                  \
    }


typedef enum {
    HashMapKey_Str,
    HashMapKey_CStr,
    HashMapKey_Other
} HashMapKeyType;

// Strings store a pointer and a length which needs to be followed to get the
// actual data to be hashed, rather than hashing the raw bytes themselves
// TODO: could also add support for integer keys where it simply uses key itself as the hash function
#define hashmap__key_type(k)      \
    _Generic((k),                 \
        Str:     HashMapKey_Str,  \
        char *:  HashMapKey_CStr, \
        default: HashMapKey_Other)


typedef struct {
    HashMapKeyType key_type;
    uint8_t elem_align;
    size_t elem_size;
    size_t key_size;
} HashMapGeneric;

#define hashmap__generic(hashmap)                                    \
    (HashMapGeneric){                                                \
        .key_type     = hashmap__key_type((hashmap)->pairs->key),    \
        .key_size     = sizeof((hashmap)->pairs->key),               \
        .elem_size    = sizeof(type_of(*(hashmap)->pairs)),          \
        .elem_align   = align_of(type_of(*(hashmap)->pairs)),        \
    }


// TODO: move the hash functions to a hash.h and add some more stuff
// Taken from https://nullprogram.com/blog/2025/01/19/
static uint64_t hash_fnv_bytes(void *d, size_t length) {
    byte *data = d;
    uint64_t h = 0x100;
    for (size_t i = 0; i < length; i++) {
        h ^= data[i] & 255;
        h *= 1111111111111111111;
    }
    return h;
}

static uint64_t hash_fnv_cstr(void *data, size_t size) {
    unused(size);
    char *cstr = *(char **)data;
    size_t len = strlen(cstr);
    return hash_fnv_bytes(cstr, len);
}

static uint64_t hash_fnv_str(void *s, size_t size) {
    unused(size);
    Str *str = s;
    return hash_fnv_bytes((void *)str->data, str->length);
}

static bool eq_bytes(void *a, void *b, size_t size) {
    return memcmp(a, b, size) == 0;
}

static bool eq_cstr(void *a, void *b, size_t size) {
    unused(size);
    char *str1 = *(char **)a;
    char *str2 = *(char **)b;
    return strcmp(str1, str2) == 0;
}

static bool eq_str(void *a, void *b, size_t size) {
    unused(size);
    Str str1 = *(Str *)a;
    Str str2 = *(Str *)b;
    return str_eq(str1, str2);
}


// Sets default equality and hash functions for some common types if not provided
static void hashmap__init(HashMapHeader *h, HashMapKeyType key_type) {
    if (h->hash_fn == NULL) {
        switch (key_type) {
            case HashMapKey_Str:    h->hash_fn = hash_fnv_str;   break;
            case HashMapKey_CStr:   h->hash_fn = hash_fnv_cstr;  break;
            case HashMapKey_Other:  h->hash_fn = hash_fnv_bytes; break;
            default:                migi_unreachable();          break;
        }
    }
    if (h->eq_fn == NULL) {
        switch (key_type) {
            case HashMapKey_Str:    h->eq_fn = eq_str;   break;
            case HashMapKey_CStr:   h->eq_fn = eq_cstr;  break;
            case HashMapKey_Other:  h->eq_fn = eq_bytes; break;
            default:                migi_unreachable();  break;
        }
    }
    return;
}

// Uses robin hood linear probing to insert an entry
// https://thenumb.at/Hashtables/#robin-hood-linear-probing
static void hashmap__insert_entry(HashMapHeader *h, HashMapEntry entry) {
    TIME_FUNCTION;
    size_t i = entry.hash & (h->capacity - 1);
    size_t dist = 0;
    while (h->entries[i].index != 0) {
        size_t cur_desired = h->entries[i].hash & (h->capacity - 1);
        size_t cur_dist = (i + h->capacity - cur_desired) & (h->capacity - 1);

        if (cur_dist < dist) {
            mem_swap(entry, h->entries[i]);
            dist = cur_dist;
        }

        dist++;
        i = (i + 1) & (h->capacity - 1);
    }
    h->entries[i] = entry;
}


// Grow the hashmap and rehash all the keys into the new allocation
// if `at_least` == 0, then the capacity is simply doubled
static void *hashmap__grow(Arena *a, HashMapHeader *h, HashMapGeneric g, void *pairs, size_t at_least) {
    TIME_FUNCTION;
    hashmap__init(h, g.key_type);

    size_t old_capacity = h->capacity;

    if (h->capacity == 0) {
        h->capacity = HASHMAP_INIT_CAP;
    } else {
        h->capacity = h->capacity * 2;
    }
    // grow the required amount
    if (at_least > 0) {
        size_t required_capacity = (size_t)(at_least * (1 + HASHMAP_LOAD_FACTOR));
        if (required_capacity > old_capacity) {
            h->capacity = next_power_of_two(required_capacity);
        }
    }

    // TODO: Shouldnt this also be an arena realloc?
    HashMapEntry *new_entries = arena_push(a, HashMapEntry, h->capacity);

    // allocating an extra item for index 0 being treated as the default index
    size_t pairs_size     = g.elem_size * (old_capacity + 1);
    size_t new_pairs_size = g.elem_size * (h->capacity + 1);

    void *new_pairs = arena_realloc_bytes(a, pairs, pairs_size, new_pairs_size, g.elem_align);

    HashMapEntry *old_entries = h->entries;
    h->entries = new_entries;
    for (size_t j = 0; j < old_capacity; j++) {
        if (old_entries[j].index != 0) {
            hashmap__insert_entry(h, old_entries[j]);
        }
    }
    return new_pairs;
}

typedef struct {
    uint64_t hash;
    int64_t entry_index;  // -1 means item was not found
} HashMapItem;

// Uses robin hood linear probing to search for an entry
// https://thenumb.at/Hashtables/#robin-hood-linear-probing
static HashMapItem hashmap__index_of(HashMapHeader *h, HashMapGeneric g, void *pairs, void *key) {
    TIME_FUNCTION;
    HashMapItem result = { .entry_index = -1 };
    result.hash = h->hash_fn(key, g.key_size);
    size_t i = result.hash & (h->capacity - 1);
    size_t dist = 0;

#ifdef HASHMAP_COLLECT_STATS
    int probes = 0;
#endif

    while (true) {
        if (h->entries[i].index == 0) {
            break;
        }

        // return if key was found
        byte *map_key = (byte *)pairs + (h->entries[i].index * g.elem_size);
        if (h->eq_fn(key, map_key, g.key_size)) {
            result.entry_index = i;
            break;
        }

        size_t cur_desired = h->entries[i].hash & (h->capacity - 1);
        size_t cur_dist = (i + h->capacity - cur_desired) & (h->capacity - 1);
        if (cur_dist < dist) {
            break;
        }

#ifdef HASHMAP_COLLECT_STATS
        h->stats.total_collisions++;
        probes++;
        h->stats.max_probe_length = max_of(h->stats.max_probe_length, probes);
#endif

        dist++;
        i = (i + 1) & (h->capacity - 1);
    }
    return result;
}



static void *hashmap__put(Arena *a, HashMapHeader *h, HashMapGeneric g, void *pairs, void *key) {
    TIME_FUNCTION;
    void *new_pairs = pairs;
    if (h->size >= (size_t)(h->capacity * HASHMAP_LOAD_FACTOR)) {
        new_pairs = hashmap__grow(a, h, g, pairs, 0);
    }

    HashMapItem item = hashmap__index_of(h, g, pairs, key);
    if (item.entry_index == -1) {
        // new items are always inserted at the end of the table
        h->size++;
        hashmap__insert_entry(h, (HashMapEntry){ .hash = item.hash, .index = h->size });
        h->_temp_index = h->size;
    } else {
        h->_temp_index = h->entries[item.entry_index].index;
    }
    return new_pairs;
}


static void hashmap__get(HashMapHeader *h, HashMapGeneric g, void *pairs, void *key) {
    HashMapItem item = hashmap__index_of(h, g, pairs, key);
    if (item.entry_index != -1) {
        h->_temp_index = h->entries[item.entry_index].index;
    } else {
        h->_temp_index = 0;
    }
}

// Backshift Erasure (https://thenumb.at/Hashtables/#erase-backward-shift)
// Move elements back until theres an empty entry or the entry is already
// in its desired (best possible) position
static void hashmap__del_entry(HashMapHeader *h, size_t start) {
    TIME_FUNCTION;
    size_t current = start;
    while (true) {
        h->entries[current].index = 0;
        size_t next = (current + 1) & (h->capacity - 1);

        HashMapEntry next_entry = h->entries[next];
        size_t next_desired = next_entry.hash & (h->capacity - 1);
        if (next_entry.index == 0) break;
        if (next_desired == next) break;

        h->entries[current] = h->entries[next];
        current = next;
    }
}

static void hashmap__del(HashMapHeader *h, HashMapGeneric g, void *pairs, void *key) {
    TIME_FUNCTION;
    if (h->capacity == 0) {
        h->_temp_index = 0;
        return;
    }
    HashMapItem item = hashmap__index_of(h, g, pairs, key);
    if (item.entry_index == -1) {
        h->_temp_index = 0;
        return;
    }

    // Update the entry of the last key in the hashmap data array to its new index
    byte *last_key = (byte *)pairs + (h->size * g.elem_size);
    HashMapItem last_item = hashmap__index_of(h, g, pairs, last_key);
    assertf(last_item.entry_index != -1, "hashmap should always have a last entry");

    h->entries[last_item.entry_index].index = h->entries[item.entry_index].index;
    h->_temp_index = h->entries[item.entry_index].index;
    assertf(h->_temp_index != 0, "nothing can map to the 0 value of the data array");

    h->size--;
    hashmap__del_entry(h, item.entry_index);
}


// Reserve space for insertion of `count` elements into the hashmap without growing
#define hashmap_reserve(arena, hashmap, amount)                     \
    (void)(                                                         \
        (hashmap)->pairs = hashmap__grow((arena), &(hashmap)->_h,   \
                                        hashmap__generic(hashmap),  \
                                        (hashmap)->pairs, (amount)) \
    )


// Insert a new key-value pair if key doesn't exist, update the old value otherwise
#define hashmap_put(arena, hashmap, k, v)                                                              \
    (void)(                                                                                            \
        (hashmap)->pairs = hashmap__put((arena), &(hashmap)->_h, hashmap__generic((hashmap)),          \
                                        (hashmap)->pairs, address_of((hashmap)->pairs->key, k)), \
        (hashmap)->pairs[(hashmap)->_temp_index].key = (k),                                            \
        (hashmap)->pairs[(hashmap)->_temp_index].value = (v)                                           \
    )


// Set the default key and value of the hashmap
#define hashmap_set_default(arena, hashmap, k, v) \
    (void)(                                       \
        hashmap_reserve((arena), (hashmap), 0),   \
        (hashmap)->pairs[0].key = (k),            \
        (hashmap)->pairs[0].value = (v)           \
    )


// Get a pointer to the value for a key
// If key is not present, it is inserted with the default value
#define hashmap_entry(arena, hashmap, k)                                                           \
    ((hashmap)->pairs = hashmap__put((arena), &(hashmap)->_h, hashmap__generic((hashmap)),         \
                                    (hashmap)->pairs, address_of((hashmap)->pairs->key, k)), \
    (hashmap)->pairs[(hashmap)->_temp_index].key = (k),                                            \
    (hashmap)->pairs[(hashmap)->_temp_index].value = (hashmap)->pairs[0].value,                    \
    &(hashmap)->pairs[(hashmap)->_temp_index].value)


// Get the type of the pairs for the hashmap
// NOTE: this is required as the pair type itself is an unnamed struct type declared by the HashMap() macro
#define hashmap_pair_type(hashmap) \
    type_of((hashmap)->pairs)


// Get the pair from a pointer to a value
// For example `hashmap_pair(&h, hashmap_at(&h, "world"))->key`
#define hashmap_pair(hashmap, v_ptr)                                                                      \
    ((v_ptr)                                                                                              \
        ? ((type_of((hashmap)->pairs))((uintptr_t)(v_ptr) - offsetof(type_of(*(hashmap)->pairs), value))) \
        : NULL)


// Get the value for the specified key
// Returns the default value if key is not present
#define hashmap_get(hashmap, k)                                                  \
    (check_type_value(type_of((hashmap)->pairs->key), (k)),                      \
    (hashmap__get(&(hashmap)->_h, hashmap__generic((hashmap)), (hashmap)->pairs, \
                   address_of((hashmap)->pairs->key, k)),                  \
    (hashmap)->pairs[(hashmap)->_temp_index].value))                             \


// Get a pointer to the value for the specified key
// Returns NULL if the key is not present
#define hashmap_at(hashmap, k)                                                   \
    (check_type_value(type_of((hashmap)->pairs->key), (k)),                      \
    (hashmap__get(&(hashmap)->_h, hashmap__generic((hashmap)), (hashmap)->pairs, \
                   address_of((hashmap)->pairs->key, k)),                  \
    (hashmap)->_temp_index == 0                                                  \
        ? NULL                                                                   \
        : (&(hashmap)->pairs[(hashmap)->_temp_index].value)))


// Iterate over each key-value pair (except for the default pair) in the hashmap
#define hashmap_foreach(hashmap, pair)                          \
    for (type_of((hashmap)->pairs) pair = (hashmap)->pairs + 1; \
        pair <= (hashmap)->pairs + (hashmap)->size;             \
        pair++)


// Delete a key-value pair if it exists
// Returns the deleted value or the default value if the key is not present
#define hashmap_del(hashmap, k)                                                            \
    (check_type_value(type_of((hashmap)->pairs->key), (k)),                                \
    hashmap__del(&(hashmap)->_h, hashmap__generic((hashmap)), (hashmap)->pairs,            \
                  address_of((hashmap)->pairs->key, k)),                             \
    (hashmap)->_temp_index == 0                                                            \
      ? (hashmap)->pairs[0].value                                                          \
      : ((hashmap)->pairs[(hashmap)->size + 2] = (hashmap)->pairs[(hashmap)->_temp_index], \
        (hashmap)->pairs[(hashmap)->_temp_index] = (hashmap)->pairs[(hashmap)->size + 1],  \
        (hashmap)->pairs[(hashmap)->size + 2].value))


// Clear hashmap state, doesn't free keys or values,
// since those are separately allocated on an arena
#define hashmap_free(hashmap) (mem_clear((hashmap)))



#endif // #ifndef MIGI_HASHMAP_H

#ifndef MIGI_FILE_H
#define MIGI_FILE_H


#if OS_WINDOWS
#include <windows.h>
#else
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#endif

// TODO: Divide the functions like filesystem.h rather than using #if's inside the functions

#if OS_WINDOWS
    typedef HANDLE File;
    #define FILE_ERROR INVALID_HANDLE_VALUE
#else
    typedef int File;
    #define FILE_ERROR -1
#endif

typedef struct {
    bool read;
    bool write;
    bool append;

    bool dont_truncate;
} FileOpenOpt;

File file_open_opt(Str filepath, FileOpenOpt opt);
#define file_open(filepath, ...) file_open_opt((filepath), (FileOpenOpt){ __VA_ARGS__ })
static bool file_close(File file);

// Gets the last error from the OS as a string
// NOTE: `arena` is currently unused on linux as it just calls `strerror` which uses its own memory
static Str str_last_error(Arena *arena);

typedef struct {
    Str string;
    bool ok;
} StrResult;

static int64_t file_length(File file);
static int64_t file_pos(File file);
static bool file_set_pos(File file, size_t new_pos);

// NOTE: These are lower level functions that do not log the error
// Either use `str_from/to_file` instead or manually call `str_last_error`

// Returns `true` if reading is complete (either due to an error or consuming the entire file)
static bool file_read(File file, char *buffer, size_t length, int64_t *actual_read);

static StrResult file_read_all(Arena *arena, File file);
static bool file_write_all(File file, Str str);


static Str str_from_file(Arena *arena, Str filepath);
static bool str_to_file(Str string, Str filepath);
static bool strlist_to_file(StrList list, Str filepath);

// Only defined if string_builder was also included
#ifdef MIGI_STRING_BUILDER_H

static void sb_push_file(StrBuilder *sb, Str filename);
static bool sb_to_file_opt(StrBuilder *sb, Str filename, StrBuilderOpt opt);
#define sb_to_file(sb, filename, ...) sb_to_file_opt((sb), (filename), (StrBuilderOpt){__VA_ARGS__})

#endif




static int64_t file_length(File file) {
#if OS_WINDOWS
    DWORD size_high = 0;
    DWORD size_low = GetFileSize(file, &size_high);
    // TODO: check if GetFileSize can return an error
    LARGE_INTEGER filesize = {
        .LowPart = size_low,
        .HighPart = size_high
    };
    return filesize.QuadPart;
#else
    off_t length = lseek(file, 0, SEEK_END);
    if (length != -1) {
        lseek(file, 0, SEEK_SET);
    }
    return length;
#endif // #if OS_WINDOWS
}

static int64_t file_pos(File file) {
#if OS_WINDOWS
    unused(file);
    todof("get current file position");
#else
    return lseek(file, 0, SEEK_CUR);
#endif // #if OS_WINDOWS
}

static bool file_set_pos(File file, size_t new_pos) {
#if OS_WINDOWS
    unused(file);
    unused(new_pos);
    todof("set file position");
#else
    return lseek(file, new_pos, SEEK_SET) != -1;
#endif // #if OS_WINDOWS
}



// TODO: instead of assuming read to be the default even if it is unset
// make its default value true in the macro to prevent this confusion entirely
// TODO: check if the sharing mode parameter of CreateFileA should be set
// (for example if a file is opened in read mode, it may be SHARED_READ)
File file_open_opt(Str filepath, FileOpenOpt opt) {
    Temp tmp = arena_temp();

    const char *filename_cstr = str_to_cstr(tmp.arena, filepath);
    File file = FILE_ERROR;

    if (opt.append) {
        if (opt.write || opt.read) {
            migi_log_with_ctx(Log_Error, "opening mode cannot simultaneously be read/write and append");
            return file;
        }
        opt.write = true;
    }

    // If read == false, default to read mode
    if (!opt.write) {
#if OS_WINDOWS
        file = CreateFileA(filename_cstr,
            GENERIC_READ, 0, NULL, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, NULL);
#else
        file = open(filename_cstr, O_RDONLY);
#endif
    } else {
#if OS_WINDOWS
        DWORD create_mode = 0;
        if (opt.append || opt.dont_truncate) {
            create_mode = OPEN_ALWAYS;
        } else {
            create_mode = CREATE_ALWAYS;
        }

        DWORD open_mode = GENERIC_WRITE;
        if (opt.read) open_mode |= GENERIC_READ;

        file = CreateFileA(filename_cstr,
            open_mode, 0, NULL, create_mode,
            FILE_ATTRIBUTE_NORMAL, NULL);
#else
        int open_flags = 0;
        if (opt.write  || opt.append)                                    open_flags |= O_CREAT;
        if (opt.write && !opt.read && !opt.append && !opt.dont_truncate) open_flags |= O_TRUNC;

        int access_mode = O_RDONLY;
        if (opt.read && opt.write) {
            access_mode = O_RDWR;
        } else if (!opt.read && opt.write) {
            access_mode = O_WRONLY;
        } else if (!opt.read && !opt.write && opt.append) {
            // for append
            access_mode = O_WRONLY;
        }
        open_flags |= access_mode;

        file = open(str_to_cstr(tmp.arena, filepath),
                  open_flags, S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
#endif
    }
    if (file == FILE_ERROR) {
        migi_log(Log_Error, "Failed to open file '%.*s': %.*s",
                SArg(filepath), SArg(str_last_error(tmp.arena)));
        file = FILE_ERROR;
    }

    if (file != FILE_ERROR && opt.append) {
#if OS_WINDOWS
        DWORD res = SetFilePointer(file, 0, NULL, FILE_END);
        if (res == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
            migi_log(Log_Error, "Failed to open file '%.*s' in append mode: %.*s",
                    SArg(filepath), SArg(str_last_error(tmp.arena)));
            CloseHandle(file);
            file = FILE_ERROR;
        }
#else
        todof("implement append mode");
#endif
    }

    arena_temp_release(tmp);
    return file;
}

static bool file_read(File file, char *buffer, size_t length, int64_t *actual_read) {
    char *buf_start = buffer;
    char *buf_end   = buf_start + length;

    bool complete = false;
#if OS_WINDOWS
    while (buffer < buf_end) {
        DWORD n = 0;
        // TODO: check if read is complete on windows
        if (!ReadFile(file, buffer, (DWORD)length, &n, NULL)) {
            complete = true;
            goto end;
        }
        buffer += n;
    }
#else
    while (buffer < buf_end) {
        ssize_t n = read(file, buffer, length);
        if (n <= 0) {
            complete = true;
            goto end;
        }
        buffer += n;
    }
#endif

end:
    *actual_read = buffer - buf_start;
    return complete;
}

static StrResult file_read_all(Arena *arena, File file) {
    StrResult result = {0};
    int64_t length = file_length(file);
    if (length < 0) {
        return result;
    }
    // file position cannot be negative at this point
    char *buf = arena_push(arena, char, length);
    int64_t read_length = 0;
    file_read(file, buf, length, &read_length);
    bool ok = read_length == length;

    if (!ok) {
        arena_pop(arena, char, length);
    }

    return (StrResult){
        .ok     = ok,
        .string = str_from(buf, length),
    };
}


static bool file_write_all(File file, Str str) {
#if OS_WINDOWS
    while (str.length > 0) {
        DWORD n = 0;
        if (!WriteFile(file, str.data, (DWORD)str.length, &n, NULL)) {
            return false;
        }
        str = str_skip(str, n);
    }
    return true;
#else
    while (str.length > 0) {
        ssize_t n = write(file, str.data, str.length);
        if (n == -1) {
            return false;
        }
        str = str_skip(str, n);
    }
    return true;
#endif // #if OS_WINDOWS
}


static bool file_close(File file) {
#if OS_WINDOWS
    return CloseHandle(file);
#else
    // TODO: can close return an error?
    close(file);
    return true;
#endif // #if OS_WINDOWS
}

// TODO: move this into its own file
static Str str_last_error(Arena *arena) {
#if OS_WINDOWS
    DWORD err = GetLastError();

    DWORD max_length = 64*KB - 1;
    char *buf = arena_push(arena, char, max_length, .zeroed=false);
    DWORD len = FormatMessageA(
        FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        buf, max_length, NULL);

    arena_pop(arena, char, max_length - len - 2);

    Str err_string = str_from(buf, len);

    // remove `\r\n` from end
    if (str_ends_with(err_string, S("\r\n"))) {
        err_string = str_drop(err_string, 2);
    }
    return err_string;
#else
    unused(arena);
    const char *s = strerror(errno);
    return str_from_cstr(s);
#endif
}


// TODO: passing in a directory as filepath causes ftell to return LONG_MAX which overflows the arena
static Str str_from_file(Arena *arena, Str filepath) {
    Str str = {0};
    Temp tmp = arena_temp_excl(arena);

    File file = file_open(filepath);
    if (file == FILE_ERROR) {
        arena_temp_release(tmp);
        return str;
    }

    StrResult result = file_read_all(arena, file);
    if (!result.ok) {
        migi_log(Log_Error, "Failed to read from file '%.*s': %.*s",
                SArg(filepath), SArg(str_last_error(tmp.arena)));
    }
    str = result.string;

    file_close(file);
    arena_temp_release(tmp);
    return str;
}


static bool str_to_file(Str string, Str filepath) {
    Temp tmp = arena_temp();
    File file = file_open(filepath, .write=true);
    if (file == FILE_ERROR) {
        arena_temp_release(tmp);
        return false;
    }

    bool ok = file_write_all(file, string);
    if (!ok) {
        migi_log(Log_Error, "Failed to write to file '%.*s': %.*s", 
                SArg(filepath), SArg(str_last_error(tmp.arena)));
    }

    file_close(file);
    arena_temp_release(tmp);
    return ok;
}

static bool strlist_to_file(StrList list, Str filepath) {
    File file = file_open(filepath, .write=true);
    if (file == FILE_ERROR) {
        return false;
    }

    bool ok = true;
    for (StrNode *node = list.head; ok && node; node = node->next) {
        ok = file_write_all(file, node->string);
    }
    if (!ok) {
        Temp tmp = arena_temp();
        migi_log(Log_Error, "Failed to write to file '%.*s': %.*s",
                SArg(filepath), SArg(str_last_error(tmp.arena)));
        arena_temp_release(tmp);
    }

    file_close(file);
    return ok;
}

#ifdef MIGI_STRING_BUILDER_H

static void sb_push_file(StrBuilder *sb, Str filename) {
    sb__init(sb);

    File file = file_open(filename);
    // TODO: perform `file_length(file)` and if it doesnt fail
    // then allocate that as the amount upfront. Only fall back
    // to the loop below if file_length doesnt work on this file

    // Reading in chunks when the file size is unknown
    int64_t size = 4096;
    bool done = false;
    while (!done) {
        char *buf = arena_push(sb->arena, char, size);
        int64_t read_length = 0;
        done = file_read(file, buf, size, &read_length);
        sb->length += read_length;
        arena_pop(sb->arena, char, size - read_length);
    }
}

static bool sb_to_file_opt(StrBuilder *sb, Str filename, StrBuilderOpt opt) {
    return str_to_file(sb_to_str_opt(sb, opt), filename);
}

#endif

#endif // ifndef MIGI_FILE_H

#ifndef MIGI_CLI_PARSE_NEW_H
#define MIGI_CLI_PARSE_NEW_H

// TODO: allow empty values (--foo=""), which will still set the was_set flag
// Empty values and unset values can be differentiated easily due to this flag any way

#include <inttypes.h>

// Maximum number of options supported
// Can be changed by #defining the constant before including the header
#ifndef CLI_MAX_OPTIONS
    #define CLI_MAX_OPTIONS 256
#endif

typedef enum {
    CliArg_None,
    CliArg_Str,
    CliArg_Int,
    CliArg_Bool,
    CliArg_Double,
    CliArg_List,
} CliArgType;

#define CLI_BOOL_FOUND -1
typedef struct {
    Str name;
    Str help;
    StrSpan aliases;
    int32_t nargs;
    int32_t found_args;  // NOTE: for bool's that do not take any arguments, this is set to `CLI_BOOL_FOUND` (-1) if the flag was set
    bool required;
    bool was_set;        // whether the option was passed on the command line, "commented" options are not counted

    CliArgType type;
    union {
        Str as_str;
        int64_t as_int;
        bool as_bool;
        double as_double;
        StrList as_list;
    };
    union {
        Str default_str;
        int64_t default_int;
        bool default_bool;
        double default_double;
    };
} CliArg;

typedef struct {
    Str arg_name;
    uint32_t arg_index;
} CliSlot;

typedef struct {
    CliArg *args;
    uint32_t args_length;

    CliSlot *slots;
    uint32_t slots_length;
    int exp;

    StrList pos_args;     // positional arguments (anything that wasnt parsed as part of the regular parsing process)
    StrList meta_args;    // arguments following a `--`, usually passed to the program being called by this program
    Str executable;       // executable name (argv[0] by default but can be customized)
    Str help;

    Arena *arena;
} Cli;


typedef struct {
    bool required;         // argument must be provided if set
    Str value;             // default value of argument
    StrSpan aliases;       // aliases that map to the same option
    Cli *cli;              // cli context to store options         [default: uses global cli context]
} CliStrOpt;
// Str *cli_str(name, help, ...)
static Str *cli_str_opt(Str name, Str help, CliStrOpt opt);

typedef struct {
    bool required;
    int64_t value;
    StrSpan aliases;
    Cli *cli;
} CliIntOpt;
// int64_t *cli_int(name, help, ...)
static int64_t *cli_i64_opt(Str name, Str help, CliIntOpt opt);

typedef struct {
    bool takes_arg;   // whether to take an argument, supported arguments: `1`, `0`, `y[es]`, `n[o]` `true`, `false` (case insensitive)
    bool required;
    bool value;
    StrSpan aliases;
    Cli *cli;
} CliBoolOpt;
// bool *cli_bool(name, help, ...)
static bool *cli_bool_opt(Str name, Str help, CliBoolOpt opt);

typedef struct {
    bool required;
    double value;
    StrSpan aliases;
    Cli *cli;
} CliDoubleOpt;
// double *cli_double(name, help, ...)
static double *cli_double_opt(Str name, Str help, CliDoubleOpt opt);

// TODO: maybe add support for default list values
// However it might not really be needed for most use cases of list
//
// If added should probably be a StrSpan. During the validation stage,
// if there are default values they will be added if there are missing string
// values.
// For example, cli_list(/* ... */, .nargs=3, .value=str_span("a", "b", "c", "d", "e"))
// and -list=x,y,z will result in list being ["x", "y", "z", "d", "e"]
// Storing the default value as a StrSpan will allow easily copying the items,
// starting from a particular index like mentioned above
#define CLI_NARGS_INF -1
typedef struct {
    bool required;     // if set then checks that exactly `nargs` arguments are provided, otherwise
                       // less than `nargs` arguments are allowed, but not any more [default: false]

    int32_t nargs;     // no. of arguments to take [default: -1 or `CLI_NARGS_INF` for no limit]
    StrSpan aliases;
    Cli *cli;
} CliListStrOpt;
// StrList *cli_list(name, help, ...)
static StrList *cli_list_str_opt(Str name, Str help, CliListStrOpt opt);


typedef struct {
    Cli *cli;             // cli context to store options         [default: uses global cli context]
    Str help;             // help text for the program as a whole
    bool ignore_first;    // whether to ignore the first argument (usually the name of the executable) [defaults to false and consumes it]
    Str executable;       // this is only used when `ignore_first` is true to set the executable name manually
} CliParseOpt;
// bool cli_parse_args(argc, argv, ...);
static bool cli_parse_args_opt(int argc, char **argv, CliParseOpt opt);

static void cli_free();             // Free the global CLI context
static void clic_free(Cli *cli);

typedef struct {
    Cli *cli;
} CliOpt;

// Get the help text for the provided options
#define cli_help_text(arena, ...) cli_help_text_opt((arena), (CliOpt){ .cli = &global_cli, __VA_ARGS__ })
static Str cli_help_text_opt(Arena *arena, CliOpt opt);

// Get a formatted string of the list of all cli options (useful if making a custom help function)
#define cli_options_list(arena, ...) cli_options_list_opt((arena), (CliOpt){ .cli = &global_cli, __VA_ARGS__ })
static Str cli_options_list_opt(Arena *arena, CliOpt opt);

// Check if the help flag was set (for auto-help)
static bool clic_help_was_set(Cli *cli);

// Get the type of a CliArg as a Str
static Str cli_arg_type_to_str(CliArgType type);

// Lower level function to directly access the options table by name
static CliArg *cli_arg_by_name(Cli *cli, Str name);


#define cli_arg_from_var(var)                            \
    _Generic((var),                                      \
        Str *:      parent_of(CliArg, as_str,    (var)), \
        int64_t *:  parent_of(CliArg, as_int,    (var)), \
        bool *:     parent_of(CliArg, as_bool,   (var)), \
        double *:   parent_of(CliArg, as_double, (var)), \
        StrList *:  parent_of(CliArg, as_list,   (var))  \
    )


// Convenience macros for operating on variables returned by `cli_*` functions
#define cli_var_name(var) cli_arg_from_var((var))->name
#define cli_var_was_set(var) cli_arg_from_var((var))->was_set

// Convenience macro for auto-help on global cli 
#define cli_help_was_set() clic_help_was_set(&global_cli)

// Get global cli fields
#define cli_executable() global_cli.executable
#define cli_meta_args()  global_cli.meta_args
#define cli_pos_args()  global_cli.pos_args

// Iterate over each option
#define clic_foreach(cli, arg)                  \
    for (CliArg *arg = (cli)->args;             \
        arg < (cli)->args + (cli)->args_length; \
        arg++)                                  \

// Iterate over each positional and meta arguments
#define clic_args_foreach(cli, arg)      strlist_foreach(&(cli)->pos_args, arg)
#define clic_meta_args_foreach(cli, arg) strlist_foreach(&(cli)->meta_args, arg)

// Iteration functions for global CLI
#define cli_foreach(arg)            clic_foreach(&global_cli, arg)
#define cli_args_foreach(arg)       clic_args_foreach(&global_cli, arg)
#define cli_meta_args_foreach(arg)  clic_meta_args_foreach(&global_cli, arg)


threadvar Cli global_cli = {0};

#define cli_parse_args(argc, argv, ...)                \
    cli_parse_args_opt((argc), (argv), (CliParseOpt) { \
        .cli = &global_cli,                            \
        __VA_ARGS__                                    \
    })


#define cli_str(name, help, ...)              \
    cli_str_opt((name), (help), (CliStrOpt) { \
        .cli = &global_cli,                   \
        __VA_ARGS__                           \
    })

#define cli_i64(name, help, ...)             \
    cli_i64_opt((name), (help), (CliIntOpt){ \
        .cli = &global_cli,                  \
        __VA_ARGS__                          \
    })

#define cli_bool(name, help, ...)              \
    cli_bool_opt((name), (help), (CliBoolOpt){ \
        .cli = &global_cli,                    \
        __VA_ARGS__                            \
    })

#define cli_double(name, help, ...)                \
    cli_double_opt((name), (help), (CliDoubleOpt){ \
        .cli = &global_cli,                        \
        __VA_ARGS__                                \
    })

#define cli_list(name, help, ...)                     \
    cli_list_str_opt((name), (help), (CliListStrOpt){ \
        .cli = &global_cli,                           \
        .nargs = CLI_NARGS_INF,                       \
        __VA_ARGS__                                   \
    })


static void cli__init(Arena *arena, Cli *cli) {
    cli->exp = 3;
    for (; (1 << cli->exp) - (1 << (cli->exp - 3)) < CLI_MAX_OPTIONS; cli->exp++) {}
    cli->slots = arena_push(arena, CliSlot, 1LL << cli->exp);
    cli->args = arena_push(arena, CliArg, CLI_MAX_OPTIONS);
}


static void cli_free() {
    arena_free(global_cli.arena);
    mem_clear(&global_cli);
}

// Doesnt actually free the memory as that is stored on an arena
static void clic_free(Cli *cli) {
    mem_clear(cli);
}

static int32_t cli__iter_step(uint64_t hash, int exp, int32_t index) {
    uint32_t mask = ((uint32_t)1 << exp) - 1;
    uint32_t step = (uint32_t)(hash >> (64 - exp)) | 1;
    return (index + step) & mask;
}

static void cli__insert(Arena *arena, Cli *cli, Str key, uint32_t value) {
    if (cli->slots == NULL) {
        cli__init(arena, cli);
    }
    assertf(cli->slots_length + 1 < (uint32_t)(1 << cli->exp), "cli__insert: option table capacity exceeded!");

    uint64_t hash = str_hash(key);
    for (uint32_t i = (uint32_t)hash;;) {
        i = cli__iter_step(hash, cli->exp, i);
        if (cli->slots[i].arg_name.length == 0) {
            cli->slots[i] = (CliSlot){
                .arg_name = key,
                .arg_index = value
            };
            cli->slots_length += 1;
            break;
        }
    }
}

static int32_t cli__push_arg(Arena *arena, Cli *cli, CliArg arg) {
    if (cli->args == NULL) {
        cli__init(arena, cli);
    }

    assertf(cli->slots_length < CLI_MAX_OPTIONS, "cli__push_arg: args array capacity exceeded!");
    cli->args[cli->args_length++] = arg;
    return cli->args_length - 1;
}

static uint32_t *cli__lookup(Cli *cli, Str key) {
    uint64_t hash = str_hash(key);
    for (uint32_t i = (uint32_t)hash;;) {
        i = cli__iter_step(hash, cli->exp, i);
        if (cli->slots[i].arg_name.length == 0) {
            return NULL;
        }
        if (str_eq(key, cli->slots[i].arg_name)) {
            return &cli->slots[i].arg_index;
        }
    }
}


static Str *cli_str_opt(Str name, Str help, CliStrOpt opt) {
    CliArg arg = {
        .name        = name,
        .help        = help,
        .aliases     = opt.aliases,
        .type        = CliArg_Str,
        .as_str      = opt.value,
        .default_str = opt.value,
        .nargs       = 1,
        .required    = opt.required
    };

    if (!opt.cli->arena) opt.cli->arena = arena_init();

    int32_t index = cli__push_arg(opt.cli->arena, opt.cli, arg);
    assertf(cli__lookup(opt.cli, name) == NULL, "redefinition of option: '%.*s'", SArg(name));
    cli__insert(opt.cli->arena, opt.cli, name, index);
    span_foreach(&opt.aliases, alias) {
        // TODO: log all the alias conflicts with "redefinition of alias for option: '-foo' was first seen in option: '-bar'"
        // assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of alias: '-%.*s', for option: '-%.*s', first seen for option: '-%.*s'",
        // SArg(*alias), SArg(arg.name), SArg(cli_arg_by_name(opt.cli, *alias)->name));

        assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of option: '%.*s'", SArg(name));
        cli__insert(opt.cli->arena, opt.cli, *alias, index);
    }

    return &opt.cli->args[index].as_str;
}

static int64_t *cli_i64_opt(Str name, Str help, CliIntOpt opt) {
    CliArg arg = {
        .name        = name,
        .help        = help,
        .aliases     = opt.aliases,
        .type        = CliArg_Int,
        .as_int      = opt.value,
        .default_int = opt.value,
        .nargs       = 1,
        .required    = opt.required,
    };

    if (!opt.cli->arena) opt.cli->arena = arena_init();

    int32_t index = cli__push_arg(opt.cli->arena, opt.cli, arg);
    assertf(cli__lookup(opt.cli, name) == NULL, "redefinition of option: '%.*s'", SArg(name));
    cli__insert(opt.cli->arena, opt.cli, name, index);
    span_foreach(&opt.aliases, alias) {
        assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of option: '%.*s'", SArg(name));
        cli__insert(opt.cli->arena, opt.cli, *alias, index);
    }

    return &opt.cli->args[index].as_int;
}

static bool *cli_bool_opt(Str name, Str help, CliBoolOpt opt) {
    CliArg arg = {
        .name         = name,
        .help         = help,
        .aliases      = opt.aliases,
        .type         = CliArg_Bool,
        .as_bool      = opt.value,
        .default_bool = opt.value,
        .nargs        = opt.takes_arg,
        .required     = opt.required,
    };

    if (!opt.cli->arena) opt.cli->arena = arena_init();

    int32_t index = cli__push_arg(opt.cli->arena, opt.cli, arg);
    assertf(cli__lookup(opt.cli, name) == NULL, "redefinition of option: '%.*s'", SArg(name));
    cli__insert(opt.cli->arena, opt.cli, name, index);
    span_foreach(&opt.aliases, alias) {
        assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of option: '%.*s'", SArg(name));
        cli__insert(opt.cli->arena, opt.cli, *alias, index);
    }

    return &opt.cli->args[index].as_bool;
}

static double *cli_double_opt(Str name, Str help, CliDoubleOpt opt) {
    CliArg arg = {
        .name           = name,
        .help           = help,
        .aliases        = opt.aliases,
        .type           = CliArg_Double,
        .as_double      = opt.value,
        .default_double = opt.value,
        .nargs          = 1,
        .required       = opt.required,
    };

    if (!opt.cli->arena) opt.cli->arena = arena_init();

    int32_t index = cli__push_arg(opt.cli->arena, opt.cli, arg);
    assertf(cli__lookup(opt.cli, name) == NULL, "redefinition of option: '%.*s'", SArg(name));
    cli__insert(opt.cli->arena, opt.cli, name, index);
    span_foreach(&opt.aliases, alias) {
        assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of option: '%.*s'", SArg(name));
        cli__insert(opt.cli->arena, opt.cli, *alias, index);
    }

    return &opt.cli->args[index].as_double;
}

static StrList *cli_list_str_opt(Str name, Str help, CliListStrOpt opt) {
    CliArg arg = {
        .name     = name,
        .help     = help,
        .aliases  = opt.aliases,
        .type     = CliArg_List,
        .nargs    = opt.nargs,
        .required = opt.required,
    };

    if (!opt.cli->arena) opt.cli->arena = arena_init();

    int32_t index = cli__push_arg(opt.cli->arena, opt.cli, arg);
    assertf(cli__lookup(opt.cli, name) == NULL, "redefinition of option: '%.*s'", SArg(name));
    cli__insert(opt.cli->arena, opt.cli, name, index);
    span_foreach(&opt.aliases, alias) {
        assertf(cli__lookup(opt.cli, *alias) == NULL, "redefinition of option: '%.*s'", SArg(name));
        cli__insert(opt.cli->arena, opt.cli, *alias, index);
    }

    return &opt.cli->args[index].as_list;
}

static bool cli__parse_value(Arena *arena, CliArg *cli_arg, Str key, Str value, bool ignore) {
    bool result = false;

    Temp tmp = arena_temp_excl(arena);

    switch (cli_arg->type) {
        case CliArg_Str: {
            if (!ignore) {
                cli_arg->as_str = value;
                cli_arg->was_set = true;
            }
            cli_arg->found_args = 1;
        } break;
        case CliArg_Int: {
            char *endptr;
            // TODO: make a custom strtoll function
            // Since arg comes from a C String, doing this should be fine as it has a NULL terminator at the end
            int64_t num = strtoll(value.data, &endptr, 10);
            if (endptr != value.data + value.length) {
                migi_log(Log_Error, "expected value of type int for option: '-%.*s' but got: '%.*s'",
                        SArg(key), SArg(value));
                goto end;
            }
            if (!ignore) {
                cli_arg->as_int = num;
                cli_arg->was_set = true;
            }
            cli_arg->found_args = 1;
        } break;
        case CliArg_Bool: {
            bool bool_value = false;
            int32_t found_args = 0;

            Str arg_lower = str_to_lower(tmp.arena, value);
            if (str_eq_any(arg_lower, S("1"), S("y"), S("yes"), S("true"))) {
                bool_value = true;
                found_args = 1;
            } else if (str_eq_any(arg_lower, S("0"), S("n"), S("no"), S("false"))) {
                bool_value = false;
                found_args = 1;
            } else if (cli_arg->nargs == 0) {
                // flag variables that take no arguments
                bool_value = true;
                found_args = CLI_BOOL_FOUND;
            } else {
                migi_log(Log_Error, "expected value of type bool for option: '-%.*s' "
                        "(supported values are: 1/0, y[es]/n[o], true/false) but got: '%.*s'",
                        SArg(key), SArg(value));
                goto end;
            }
            if (!ignore) {
                cli_arg->as_bool = bool_value;
                cli_arg->was_set = true;
            }
            cli_arg->found_args = found_args;
        } break;
        case CliArg_Double: {
            char *endptr;
            // TODO: make a custom strtod function
            // Since arg comes from a C String, doing this should be fine as it has a NULL terminator at the end
            double num = strtod(value.data, &endptr);
            if (endptr != value.data + value.length) {
                migi_log(Log_Error, "expected value of type double for option: '-%.*s' but got: '%.*s'",
                        SArg(key), SArg(value));
                goto end;
            }
            if (!ignore) {
                cli_arg->as_double = num;
                cli_arg->was_set = true;
            }
            cli_arg->found_args = 1;
        } break;
        case CliArg_List: {
            StrCut values_cut = str_cut(value, S(","));
            StrList items = {0};
            Str prev_tail = {0};
            do {
                if (values_cut.head.length == 0) {
                    migi_log(Log_Error, "empty argument passed to list option: '-%.*s'", SArg(cli_arg->name));
                    goto end;
                }
                strlist_push(arena, &items, values_cut.head);
                prev_tail = values_cut.tail;
                values_cut = str_cut(values_cut.tail, S(","));
            } while (values_cut.found);

            if (prev_tail.length != 0) {
                strlist_push(arena, &items, prev_tail);
            }
            if (!ignore) {
                strlist_extend(&cli_arg->as_list, &items);
                cli_arg->was_set = true;
            }
            cli_arg->found_args += (int32_t)items.length;
        } break;
        default:
            migi_unreachable();
    }

    result = true;
end:
    arena_temp_release(tmp);
    return result;
}

static CliArg *cli_arg_by_name(Cli *cli, Str name) {
    uint32_t *arg_index = cli__lookup(cli, name);
    if (arg_index == NULL) {
        migi_log(Log_Error, "unknown option: '-%.*s'", SArg(name));
        return NULL;
    }
    return &cli->args[*arg_index];
}

// Validation for required arguments
static bool cli__validate_args(Cli *cli) {
    clic_foreach(cli, arg) {
        if (arg->type == CliArg_List) {
            if (arg->required && arg->nargs != CLI_NARGS_INF && arg->nargs != arg->found_args) {
                migi_log(Log_Error, "too %s arguments for option: '-%.*s', expected %d but got %d",
                        arg->found_args < arg->nargs? "few": "many",
                        SArg(arg->name), arg->nargs, arg->found_args);
                return false ;
            } else if ((size_t)arg->nargs < arg->as_list.length) {
                migi_log(Log_Error, "too many arguments for option: '-%.*s', expected %d but got %zu",
                        SArg(arg->name), arg->nargs, arg->as_list.length);
                return false ;
            }
        } else if (arg->required && arg->found_args == 0) {
            migi_log(Log_Error, "option: '-%.*s' is required but was not provided", SArg(arg->name));
            return false ;
        }
    }

    return true;
}


static bool cli_parse_args_opt(int argc, char **argv, CliParseOpt opt) {
    bool result = true;

    Temp tmp = arena_temp();

    Arena *cli_arena = opt.cli->arena;
    if (!cli_arena) cli_arena = arena_init();

    if (opt.cli->slots == NULL) {
        cli__init(cli_arena, opt.cli);
    }

    // Insert help option and handle it if it wasnt provided
    bool handle_help_flag = false;
    if (!cli__lookup(opt.cli, S("help"))) {
        cli_bool_opt(S("help"), S("show this help message"),
            (CliBoolOpt){
                .aliases = str_span_new(cli_arena, S("h")),
                .cli     = opt.cli,
        });
        handle_help_flag = true;
    }

    opt.cli->help = opt.help;

    // Parse the first arg as executable if not asked to ignore
    int i = 0;
    opt.cli->executable = (!opt.ignore_first)? str_from_cstr(argv[i++]): opt.executable;
    for (; i < argc; i++) {
        Str arg = str_from_cstr(argv[i]);
        if (arg.length == 0) continue;

        // parse as a positional argument
        if (arg.data[0] != '-') {
            strlist_push(cli_arena, &opt.cli->pos_args, arg);
            continue;
        }

        // `-` on its own is invalid, skip it
        if (arg.length == 1) continue;
        Str key = str_skip(arg, 1);

        bool ignore = false;
        // if the option is `--` parse everything after it as meta arguments
        if (key.data[0] == '-') {
            i++;
            while (i < argc) {
                strlist_push_cstr(cli_arena, &opt.cli->meta_args, argv[i++]);
            }
            break;

        // ignore options that begin with -/
        // Eg. `-/foo 1` is parsed and type checked but the value is ultimately ignored
        // Idea from: https://github.com/tsoding/flag.h
        } else if (key.data[0] == '/') {
            ignore = true;
            key = str_skip(key, 1);

            // `-/` on its own is invalid, skip it
            if (key.length == 0) {
                continue;
            }
        }

        StrCut cut = str_cut(key, S("="));
        Str value = str_zero();
        CliArg *cli_arg = NULL;
        // -opt foo
        if (!cut.found) {
            cli_arg = cli_arg_by_name(opt.cli, key);
            if (!cli_arg) goto_end_with(false);

            if (cli_arg->nargs != 0) {
                if (i + 1 == argc) {
                    migi_log(Log_Error, "expected argument after option: '%.*s'", SArg(key));
                    goto_end_with(false);
                }
                // Consume the next argument as the value
                value = str_from_cstr(argv[++i]);
            }

        // -opt=foo
        } else {
            key = cut.head;
            value = cut.tail;
            cli_arg = cli_arg_by_name(opt.cli, key);
            if (!cli_arg) goto_end_with(false);

            // NOTE: `-opt="foo,bar"` is currently parsed like [`foo`, `bar`]
            // However since quotes are handled by the shell, by the time the program
            // gets access to the `argv` array, they have already been removed.
            // This makes it impossible to check for this case.

            if (value.length == 0) {
                migi_log(Log_Error, "expected value after: '-%.*s='", SArg(key));
                goto_end_with(false);
            }
        }

        if (!cli__parse_value(cli_arena, cli_arg, key, value, ignore)) {
            goto_end_with(false);
        }
    }

    if (!cli__validate_args(opt.cli)) goto_end_with(false);

end:
    if (handle_help_flag) {
        uint32_t *help_index = cli__lookup(opt.cli, S("help"));
        assertf(help_index, "will never return NULL as 'help' was explicitly added");

        // Print help if there was an error or `-h` was explicitly specified
        if (!result || opt.cli->args[*help_index].as_bool) {
            fprintf(stderr, "%.*s", SArg(cli_help_text_opt(tmp.arena, (CliOpt){ .cli = opt.cli })));
        }
    }
    arena_temp_release(tmp);
    return result;
}

static Str cli_arg_type_to_str(CliArgType type) {
    switch (type) {
        case CliArg_None:   return S("NONE");
        case CliArg_Str:    return S("str");
        case CliArg_Int:    return S("int");
        case CliArg_Bool:   return S("bool");
        case CliArg_Double: return S("float");
        case CliArg_List:   return S("list");
    }
    migi_unreachable();
}


static Str cli_options_list_opt(Arena *arena, CliOpt opt) {
    Temp tmp = arena_temp_excl(arena);
    StrList options = {0};
    size_t max_option_length = 0;
    StrBuilder options_sb = {.arena=tmp.arena};
    clic_foreach(opt.cli, arg) {
        span_foreach(&arg->aliases, alias) {
            sb_pushf(&options_sb, "-%.*s, ", SArg(*alias));
        }

        if (arg->nargs == 0) {
            sb_pushf(&options_sb, "-%.*s", SArg(arg->name));
        } else if (arg->nargs == 1) {
            sb_pushf(&options_sb, "-%.*s <%.*s>",
                    SArg(arg->name), SArg(cli_arg_type_to_str(arg->type)));
        } else if (arg->nargs > 1) {
            sb_pushf(&options_sb, "-%.*s <str[%d]>", SArg(arg->name), arg->nargs);
        } else if (arg->nargs == CLI_NARGS_INF) {
            sb_pushf(&options_sb, "-%.*s <str[..]>", SArg(arg->name));
        }

        if (arg->required) {
            sb_push(&options_sb, S(" (required)"));
        }

        max_option_length = max_of(options_sb.length, (int64_t)max_option_length);
        Str option = sb_to_str(&options_sb);
        strlist_push(tmp.arena, &options, option);
    }

    size_t i = 0;
    StrBuilder options_list = {.arena=arena};
    strlist_foreach(&options, option) {
        CliArg arg = opt.cli->args[i++];
        sb_push(&options_list, S("  "));
        sb_push(&options_list, option->string);

        int min_space_count = 5;
        size_t space_count = min_space_count + max_option_length - option->string.length;
        sb_pushf(&options_list, "%*.s%.*s", (int)space_count, " ", SArg(arg.help));

        switch (arg.type) {
            case CliArg_Str: {
                if (arg.default_str.length) {
                    sb_pushf(&options_list, " [default: %.*s]", SArg(arg.default_str));
                }
            } break;
            case CliArg_Int:  {
                if (arg.default_int) {
                    sb_pushf(&options_list, " [default: %"PRId64"]", arg.default_int);
                }
            } break;
            case CliArg_Bool:  {
                if (arg.default_bool) {
                    sb_pushf(&options_list, " [default: %s]", bool_to_cstr(arg.default_bool));
                }
            } break;
            case CliArg_Double: {
                if (arg.default_double) {
                    sb_pushf(&options_list, " [default: %.3f]", arg.default_double);
                }
            } break;

            case CliArg_List:  /* no default value for lists */ break;
            case CliArg_None:   migi_unreachable();
        }
        sb_push_char(&options_list, '\n');
    }
    arena_temp_release(tmp);

    return sb_to_str(&options_list);
}

static Str cli_help_text_opt(Arena *arena, CliOpt opt) {
    Temp tmp = arena_temp_excl(arena);
    Cli *cli = opt.cli;
    StrBuilder help_text = {.arena=arena};

    sb_pushf(&help_text, "usage: %.*s [OPTIONS]\n", SArg(cli->executable));
    if (cli->help.length != 0) {
        sb_pushf(&help_text, "\n%.*s\n\n", SArg(cli->help));
    }

    if (cli->args_length > 0) {
        sb_push(&help_text, S("Options:\n"));
        // Since the same arena that is backing `help_text` is passed into `cli_options_list_opt`,
        // the `StrBuilder`'s can simply be increased by the length of the pushed string
        help_text.length += cli_options_list_opt(arena, opt).length;
    }

    sb_push_char(&help_text, '\n');
    arena_temp_release(tmp);
    return sb_to_str(&help_text);
}


static bool clic_help_was_set(Cli *cli) {
    CliArg *arg = cli_arg_by_name(cli, S("help"));
    return arg && arg->was_set;
}



#endif // MIGI_CLI_PARSE_NEW_H

#ifdef MIGI_INCLUDE_RANDOM

#ifndef MIGI_RANDOM_H
#define MIGI_RANDOM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// NOTE: MIGI_DONT_AUTO_SEED_RNG can be defined to allow the user to manually seed
// the RNG before calling it for the first time.
// This is helpful when the user wants to control the seed, or if checking
// the seed state on each call of random appears to be slow
//
// When this constant is not defined (default) the RNG will be seeded when 
// any of the `rand_*` functions are called for the first time.
// By default, it is seeded with the UNIX timestamp from time(NULL)
//
// NOTE: All of these functions also take an "optional" `rng` parameter through the
// macro trick. If it is not passed in then the global RNG is used
// For example,
//     `rand_random(.rng = &my_rng)` // uses my_rng
//     `rand_random()`               // uses the global rng


#ifndef MIGI_DONT_AUTO_SEED_RNG
#include <time.h>
#include <stdbool.h>
#endif

#define MIGI_RNG_STATE_LEN 4
typedef struct {
    uint64_t state[MIGI_RNG_STATE_LEN];
    double prev_normal_distr;           // last normal distribution value, cached for efficiency
#ifndef MIGI_DONT_AUTO_SEED_RNG
    bool is_seeded;
#endif
} Rng;

threadvar Rng MIGI_GLOBAL_RNG;

typedef struct {
    Rng *rng;
} RandOpt;

// Reset RNGs
#define rand_rng_reset(...) rand_rng_reset_opt((RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static void rand_rng_reset_opt(RandOpt opt);

// Set the global RNG to `rng`, and return the old one
static Rng rand_rng_set_global(Rng rng);

// Seed RNGs
#define rand_rng_seed(seed, ...) rand_rng_seed_opt(seed, (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static void rand_rng_seed_opt(uint64_t seed, RandOpt opt);

// Random Generation Functions
static uint64_t xoshiro256_starstar(uint64_t state[MIGI_RNG_STATE_LEN]);
static uint64_t xoshiro256_plus(uint64_t state[MIGI_RNG_STATE_LEN]);
// Used for initialising the seed
static uint64_t splitmix64(uint64_t x);

// Return a random unsigned 64 bit integer
#define rand_random(...) rand_random_opt((RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static uint64_t rand_random_opt(RandOpt opt);

// Return a random float/double in the range [0, 1]
// 0 <= num <= 1
#define rand_float(...) rand_float_opt((RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
#define rand_double(...) rand_double_opt((RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static float rand_float_opt(RandOpt opt);
static double rand_double_opt(RandOpt opt);

// Return a random number in the range [min, max]
// min <= num <= max
#define rand_range(min, max, ...) rand_range_opt((min), (max), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
#define rand_range_float(min, max, ...) rand_range_float_opt((min), (max), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
#define rand_range_double(min, max, ...) rand_range_double_opt((min), (max), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static int64_t rand_range_opt(int64_t min, int64_t max, RandOpt opt);
static float rand_range_float_opt(float min, float max, RandOpt opt);
static double rand_range_double_opt(double min, double max, RandOpt opt);

// Return a random integer in the range [min, max)
// min <= num < max
#define rand_range_exclusive(min, max, ...) rand_range_exclusive_opt((min), (max), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static int64_t rand_range_exclusive_opt(int64_t min, int64_t max, RandOpt opt);

// Fill passed in buffer with random bytes
#define rand_fill(array, type, size, ...) \
    rand_fill_bytes_opt((byte *)(array), sizeof(type)*(size), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
#define rand_fill_bytes(buf, size, ...) rand_fill_bytes_opt((buf), (size), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static void rand_fill_bytes_opt(void *buf, size_t size, RandOpt opt);

// Shuffle elements of buffer
#define rand_shuffle(array, type, size, ...) \
    rand_shuffle_bytes((byte *)(array), sizeof(type), (size), (RandOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__})
static void rand_shuffle_bytes(byte *buf, size_t elem_size, size_t size, RandOpt opt);


typedef struct {
    double *weights;
    Rng *rng;
} RandChooseOpt;

// Choose a random element from an designated initializer or a static array
// Examples:
//
// Str s = rand_choose((Str []){S("foo"), S("bar"), S("baz"), S("hello"), S("world")});
//
// int foo[] = {10, 20, 30, 40, 50, 60, 70, 80, 90};
// int num = rand_choose(foo);
#define randr_choose(rng, ...) \
    ((__VA_ARGS__)[rand_range_exclusive_opt(0, sizeof((__VA_ARGS__))/sizeof((__VA_ARGS__)[0]), (RandOpt){.rng = rng})])

#define rand_choose(...) \
    ((__VA_ARGS__)[rand_range_exclusive_opt(0, sizeof((__VA_ARGS__))/sizeof((__VA_ARGS__)[0]), (RandOpt){.rng = &MIGI_GLOBAL_RNG})])


// Choose a random element from an array by weight
// If no weights are passed in, then all elements have equal weightage
static byte *rand_choose_bytes(byte *buf, size_t elem_size, size_t len, RandChooseOpt opt);
#define rand_choose_ex(array, type, len, ...) \
    *(type *)(rand_choose_bytes((byte *)(array), sizeof(type), len, (RandChooseOpt){.rng = &MIGI_GLOBAL_RNG, __VA_ARGS__}))


// Mean and Standard Deviation for normal distribution
// The default values are 0.0 and 1.0 respectively which
// gives the standard normal distribution
typedef struct {
    double mean;
    double standard_deviation;
    Rng *rng;
} RandNormalOpt;

// Generate normally distributed doubles
static double rand_normal_opt(RandNormalOpt opt);
#define rand_normal(...) rand_normal_opt( \
    (RandNormalOpt){ .mean = 0.0, .standard_deviation = 1.0, .rng = &MIGI_GLOBAL_RNG, __VA_ARGS__ })




static void rand_rng_reset_opt(RandOpt opt) {
    mem_clear(opt.rng);
}

static Rng rand_rng_set_global(Rng rng) {
    Rng prev_rng = MIGI_GLOBAL_RNG;
    MIGI_GLOBAL_RNG = rng;
    return prev_rng;
}

static void rand_rng_seed_opt(uint64_t seed, RandOpt opt) {
    for (size_t i = 0; i < MIGI_RNG_STATE_LEN; i++) {
        opt.rng->state[i] = splitmix64(seed);
    }
    opt.rng->prev_normal_distr = NAN;
#ifndef MIGI_DONT_AUTO_SEED_RNG
    MIGI_GLOBAL_RNG.is_seeded = true;
#endif
}


// xoshiro256** algorithm
static uint64_t xoshiro256_starstar(uint64_t state[MIGI_RNG_STATE_LEN]) {
    const uint64_t result = rotate_left(state[1] * 5, 7) * 9;

    const uint64_t t = state[1] << 17;

    state[2] ^= state[0];
    state[3] ^= state[1];
    state[1] ^= state[2];
    state[0] ^= state[3];

    state[2] ^= t;
    state[3] = rotate_left(state[3], 45);
    return result;
}

// xoshiro256+ algorithm
// used for floating point generation
static uint64_t xoshiro256_plus(uint64_t state[MIGI_RNG_STATE_LEN]) {
    const uint64_t result = state[0] + state[3];

    const uint64_t t = state[1] << 17;

    state[2] ^= state[0];
    state[3] ^= state[1];
    state[1] ^= state[2];
    state[0] ^= state[3];

    state[2] ^= t;
    state[3] = rotate_left(state[3], 45);
    return result;
}


static uint64_t splitmix64(uint64_t x) {
    uint64_t z = (x += 0x9e3779b97f4a7c15);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
    return z ^ (z >> 31);
}


static uint64_t rand_random_opt(RandOpt opt) {
#ifndef MIGI_DONT_AUTO_SEED_RNG
    if (!MIGI_GLOBAL_RNG.is_seeded) rand_rng_seed_opt(time(NULL), opt);
#endif
    return xoshiro256_starstar(opt.rng->state);
}

static float rand_float_opt(RandOpt opt) {
#ifndef MIGI_DONT_AUTO_SEED_RNG
    if (!MIGI_GLOBAL_RNG.is_seeded) rand_rng_seed_opt(time(NULL), opt);
#endif
    return (float)xoshiro256_plus(opt.rng->state) / (float)UINT64_MAX;
}

static double rand_double_opt(RandOpt opt) {
#ifndef MIGI_DONT_AUTO_SEED_RNG
    if (!MIGI_GLOBAL_RNG.is_seeded) rand_rng_seed_opt(time(NULL), opt);
#endif
    return (double)xoshiro256_plus(opt.rng->state) / (double)UINT64_MAX;
}

static int64_t rand_range_opt(int64_t min, int64_t max, RandOpt opt) {
    return (int64_t)floorf(rand_float_opt(opt) * (max - min + 1) + min);
}

static int64_t rand_range_exclusive_opt(int64_t min, int64_t max, RandOpt opt) {
    return (int64_t)floorf(rand_float_opt(opt) * (max - min) + min);
}

static double rand_range_double_opt(double min, double max, RandOpt opt) {
    return rand_double_opt(opt) * (max - min) + min;
}

static float rand_range_float_opt(float min, float max, RandOpt opt) {
    return (rand_float_opt(opt) * (max - min) + min);
}

static void rand_fill_bytes_opt(void *buf, size_t size, RandOpt opt) {
    byte *dest = (byte *)buf;
    for (size_t i = 0; i < size; i+=8) {
        uint64_t rand = rand_random_opt(opt);
        for (size_t j = 0; i+j < size && j < 8; j++) {
            dest[i + j] = (rand >> (56 - 8*j)) & 0xFF;
        }
    }

}

static void rand_shuffle_bytes(byte *buf, size_t elem_size, size_t size, RandOpt opt) {
    Temp tmp = arena_temp();
    byte *temp_buf = arena_push(tmp.arena, byte, elem_size, .zeroed=false);

    // Fisher-Yates Shuffle
    for (size_t i = 0; i < size - 2; i++) {
        int64_t j = rand_range_exclusive_opt(i, size, opt);

        memcpy(temp_buf, &buf[elem_size*i], elem_size);
        memcpy(&buf[elem_size*i], &buf[elem_size*j], elem_size);
        memcpy(&buf[elem_size*j], temp_buf, elem_size);
    }
    arena_temp_release(tmp);
}

static byte *rand_choose_bytes(byte *buf, size_t elem_size, size_t len, RandChooseOpt opt) {
    RandOpt rand_opt = { .rng = opt.rng };

    if (!opt.weights) {
        size_t i = rand_range_exclusive_opt(0, len, rand_opt);
        return buf + elem_size*i;
    }

    double total_weight = 0;
    for (size_t i = 0; i < len; i++) {
        total_weight += opt.weights[i];
    }
    double choice = rand_float_opt(rand_opt) * total_weight;
    size_t i = 0;
    for (; i < len; i++) {
        if (choice <= opt.weights[i]) {
            break;
        }
        choice -= opt.weights[i];
    }
    return buf + elem_size*i;
}


// Box-Muller Transform to convert uniform distribution to normal distribution
// Taken from: https://en.wikipedia.org/wiki/Box%E2%80%93Muller_transform#C++
static double rand_normal_opt(RandNormalOpt opt) {
    if (!isnan(opt.rng->prev_normal_distr)) {
        double r = opt.rng->prev_normal_distr;
        opt.rng->prev_normal_distr = NAN;
        return r;
    }

    RandOpt rand_opt = { .rng = opt.rng };

    double u1 = 1.0, u2 = 0.0;
    do {
        u1 = rand_double_opt(rand_opt);
    }
    while (u1 == 0);
    u2 = rand_double_opt(rand_opt);

    double mag = opt.standard_deviation * sqrt(-2.0 * log(u1));
    double z0  = mag * cos(TAU * u2) + opt.mean;
    double z1  = mag * sin(TAU * u2) + opt.mean;
    opt.rng->prev_normal_distr = z1;
    return z0;
}


#endif // MIGI_RANDOM_H

#endif // #ifdef MIGI_INCLUDE_RANDOM

#ifdef MIGI_INCLUDE_FILESYSTEM

#ifndef MIGI_FILEPATH_H
#define MIGI_FILEPATH_H

// TODO: make it so that backslashes are only handled when parsing paths,
// but functions like path_push, path_cannonicalize etc. always use forward slashes
// in the paths they create


static Str path_dirname(Str path, Str dir_sep);
static Str path_basename(Str path, Str dir_sep);
static Str path_push(Arena *a, Str path, Str dir_sep, Str new_elem);
static Str path_cannonicalize(Arena *arena, Str path, Str dir_sep);

static Str path_basename(Str path, Str dir_sep) {
    StrCut cut = str_cut_opt(path, dir_sep, Cut_Any|Cut_Reverse);
    return cut.head;
}

static Str path_dirname(Str path, Str dir_sep) {
    StrCut cut = str_cut_opt(path, dir_sep, Cut_Any|Cut_Reverse);
    return cut.found? cut.tail: S("/");
}

static Str path_push(Arena *a, Str path, Str dir_sep, Str new_elem) {
    path = str_cat(a, path, dir_sep);
    return str_cat(a, path, new_elem);
}

typedef struct StrNodeDll StrNodeDll;
struct StrNodeDll {
    Str string;
    StrNodeDll *next, *prev;
};

static Str path_cannonicalize(Arena *a, Str path, Str dir_sep) {
    if (path.length == 0) return path;

    Str header = {0};        // Windows drive letter, or `file:`, `http:`, etc.
    Str drive_sep = S(":");  // Windows drive seperator, should also work for URLs
    for (size_t i = 0; i < path.length; i++) {
        if (path.data[i] == dir_sep.data[0]) break;

        if (path.data[i] == drive_sep.data[0]) {
            header = str_take(path, i + drive_sep.length);
            path = str_skip(path, i + drive_sep.length);
            break;
        }
    }

    bool trailing_slash = str_ends_with(path, dir_sep);

    int leading_slashes = 0;
    while (path.length > 0 && path.data[0] == dir_sep.data[0]) {
        leading_slashes += 1;
        path = str_skip(path, 1);
    }

    Temp tmp = arena_temp_excl(a);

    StrNodeDll *head = NULL, *tail = NULL;
    strcut_foreach(path, dir_sep, comp) {
        if (comp.split.length == 0 || str_eq(comp.split, S("."))) continue;

        if (str_eq(comp.split, S(".."))) {
            dll_pop_tail(head, tail);
            continue;
        }

        StrNodeDll *node = arena_new(tmp.arena, StrNodeDll);
        node->string = comp.split;
        dll_push_tail(head, tail, node);
    }

    StrBuilder sb = {.arena=a};
    sb_push(&sb, header);
    for (int i = 0; i < leading_slashes; i++) {
        sb_push(&sb, dir_sep);
    }

    list_foreach(head, comp) {
        sb_push(&sb, comp->string);
        if (comp->next || trailing_slash) {
            sb_push(&sb, dir_sep);
        }
    }
    arena_temp_release(tmp);

    if (sb.length == 0) {
        sb_push_char(&sb, '/');
    }

    return sb_to_str(&sb);
}

#endif // ifndef MIGI_FILEPATH_H

#endif // #ifdef MIGI_INCLUDE_FILESYSTEM

#ifdef MIGI_INCLUDE_FILESYSTEM

#ifndef MIGI_DYNAMIC_STRING_H
#define MIGI_DYNAMIC_STRING_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


typedef struct {
    union {
        Str as_string;
        struct {
            char *data;
            size_t length;
        };
    };
    size_t capacity;
} DStr;

// TODO: what would be a good initial allocation size?
#define DSTRING_INIT_CAP 32

#define DS(cstr) dstr_new((cstr), sizeof(cstr) - 1)

static DStr dstr_new(char *data, size_t length);
static void dstr_free(DStr *dstr);

static DStr dstr_from_string(Str str);

// Create a temporary CString from the dynamic string
// NOTE: Any additional pushes to the dynamic string will destroy the cstring
static const char *dstr_to_temp_cstr(DStr *dstr);

static void dstr_push(DStr *dstr, Str str);
static void dstr_pushf(DStr *dstr, const char *fmt, ...);
static void dstr_push_char(DStr *dstr, char ch);
static void dstr_push_cstr(DStr *dstr, const char *cstr);
static void dstr_push_buffer(DStr *dstr, char *data, size_t length);

// Extend `dstr` with `dstr_other` and then free the latter
static void dstr_consume(DStr *dstr, DStr *dstr_other);

static DStr dstr_new(char *data, size_t length) {
    size_t size_bytes = clamp_bottom(DSTRING_INIT_CAP, next_power_of_two(length));
    Str string = {
        .data = memcpy(malloc(size_bytes), data, length),
        .length = length
    };
    return (DStr){
        .as_string = string,
        .capacity = size_bytes
    };
}

static const char *dstr_to_temp_cstr(DStr *dstr) {
    dstr_push_char(dstr, 0);
    dstr->length -= 1;
    return dstr->data;
}

static DStr dstr_from_string(Str str) {
    return dstr_new(str.data, str.length);
}

static void dstr_push_buffer(DStr *dstr, char *data, size_t length) {
    size_t new_length = dstr->length + length;
    if (new_length >= dstr->capacity) {
        size_t new_capacity = next_power_of_two(new_length);
        dstr->data = realloc((char *)dstr->data, new_capacity);
        avow(dstr->data, "dstring__push: out of memory");
        dstr->capacity = new_capacity;
    }
    memcpy((char *)(dstr->data + dstr->length), data, length);
    dstr->length = new_length;
}

static void dstr_push_char(DStr *dstr, char ch) {
    dstr_push_buffer(dstr, &ch, 1);
}

static void dstr_push_cstr(DStr *dstr, const char *cstr) {
    size_t len = strlen(cstr);
    dstr_push_buffer(dstr, (char *)cstr, len);
}

static void dstr_push(DStr *dstr, Str str) {
    dstr_push_buffer(dstr, str.data, str.length);
}

migi_printf_format(2, 3)
static void dstr_pushf(DStr *dstr, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    va_list args_saved;
    va_copy(args_saved, args);

    // vsnprintf doesnt count the null terminator
    int push_length = vsnprintf(NULL, 0, fmt, args) + 1;
    size_t new_length = dstr->length + push_length;

    if (new_length > dstr->capacity) {
        size_t new_capacity = next_power_of_two(new_length);
        dstr->data = realloc((char *)dstr->data, new_capacity);
        avow(dstr->data, "dstring__push: out of memory");
        dstr->capacity = new_capacity;
    }
    vsnprintf((char *)(dstr->data + dstr->length), push_length, fmt, args_saved);
    // popping off the null terminator
    dstr->length = new_length - 1;

    va_end(args_saved);
    va_end(args);
}

static void dstr_consume(DStr *dstr, DStr *dstr_other) {
    dstr_push_buffer(dstr, dstr_other->data, dstr_other->length);
    dstr_free(dstr_other);
}

static void dstr_free(DStr *dstr) {
    free((char *)dstr->data);
    mem_clear(dstr);
}


#endif // MIGI_DYNAMIC_STRING_H

#endif // #ifdef MIGI_INCLUDE_FILESYSTEM

#ifdef MIGI_INCLUDE_FILESYSTEM

#ifndef MIGI_DIR_WALKER_H
#define MIGI_DIR_WALKER_H


#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#if OS_WINDOWS
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#if OS_WINDOWS
    typedef HANDLE Directory;
    #define DIRECTORY_INVALID INVALID_HANDLE_VALUE
#else
    typedef DIR *Directory;
    #define DIRECTORY_INVALID NULL
#endif // #if OS_WINDOWS

#if OS_WINDOWS
    #define DIRECTORY_SEPARATOR S("\\")
#else
    #define DIRECTORY_SEPARATOR S("/")
#endif // #if OS_WINDOWS

typedef struct {
    Str path;
    Str name;
    size_t size;    // 0 for available (eg: for directories)
    uint32_t depth;

    // in unix epoch, 0 if not available (eg: time_created on linux)
    int64_t time_modified;
    int64_t time_accessed;
    int64_t time_created;

    // TODO: convert the booleans into bit-flags
    bool is_dir;
    bool is_symlink;
    bool is_hidden;

    // iteration specific
    bool over;
    bool error;
} DirIter;


typedef enum {
    DirWalkerMode_Recurse,
    DirWalkerMode_PopStack,
    DirWalkerMode_NextFile,
    DirWalkerMode_Return,
} DirWalkerMode;

typedef struct DirectoryNode DirectoryNode;
struct DirectoryNode {
    DirectoryNode *next;
    Directory dir;
};

typedef struct {
    DirectoryNode *dir_handles;
    // TODO: it might be possible to not have the temp_str, look more into it
    // seems like it might be possible to only modify current_dir with the path each time
    // at the start of walker__next, check if a entry exists and if so, subtract the length
    // of entry->name from current_dir to get back the directory again
    DStr current_dir;
    DStr temp_str;
    uint32_t depth;
    bool stop_on_error;
    bool follow_symlinks;
    DirWalkerMode mode;
    DirWalkerMode next_mode;

    Directory dir;
    DirIter entry;
} DirWalker;


typedef struct {
    bool stop_on_error;
    bool follow_symlinks;
} WalkerInitOpt;

static DirWalker walker_init_opt(Str filepath, WalkerInitOpt opt);
#define walker_init(filepath, ...) walker_init_opt((filepath), (WalkerInitOpt){ __VA_ARGS__ })
static void walker_free(DirWalker *w);

typedef struct {
    bool dont_recurse;
} WalkerNextOpt;
static DirIter walker_next_opt(Arena *arena, DirWalker *w, WalkerNextOpt opt);

// NOTE: the entry returned contains temporary data that will be freed on
// a subsequent call to `walker_next`, or the next loop iteration of `dir_foreach_*`
#define walker_next(arena, walker, ...) \
    walker_next_opt((arena), (walker), (WalkerNextOpt){ __VA_ARGS__ })

#define dir_foreach(arena, walker, it)                                        \
    for (DirIter it = walker_next_opt((arena), (walker), (WalkerNextOpt){0}); \
         !it.over;                                                            \
         it = walker_next_opt((arena), (walker), (WalkerNextOpt){0}))

#define dir_foreach_opt(arena, walker, it, opt)                   \
    for (DirIter it = walker_next_opt((arena), (walker), *(opt)); \
         !it.over;                                                \
         it = walker_next_opt((arena), (walker), *(opt)), *(opt) = (WalkerNextOpt){0})


typedef struct DirIterNode DirIterNode;
struct DirIterNode {
    DirIter entry;
    DirIterNode *next;
};

// Get all sub-directories and files in `dirpath`
// Does not recurse into sub-directories
static DirIterNode *dir_get_all_children(Arena *arena, Str dirpath);



#if OS_WINDOWS
// Taken from https://stackoverflow.com/a/46024468
static int64_t win32__system_time_to_unix(FILETIME ft) {
   int64_t unix_time_start  = 0x019DB1DED53E8000; // January 1, 1970 (start of Unix epoch) in "ticks"
   int64_t ticks_per_second = 10000000;           // a tick is 100ns

   LARGE_INTEGER li = {
       .LowPart  = ft.dwLowDateTime,
       .HighPart = ft.dwHighDateTime
   };
   return (li.QuadPart - unix_time_start) / ticks_per_second;
}
#endif


// TODO: maybe move these into an os specific header file?
#if OS_WINDOWS
static void win32__os_to_entry(WIN32_FIND_DATA *file_info, DStr *parent_dir, uint32_t depth, DirIter *entry) {
    size_t end = parent_dir->length;
    dstr_pushf(parent_dir, "\\%s", file_info->cFileName);
    entry->path = parent_dir->as_string;
    entry->name = str_skip(parent_dir->as_string, end + 1);

    entry->depth = depth;

    entry->is_dir     = file_info->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
    entry->is_hidden  = file_info->dwFileAttributes & FILE_ATTRIBUTE_HIDDEN;
    entry->is_symlink = file_info->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT;

    if (!entry->is_dir) {
        LARGE_INTEGER filesize = {
            .LowPart = file_info->nFileSizeLow,
            .HighPart = file_info->nFileSizeHigh
        };
        entry->size = filesize.QuadPart;
    }

    entry->time_modified = win32__system_time_to_unix(file_info->ftLastWriteTime);
    entry->time_accessed = win32__system_time_to_unix(file_info->ftLastAccessTime);
    entry->time_created  = win32__system_time_to_unix(file_info->ftCreationTime);
}
#else
static bool posix__os_to_entry(DStr *parent_dir, char *filename, uint32_t depth, DirIter *entry) {
    entry->name = str_from_cstr(filename);
    dstr_pushf(parent_dir, "/%.*s", SArg(entry->name));
    struct stat statbuf;
    int res = stat(dstr_to_temp_cstr(parent_dir), &statbuf);
    if (res == -1) {
        migi_log(Log_Error, "failed to get file info for: `%.*s`: %s",
                SArg(parent_dir->as_string), strerror(errno));
        return false;
    }

    entry->path = parent_dir->as_string;
    entry->depth = depth;

    entry->is_dir     = S_ISDIR(statbuf.st_mode);
    entry->is_symlink = S_ISLNK(statbuf.st_mode);
    entry->is_hidden = entry->name.length != 0 && entry->name.data[0] == '.';

    if (!entry->is_dir) {
        entry->size = statbuf.st_size;
    }
    entry->time_modified = statbuf.st_mtim.tv_sec;
    entry->time_accessed = statbuf.st_atim.tv_sec;
    return true;
}
#endif // #if OS_WINDOWS


static bool walker__open_dir(DirWalker *w) {
#if OS_WINDOWS
    // TODO: also prepend "\\?\" to the path to extend the file path size from MAX_PATH
    // https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findfirstfilea

    // Search with wildcard appended to end of file
    DStr *parent_dir = &w->temp_str;
    dstr_pushf(parent_dir, "%.*s\\*", SArg(w->current_dir.as_string));

    WIN32_FIND_DATA file_info;
    w->dir = FindFirstFile(dstr_to_temp_cstr(&w->temp_str), &file_info);
    if (w->dir == DIRECTORY_INVALID) {
        migi_log(Log_Error, "failed to open directory: `%.*s`: %ld", SArg(w->current_dir), GetLastError());
        return false;
    }

    // Remove the `\*` added at the end
    parent_dir->as_string = str_drop(parent_dir->as_string, 2);
    win32__os_to_entry(&file_info, parent_dir, w->depth, &w->entry);
    return true;
#else
    DStr *parent_dir = &w->temp_str;
    dstr_push(parent_dir, w->current_dir.as_string);
    w->dir = opendir(dstr_to_temp_cstr(parent_dir));
    if (w->dir == DIRECTORY_INVALID) {
        migi_log(Log_Error, "failed to open directory: `%.*s`: %s",
                SArg(parent_dir->as_string), strerror(errno));
        return false;
    }

    struct dirent *entry = readdir(w->dir);
    assertf(entry, "walker_open_dir: readdir cannot fail since dir was just opened");
    return posix__os_to_entry(parent_dir, entry->d_name, w->depth, &w->entry);
#endif // #if OS_WINDOWS
}

typedef enum {
    Read_Error,
    Read_Over,
    Read_Ok,
} ReadDirResult;

static ReadDirResult walker__read_dir(DirWalker *w) {
#if OS_WINDOWS
    WIN32_FIND_DATA file_info;
    if (!FindNextFile(w->dir, &file_info)) {
        DWORD error = GetLastError();
        if (error == ERROR_NO_MORE_FILES) {
            return Read_Over;
        } else {
            migi_log(Log_Error, "failed to read file in directory: `%.*s`: %ld", SArg(w->current_dir), GetLastError());
            return Read_Error;
        }
    }

    DStr *parent_dir = &w->temp_str;
    dstr_push(parent_dir, w->current_dir.as_string);
    win32__os_to_entry(&file_info, parent_dir, w->depth, &w->entry);
    return Read_Ok;
#else
    errno = 0;
    struct dirent *entry = readdir(w->dir);
    assertf(errno != EBADF, "open_directory: invalid directory handle");
    if (!entry) {
        return Read_Over;
    }

    DStr *parent_dir = &w->temp_str;
    dstr_push(parent_dir, w->current_dir.as_string);
    if (!posix__os_to_entry(parent_dir, entry->d_name, w->depth, &w->entry)) return Read_Error;
    return Read_Ok;
#endif // #if OS_WINDOWS
}

static void walker__close_dir(Directory dir) {
#if OS_WINDOWS
    FindClose(dir);
#else
    if (dir != DIRECTORY_INVALID) closedir(dir);
#endif // #if OS_WINDOWS
}

static DirWalker walker_init_opt(Str filepath, WalkerInitOpt opt) {
    DirWalker walker = {0};

    if (filepath.length == 0) {
        fprintf(stderr, "error: directory path cannot be empty\n");
        return walker;
    }

    // TODO: convert path to an absolute canonical form
    walker.current_dir = dstr_from_string(filepath);
    walker.mode = DirWalkerMode_Recurse;
    walker.stop_on_error = opt.stop_on_error;
    walker.follow_symlinks = opt.follow_symlinks;

    return walker;
}

static void walker__update(Arena *arena, DirWalker *w) {
    if (w->entry.is_dir) {
        // skip `.` and `..`
        if (str_eq(w->entry.name, S(".")) || str_eq(w->entry.name, S(".."))) {
            w->mode = DirWalkerMode_NextFile;
            return;
        }

        // skip symlinks if not explicitly asked to follow them
        if (w->entry.is_symlink && !w->follow_symlinks) {
            w->mode = DirWalkerMode_Return;
            return;
        }

        DirectoryNode *dir_handle = arena_new(arena, DirectoryNode);
        dir_handle->dir = w->dir;
        stack_push(w->dir_handles, dir_handle);
        w->depth += 1;
        w->entry.depth += 1; // TODO: do this when creating entry if its a dir

        dstr_pushf(&w->current_dir, "%.*s%.*s", SArg(DIRECTORY_SEPARATOR), SArg(w->entry.name));
        w->next_mode = DirWalkerMode_Recurse;
    } else {
        w->next_mode = DirWalkerMode_NextFile;
    }

    w->mode = DirWalkerMode_Return;
}

static DirIter walker_next_opt(Arena *arena, DirWalker *w, WalkerNextOpt opt) {
    w->entry = (DirIter){0};

    if (opt.dont_recurse) {
        w->mode = DirWalkerMode_PopStack;
    }

    while (true) {
        w->temp_str.length = 0;

        switch (w->mode) {
            case DirWalkerMode_Recurse: {
                bool ok = walker__open_dir(w);
                if (!ok) {
                    w->entry.over = w->stop_on_error;
                    w->entry.error = true;
                    walker__close_dir(w->dir);
                    w->dir = DIRECTORY_INVALID;
                    w->next_mode = DirWalkerMode_PopStack;
                    w->mode = DirWalkerMode_Return;
                } else {
                    walker__update(arena, w);
                }
            } break;

            case DirWalkerMode_PopStack: {
                if (w->dir_handles == NULL) {
                    walker__close_dir(w->dir);
                    w->dir = DIRECTORY_INVALID;
                    w->entry.over = true;
                    w->next_mode = DirWalkerMode_NextFile;
                    w->mode = DirWalkerMode_Return;
                } else {
                    w->dir = w->dir_handles->dir;
                    stack_pop(w->dir_handles);
                    w->depth -= 1;

                    // Remove the last directory from current_dir
                    int64_t parent_end = str_find_opt(w->current_dir.as_string, DIRECTORY_SEPARATOR, Find_Reverse);
                    assertf(parent_end != -1, "there must be atleast one directory separator");
                    w->current_dir.as_string = str_take(w->current_dir.as_string, parent_end);

                    w->mode = DirWalkerMode_NextFile;
                }
            } break;

            case DirWalkerMode_NextFile: {
                switch (walker__read_dir(w)) {
                    case Read_Error: {
                        w->entry.over = w->stop_on_error;
                        w->entry.error = true;
                        w->next_mode = DirWalkerMode_NextFile;
                        w->mode = DirWalkerMode_Return;
                    } break;
                    case Read_Over: {
                        walker__close_dir(w->dir);
                        w->dir = DIRECTORY_INVALID;
                        w->mode = DirWalkerMode_PopStack;
                    } break;
                    case Read_Ok: {
                        walker__update(arena, w);
                    } break;
                }
            } break;

            case DirWalkerMode_Return: {
                w->mode = w->next_mode;
                return w->entry;
            } break;

            default: migi_unreachable();
        }
    }
}

static void walker_free(DirWalker *w) {
    migi_log(Log_Debug, "Temp Str Allocated: %zu bytes", w->temp_str.capacity);
    migi_log(Log_Debug, "Current Directory Allocated: %zu bytes", w->current_dir.capacity);

    list_foreach(w->dir_handles, dir_handle) {
        // TODO: for some reason, the w->dir is closed again after this loop, but it causes a double-free
        // Debug the entire execution to see if the walker__close_dir outside this loop is actually needed
        //
        // Since `walker__update` pushes the current w->dir onto the w->dir_handles stack, it appears that
        // some memory would be leaked without this walker__close_dir outside the loop if walker__update
        // was not called (possibly for an empty directory?)
        if (w->dir == dir_handle->dir) {
            w->dir = DIRECTORY_INVALID;
        }
        walker__close_dir(dir_handle->dir);
    }
    walker__close_dir(w->dir);

    dstr_free(&w->temp_str);
    dstr_free(&w->current_dir);
    mem_clear(w);
}

static DirIterNode *dir_get_all_children(Arena *arena, Str dir_path) {
    DirWalker walker = walker_init(dir_path, .stop_on_error = false);

    Temp tmp = arena_temp_excl(arena);
    DirIterNode *head = NULL;

    WalkerNextOpt opt = {0};
    dir_foreach_opt(tmp.arena, &walker, entry, &opt) {
        if (entry.error) continue;

        if (entry.depth >= 1) {
            opt.dont_recurse = true;
        }

        DirIterNode *node = arena_new(arena, DirIterNode);
        node->entry = entry;
        node->entry.path = str_copy(arena, node->entry.path);
        node->entry.name = str_skip(node->entry.path,
            str_find_opt(node->entry.path, DIRECTORY_SEPARATOR, Find_Reverse) + 1);
        stack_push(head, node);
    }

    walker_free(&walker);
    arena_temp_release(tmp);
    return head;
}

#endif // ifndef MIGI_DIR_WALKER_H

#endif // #ifdef MIGI_INCLUDE_FILESYSTEM

#ifdef MIGI_INCLUDE_FILESYSTEM

#ifndef MIGI_FILESYSTEM_H
#define MIGI_FILESYSTEM_H


// TODO: add file_info() for basic file info (size/times/etc.)

typedef struct {
    bool error;
    bool is_directory;
    bool is_symbolic_link;
} FileType;

typedef struct {
    bool replace_existing;
} FileOpt;

static bool file_touch(Str filepath);
static bool file_copy_opt(Str from, Str to, FileOpt opt);
#define file_copy(from, to, ...) file_copy_opt((from), (to), (FileOpt){__VA_ARGS__})
static bool file_move_opt(Str from, Str to, FileOpt opt);
#define file_move(from, to, ...) file_move_opt((from), (to), (FileOpt){__VA_ARGS__})
static bool file_delete(Str filepath);
static bool file_exists(Str filepath);
static FileType file_type(Str filepath);

typedef struct {
    bool recursive;
} DirDeleteOpt;

static bool dir_make_if_not_exists(Str dirpath);
static bool dir_copy(Str from, Str to);

static bool dir_move(Str from, Str to);
static bool dir_delete_opt(Str filepath, DirDeleteOpt opt);
#define dir_delete(filepath, ...) dir_delete_opt((filepath), (DirDeleteOpt){__VA_ARGS__})

// TODO: Rename these to cwd_*
// TODO: always return paths with forward slashes, even on windows
static Str get_cwd(Arena *arena);
static bool set_cwd(Str cwd);
static Str get_cwd_executable(Arena *arena);
static Str get_executable_path(Arena *a);


#if OS_WINDOWS

#include <windows.h>

static FileType file_type(Str filepath) {
    FileType result = {0};
    Temp tmp = arena_temp();

    int attrs = GetFileAttributes(str_to_cstr(tmp.arena, filepath));
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to get file type for: '%.*s': %.*s", SArg(filepath), SArg(err_str));
        result.error = true;
    } else {
        result.is_directory       = attrs & FILE_ATTRIBUTE_DIRECTORY;
        result.is_symbolic_link   = attrs & FILE_ATTRIBUTE_REPARSE_POINT;
    }

    arena_temp_release(tmp);
    return result;
}


static bool file__exists(const char *filepath) {
    int attrs = GetFileAttributes(filepath);
    return attrs != INVALID_FILE_ATTRIBUTES;
}

static bool file_exists(Str filepath) {
    Temp tmp = arena_temp();
    bool exists = file__exists(str_to_cstr(tmp.arena, filepath));
    arena_temp_release(tmp);
    return exists;
}

static bool file_touch(Str filepath) {
    bool result = true;
    Temp tmp = arena_temp();

    HANDLE file = CreateFileA(str_to_cstr(tmp.arena, filepath),
            GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, NULL);

    if (file == INVALID_HANDLE_VALUE) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to touch file: '%.*s': %.*s", SArg(filepath), SArg(err_str));
        goto_end_with(false);
    }

    SYSTEMTIME sys_time;
    GetSystemTime(&sys_time);

    FILETIME file_time;
    if (!SystemTimeToFileTime(&sys_time, &file_time)) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to convert system time to file time: '%.*s': %.*s", SArg(filepath), SArg(err_str));
        goto_end_with(false);
    }

    if (!SetFileTime(file, &file_time, &file_time, &file_time)) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to set file time: '%.*s': %.*s", SArg(filepath), SArg(err_str));
        goto_end_with(false);
    }

end:
    CloseHandle(file);
    arena_temp_release(tmp);
    return result;
}


static bool file_copy_opt(Str from, Str to, FileOpt opt) {
    bool result = true;
    Temp tmp = arena_temp();

    const char *from_cstr = str_to_cstr(tmp.arena, from);
    const char *to_cstr = str_to_cstr(tmp.arena, to);

    if (!CopyFileA(from_cstr, to_cstr, !opt.replace_existing)) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to copy file: '%.*s' => '%.*s': %.*s", SArg(from), SArg(to), SArg(err_str));
        result = false;
    }

    arena_temp_release(tmp);
    return result;
}

static bool file_move_opt(Str from, Str to, FileOpt opt) {
    bool result = true;
    Temp tmp = arena_temp();

    const char *from_cstr = str_to_cstr(tmp.arena, from);
    const char *to_cstr = str_to_cstr(tmp.arena, to);

    DWORD flags = MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH;
    if (opt.replace_existing) {
        flags |= MOVEFILE_REPLACE_EXISTING;
    }

    if (result && !MoveFileExA(from_cstr, to_cstr, flags)) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to move file: '%.*s' => '%.*s': %.*s", SArg(from), SArg(to), SArg(err_str));
        result = false;
    }

    arena_temp_release(tmp);
    return result;
}

static bool file__delete(const char *filepath) {
    return DeleteFileA(filepath);
}

static bool file_delete(Str filepath) {
    bool result = true;
    Temp tmp = arena_temp();
    if (!file__delete(str_to_cstr(tmp.arena, filepath))) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to delete file: '%.*s': %.*s", SArg(filepath), SArg(err_str));
        result = false;
    }
    arena_temp_release(tmp);
    return result;
}

static bool dir_make_if_not_exists(Str dirpath) {
    bool result = true;
    Temp tmp = arena_temp();

    if (!CreateDirectoryA(str_to_cstr(tmp.arena, dirpath), NULL)) {
        if (GetLastError() != ERROR_ALREADY_EXISTS) {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "Failed to create directory: '%.*s': %.*s", SArg(dirpath), SArg(err_str));
            result = false;
        } else {
            migi_log(Log_Info, "Directory: '%.*s' already exists", SArg(dirpath));
        }
    }

    arena_temp_release(tmp);
    return result;
}

static bool dir_copy(Str from, Str to) {
    bool result = false;
    Temp tmp = arena_temp();

    DirWalker walker = walker_init(from);

    if (!dir_make_if_not_exists(to)) goto end;

    bool error = false;
    dir_foreach(tmp.arena, &walker, file) {
        if (file.error) {
            migi_log(Log_Error, "Failed to copy file: '%.*s': ", SArg(file.path));
            error = true;
        }

        Str sub_file_path = str_skip(file.path, from.length);
        if (file.is_dir) {
            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            if (!dir_make_if_not_exists(dest)) goto end;
        } else {
            Str source = strf(tmp.arena, "%.*s", SArg(file.path));
            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            if (!file_copy_opt(source, dest, (FileOpt){0})) goto end;
        }
    }

    if (!error) result = true;
end:
    walker_free(&walker);
    arena_temp_release(tmp);
    return result;
}

static bool dir__delete_empty(const char *dirpath) {
    return RemoveDirectoryA(dirpath);
}

static Str get_cwd(Arena *a) {
    Str result = {0};
    Temp tmp = arena_temp_excl(a);

    int size = MAX_PATH;
    char *buf = arena_push(a, char, size);
    int ret = GetCurrentDirectory(size, buf);
    if (ret == 0) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to get working directory: %.*s", SArg(err_str));
        arena_pop(a, char, size);
        goto end;
    } else if (ret > size) {
        arena_pop(a, char, size);
        size = ret;
        arena_push(a, char, size);
        ret = GetCurrentDirectory(size, buf);

        // null terminator is not included in return value if it succeeds
        if (ret != size - 1) {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "Failed to get working directory: %.*s", SArg(err_str));
            arena_pop(a, char, size);
            goto end;
        }
    } else if (ret < size) {
        // name requires less than 1024 characters, so its popped off
        arena_pop(a, char, size - ret);
    }

    size = ret;
    result = str_from(buf, size);

end:
    arena_temp_release(tmp);
    return result;
}

static bool set_cwd(Str cwd) {
    bool result = true;
    Temp tmp = arena_temp();
    if (!SetCurrentDirectoryA(str_to_cstr(tmp.arena, cwd))) {
        Str err_str = str_last_error(tmp.arena);
        migi_log(Log_Error, "Failed to set working directory to '%.*s': %.*s", SArg(cwd), SArg(err_str));
        result = false;
    }
    arena_temp_release(tmp);
    return result;
}

static Str get_executable_path(Arena *a) {
    Str result = {0};
    Temp tmp = arena_temp_excl(a);

    int size = MAX_PATH;
    char *buf = arena_push(a, char, size);
    int ret = GetModuleFileNameA(NULL, buf, size);
    if (ret == 0 || ret >= size) {
        // GetModuleFileNameA doesnt return the actually needed size
        // for the buffer, so this shit needs to be done here
        while (GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            arena_pop(a, char, size);
            size *= 2;
            buf = arena_push(a, char, size);
            ret = GetModuleFileNameA(NULL, buf, size);
        }
        if (ret == 0) {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "Failed to get executable path: %.*s", SArg(err_str));
            arena_pop(a, char, size);
            goto end;
        }
    }

    result = str_from_cstr(buf);
    arena_pop(a, char, size - result.length);

end:
    arena_temp_release(tmp);
    return result;
}

static Str get_cwd_executable(Arena *a) {
    Str result = get_executable_path(a);
    if (result.length != 0) {
        result = path_dirname(result, S("\\"));
    }
    return result;
}

#elif OS_LINUX

#include <sys/sendfile.h>
#include <sys/stat.h>
#include <limits.h>
#include <time.h>
#include <utime.h>
#include <fcntl.h>
#include <unistd.h>


static FileType file_type(Str filepath) {
    FileType result = {.error=true};
    Temp tmp = arena_temp();

    int fd = open(str_to_cstr(tmp.arena, filepath), O_CREAT, S_IRUSR | S_IWUSR);
    if (fd == -1) {
        migi_log(Log_Error, "File: '%.*s' doesn't exist", SArg(filepath));
        goto end;
    }

    struct stat file_stat;
    if (fstat(fd, &file_stat) != 0) {
        migi_log(Log_Error, "Failed to stat file: '%.*s'", SArg(filepath));
        close(fd);
        goto end;
    }

    result.error              = false;
    result.is_directory       = S_ISDIR(file_stat.st_mode);
    result.is_symbolic_link   = S_ISLNK(file_stat.st_mode);

    close(fd);
end:
    arena_temp_release(tmp);
    return result;
}

static bool file__exists(const char *filepath) {
    int fd = access(filepath, F_OK);
    bool exists = fd == 0;
    close(fd);
    return exists;
}

static bool file_exists(Str filepath) {
    Temp tmp = arena_temp();
    bool exists = file__exists(str_to_cstr(tmp.arena, filepath));
    arena_temp_release(tmp);
    return exists;
}

static bool file_touch(Str filepath) {
    bool result = true;
    Temp tmp = arena_temp();

    const char *filepath_cstr = str_to_cstr(tmp.arena, filepath);
    int fd = open(filepath_cstr, O_CREAT, S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
    if (fd == -1) {
        migi_log(Log_Error, "Failed to touch file: '%.*s': %s", SArg(filepath), strerror(errno));
        goto_end_with(false);
    }
    close(fd);

    if (utime(filepath_cstr, NULL) == -1) {
        migi_log(Log_Error, "Failed to update file time: '%.*s': %s", SArg(filepath), strerror(errno));
        goto_end_with(false);
    }

end:
    arena_temp_release(tmp);
    return result;
}

static bool file__delete(const char *filepath) {
    return unlink(filepath) == 0;
}

static bool file_delete(Str filepath) {
    bool result = true;
    Temp tmp = arena_temp();
    if (!file__delete(str_to_cstr(tmp.arena, filepath))) {
        migi_log(Log_Error, "Failed to delete file: '%.*s': %s", SArg(filepath), strerror(errno));
        result = false;
    }
    arena_temp_release(tmp);
    return result;
}


static bool file__copy(const char *from, const char *to, bool replace_existing, int *from_fd, int *to_fd) {
    *from_fd = open(from, O_RDONLY);
    if (*from_fd == -1) {
        migi_log(Log_Error, "Failed to open file: '%s': %s", from, strerror(errno));
        return false;
    }

    if (!replace_existing && file__exists(to)) {
        migi_log(Log_Error, "destination file: '%s' already exists", to);
        close(*from_fd);
        return false;
    }

    // TODO: use the constants for the `mode` parameter rather than the number directly
    *to_fd = creat(to, 0660);
    if (*to_fd == -1) {
        migi_log(Log_Error, "Failed to create file: '%s': %s", to, strerror(errno));
        close(*from_fd);
        return false;
    }

    struct stat from_stat;
    if (fstat(*from_fd, &from_stat) != 0) {
        migi_log(Log_Error, "Failed to stat file: '%s': %s", from, strerror(errno));
        close(*from_fd);
        close(*to_fd);
        return false;
    }

    int64_t copied = 0;
    while (copied < from_stat.st_size) {
        ssize_t sent = sendfile(*to_fd, *from_fd, NULL, SSIZE_MAX);
        if (sent == -1) {
            migi_log(Log_Error, "Failed to copy file: '%s': %s", from, strerror(errno));
            close(*from_fd);
            close(*to_fd);
            return false;
        }
        copied += sent;
    }

    // TODO: also copy the file permissions
    return true;
}

static bool file_copy_opt(Str from, Str to, FileOpt opt) {
    Temp tmp = arena_temp();

    const char *from_cstr = str_to_cstr(tmp.arena, from);
    const char *to_cstr = str_to_cstr(tmp.arena, to);
    int from_fd, to_fd;

    if (!file__copy(from_cstr, to_cstr, opt.replace_existing, &from_fd, &to_fd)) {
        arena_temp_release(tmp);
        return false;
    }

    close(from_fd);
    close(to_fd);
    arena_temp_release(tmp);
    return true;
}

static bool file_move_opt(Str from, Str to, FileOpt opt) {
    bool result = true;
    Temp tmp = arena_temp();

    const char *from_cstr = str_to_cstr(tmp.arena, from);
    const char *to_cstr = str_to_cstr(tmp.arena, to);
    int from_fd, to_fd;

    if (!file__copy(from_cstr, to_cstr, opt.replace_existing, &from_fd, &to_fd)) {
        result = false;
        goto end;
    }

    if (!file__delete(from_cstr)) {
        migi_log(Log_Error, "Failed to delete source file: '%.*s': %s", SArg(from), strerror(errno));
        result = false;
    }

    close(from_fd);
    close(to_fd);
end:
    arena_temp_release(tmp);
    return result;
}

static bool dir_make_if_not_exists(Str dirpath) {
    bool result = true;
    Temp tmp = arena_temp();

    if (mkdir(str_to_cstr(tmp.arena, dirpath), 0700) < 0) {
        if (errno != EEXIST) {
            migi_log(Log_Error, "Failed to create directory: '%.*s': %s", SArg(dirpath), strerror(errno));
            result = false;
        } else {
            migi_log(Log_Info, "Directory: '%.*s' already exists", SArg(dirpath));
        }
    }

    arena_temp_release(tmp);
    return result;
}

static bool dir_copy(Str from, Str to) {
    bool result = false;
    Temp tmp = arena_temp();

    DirWalker walker = walker_init(from);

    if (!dir_make_if_not_exists(to)) goto end;

    bool error = false;
    dir_foreach(tmp.arena, &walker, file) {
        if (file.error) {
            migi_log(Log_Error, "Failed to copy file: '%.*s': ", SArg(file.path));
            error = true;
        }

        Str sub_file_path = str_skip(file.path, from.length);
        if (file.is_dir) {
            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            if (!dir_make_if_not_exists(dest)) goto end;
        } else {
            Str source = strf(tmp.arena, "%.*s", SArg(file.path));
            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            if (!file_copy_opt(source, dest, (FileOpt){0})) goto end;
        }
    }

    if (!error) result = true;
end:
    walker_free(&walker);
    arena_temp_release(tmp);
    return result;
}

static bool dir__delete_empty(const char *dirpath) {
    return rmdir(dirpath) == 0;
}


static Str get_cwd(Arena *a) {
    size_t size = PATH_MAX;
    char *buf = arena_push(a, char, size);
    char *ret = getcwd(buf, size);

    // getcwd doesnt return the actual needed size so this shit needs to be done here
    // NOTE: Since the arena may not be linear, simply doing another
    // push of the same size to double the previous allocation is not
    // completely correct. Thus a pop is needed.
    while (errno == ERANGE) {
        arena_pop(a, char, size);
        size *= 2;
        buf = arena_push(a, char, size);
        ret = getcwd(buf, size);
    }
    if (ret == NULL) {
        migi_log(Log_Error, "Failed to get working directory: %s", strerror(errno));
        arena_pop(a, char, size);
        return str_zero();
    }

    Str cwd = str_from_cstr(buf);
    arena_pop(a, char, size - cwd.length);
    return cwd;
}

static bool set_cwd(Str cwd) {
    bool result = true;
    Temp tmp = arena_temp();
    if (chdir(str_to_cstr(tmp.arena, cwd)) == -1) {
        migi_log(Log_Error, "Failed to set working directory to '%.*s': %s", SArg(cwd), strerror(errno));
        result = false;
    }
    arena_temp_release(tmp);
    return result;
}

static Str get_executable_path(Arena *a) {
    ssize_t size = PATH_MAX;
    char *buf = arena_push(a, char, size);
    ssize_t n = readlink("/proc/self/exe", buf, size);

    if (n == -1) goto err;

    // getcwd doesnt return the actual needed size so this shit needs to be done here
    // NOTE: Since the arena may not be linear, simply doing another
    // push of the same size to double the previous allocation is not
    // completely correct. Thus a pop is needed.
    while (n >= size) {
        arena_pop(a, char, size);
        size *= 2;
        buf = arena_push(a, char, size);
        n = readlink("/proc/self/exe", buf, size);

        if (n == -1) goto err;
    }

    Str cwd = str_from(buf, n);
    arena_pop(a, char, size - cwd.length);
    return cwd;

err:
    migi_log(Log_Error, "Failed to get executable path: %s", strerror(errno));
    arena_pop(a, char, size);
    return str_zero();
}

static Str get_cwd_executable(Arena *a) {
    Str result = get_executable_path(a);
    if (result.length != 0) {
        result = path_dirname(result, S("/"));
    }
    return result;
}

#else
    #error Unsupported OS
#endif // if OS_WINDOWS


typedef struct FS__PathNode FS__PathNode;
struct FS__PathNode {
    Str path;
    uint32_t depth;
    FS__PathNode *next;
};

static bool dir_move(Str from, Str to) {
    bool result = false;
    Temp tmp = arena_temp();

    FS__PathNode *dirs_to_delete = NULL;
    {
        FS__PathNode *node = arena_new(tmp.arena, FS__PathNode);
        node->path = from;
        node->depth = 1;
        stack_push(dirs_to_delete, node);
    }

    DirWalker walker = walker_init(from);

    if (!dir_make_if_not_exists(to)) goto end;

    bool error = false;
    dir_foreach(tmp.arena, &walker, file) {
        if (file.error) {
            migi_log(Log_Error, "failed to move file: '%.*s': ", SArg(file.path));
            error = true;
        }

        Str sub_file_path = str_skip(file.path, from.length);
        if (file.is_dir) {
            FS__PathNode *node = arena_new(tmp.arena, FS__PathNode);
            node->path = strf(tmp.arena, "%.*s", SArg(file.path));
            node->depth = file.depth;
            stack_push(dirs_to_delete, node);

            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            if (!dir_make_if_not_exists(dest)) goto end;
        } else {
            Str source = strf(tmp.arena, "%.*s", SArg(file.path));
            Str dest = strf(tmp.arena, "%.*s/%.*s", SArg(to), SArg(sub_file_path));
            file_move_opt(source, dest, (FileOpt){.replace_existing=true});
        }
    }

    // Since `dirs_to_delete` is a stack, it can simply be traversed top to bottom
    // and the directories are deleted in the descending order of their depth
    list_foreach(dirs_to_delete, dir) {
        if (!dir__delete_empty(str_to_cstr(tmp.arena, dir->path))) {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "failed to delete directory: '%.*s': %.*s", SArg(dir->path), SArg(err_str));
            goto end;
        }
    }

    result = !error;
end:
    walker_free(&walker);
    arena_temp_release(tmp);
    return result;
}


static bool dir_delete_opt(Str root_path, DirDeleteOpt opt) {
    bool result = false;
    Temp tmp = arena_temp();

    if (!opt.recursive) {
        if (dir__delete_empty(str_to_cstr(tmp.arena, root_path))) {
            result = true;
        } else {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "failed to delete directory: '%.*s': %.*s", SArg(root_path), SArg(err_str));
        }
        arena_temp_release(tmp);
        return result;
    }

    FS__PathNode *dirs_to_delete = NULL;
    {
        FS__PathNode *node = arena_new(tmp.arena, FS__PathNode);
        node->path = root_path;
        node->depth = 1;
        stack_push(dirs_to_delete, node);
    }

    DirWalker walker = walker_init(root_path);
    dir_foreach(tmp.arena, &walker, file) {
        if (file.error) {
            migi_log(Log_Error, "failed to delete file: '%.*s': ", SArg(file.path));
            goto end;
        }

        if (file.is_dir) {
            FS__PathNode *node = arena_new(tmp.arena, FS__PathNode);
            node->path = strf(tmp.arena, "%.*s", SArg(file.path));
            node->depth = file.depth;
            stack_push(dirs_to_delete, node);
        } else {
            if (!file__delete(str_to_cstr(tmp.arena, file.path))) {
                Str err_str = str_last_error(tmp.arena);
                migi_log(Log_Error, "failed to delete file: '%.*s': %.*s", SArg(file.path), SArg(err_str));
                goto end;
            }
        }
    }

    // Since `dirs_to_delete` is a stack, it can simply be traversed top to bottom
    // and the directories are deleted in the descending order of their depth
    list_foreach(dirs_to_delete, dir) {
        if (!dir__delete_empty(str_to_cstr(tmp.arena, dir->path))) {
            Str err_str = str_last_error(tmp.arena);
            migi_log(Log_Error, "failed to delete directory: '%.*s': %.*s", SArg(dir->path), SArg(err_str));
            goto end;
        }
    }

    result = true;
end:
    walker_free(&walker);
    arena_temp_release(tmp);
    return result;
}



#endif // ifndef MIGI_FILESYSTEM_H

#endif // #ifdef MIGI_INCLUDE_FILESYSTEM

#ifdef MIGI_INCLUDE_PROCESS

#ifndef PROCESS_H
#define PROCESS_H


// TODO: will it be better to store a `Temp` here instead of an `Arena`
// In that case, the temp can simply be reset even if it was passed in
// from the outside. The one exception to this might be the case where
// there are legitimate elements pushed into it in between cmd_push's,
// which are needed after a cmd_run.
typedef struct {
    Arena *arena;
    StrList args;
    bool owns_arena;    // false if the arena was passed from the outside
} Cmd;

typedef struct {
    int code;               // exit code of the program that was ran
    bool error;             // true if there was an error in running the command (TODO: never set for linux)
} CmdResult;

// NOTE: These two are separate since `str_span("foo")` is suprisingly valid.
// This is because `(Str[]){"foo"}` gets parsed into `(Str){.data="foo", .length=0}`,
// resulting in no errors in case `cmd_push_many(&cmd, "foo")` is used
//
// On the other hand, `cmd_push_many(&cmd, "foo", "bar")`, is not valid since
// it implies `(Str[]){"foo", "bar"}` which is parsed as `(Str){.data="foo", .length="bar"}`
// so everything will be fine as long as multiple elements are passed to cmd_push_many
#define cmd_push(cmd, arg) \
    cmd__push((cmd), (arg))

#define cmd_push_many(cmd, ...) \
    cmd__push_many((cmd), str_span( __VA_ARGS__ ))


typedef struct {
    // TODO: implement these for linux
    StrBuilder *stdout_sb;
    StrBuilder *stderr_sb;

    bool shell;             // run through the shell
    bool background;        // run in background (only possible when running through shell)
    bool no_reset;          // dont reset after running the command, the internal arena is reset only if it wasn't passed from the outside
    bool no_log_cmd;        // dont log the command being executed
} CmdOpt;

static CmdResult cmd_run_opt(Cmd *cmd, CmdOpt opt);

#define cmd_run(cmd, ...) \
    cmd_run_opt((cmd), (CmdOpt){__VA_ARGS__})

// Returns true if there were no errors while trying to
// perform cmd_run and the command exited with 0 exit code
static bool cmd_ok(CmdResult res);

static void cmd_reset(Cmd *cmd);
static void cmd_free(Cmd *cmd);

static void cmd__push(Cmd *cmd, Str arg) {
    if (!cmd->arena) {
        cmd->owns_arena = true;
        cmd->arena = arena_init();
    }
    strlist_push(cmd->arena, &cmd->args, arg);
}

static void cmd__push_many(Cmd *cmd, StrSpan args) {
    if (!cmd->arena) {
        cmd->owns_arena = true;
        cmd->arena = arena_init();
    }
    span_foreach(&args, arg) {
        strlist_push(cmd->arena, &cmd->args, *arg);
    }
}

#if OS_WINDOWS

// Taken and adapted from: https://github.com/tsoding/nob.h/
void win32_push_quoted_cmdline(StrBuilder *quoted, StrList *cmd) {
    size_t i = 0;
    for (StrNode *arg = cmd->head; arg; i++, arg = arg->next) {
        if (i > 0) sb_push_char(quoted, ' ');

        // TODO: does the following need to be ASCII_WHITESPACES instead?
        // Check for more info: https://learn.microsoft.com/en-gb/archive/blogs/twistylittlepassagesallalike/everyone-quotes-command-line-arguments-the-wrong-way
        if (str_find_opt(arg->string, S(" \t\n\v\""), Find_Any) == (int64_t)arg->string.length) {
            // no need to quote
            sb_push(quoted, arg->string);
        } else {
            // we need to escape:
            // 1. double quotes in the original arg
            // 2. consequent backslashes before a double quote
            size_t backslashes = 0;
            sb_push_char(quoted, '"');
            for (size_t j = 0; j < arg->string.length; ++j) {
                char x = arg->string.data[j];

                if (x == '\\') {
                    backslashes += 1;
                } else {
                    if (x == '\"') {
                        // escape backslashes (if any) and the double quote
                        for (size_t k = 0; k < 1+backslashes; ++k) {
                            sb_push(quoted, '\\');
                        }
                    }
                    backslashes = 0;
                }
                sb_push(quoted, x);
            }
            // escape backslashes (if any)
            for (size_t k = 0; k < backslashes; ++k) {
                sb_push_char(quoted, '\\');
            }
            sb_push_char(quoted, '"');
        }
    }
}

bool read_pipe(StrBuilder *sb, HANDLE pipe, bool *over) {
    // PeekNamedPipe is required since ReadFile is a blocking operation
    // If ReadFile is called while the child process is writing to a different
    // pipe, it may deadlock since the other pipe will never be read from until
    // this blocking read is complete, but it cannot start until the child's write
    // ends.
    DWORD available;
    if (!PeekNamedPipe(pipe, NULL, 0, NULL, &available, NULL)) {
        if (GetLastError() != ERROR_BROKEN_PIPE) return false;

        *over = true;
        return true;
    }

    if (available == 0) return true;

    size_t buffer_size = 4096;
    char *buffer = arena_push(sb->arena, char, 4096);

    DWORD bytes_read;
    if (!ReadFile(pipe, buffer, (DWORD)buffer_size, &bytes_read, NULL)) {
        if (GetLastError() != ERROR_BROKEN_PIPE) return false;

        *over = true;
        return true;
    }

    size_t extra = buffer_size - bytes_read;
    arena_pop(sb->arena, char, extra);
    sb->length += bytes_read;

    return true;
}


static CmdResult cmd_run_opt(Cmd *cmd, CmdOpt opt) {
    CmdResult result = {0};
    if (cmd->args.length == 0) return result;

    LogLevel prev_log_level = MIGI_GLOBAL_LOG_LEVEL;
    if (opt.no_log_cmd) {
        migi_log_set_level(Log_Error);
    }

    Temp tmp = arena_save(cmd->arena);

    StrBuilder command_line = {.arena=tmp.arena};
    if (opt.shell) {
        sb_push(&command_line, S("cmd /c "));
        if (opt.background) sb_push(&command_line, S("start /B "));
    }

    win32_push_quoted_cmdline(&command_line, &cmd->args);

    bool capture_output = opt.stdout_sb || opt.stderr_sb;
    HANDLE stdout_read  = NULL;
    HANDLE stdout_write = NULL;

    HANDLE stderr_read  = NULL;
    HANDLE stderr_write = NULL;

    HANDLE input = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION process_info = {0};

    STARTUPINFO info = {0};
    info.cb = sizeof(info);

    if (capture_output) {
        SECURITY_ATTRIBUTES security_attrs = {
            .nLength              = sizeof(security_attrs),
            .bInheritHandle       = TRUE,
            .lpSecurityDescriptor = NULL
        };

        if (opt.stdout_sb) {
            sb__init(opt.stdout_sb);
            if (!CreatePipe(&stdout_read, &stdout_write, &security_attrs, 0)) goto end;
            if (!SetHandleInformation(stdout_read, HANDLE_FLAG_INHERIT, 0)) goto end;
        }

        if (opt.stderr_sb) {
            sb__init(opt.stderr_sb);
            if (!CreatePipe(&stderr_read, &stderr_write, &security_attrs, 0)) goto end;
            if (!SetHandleInformation(stderr_read, HANDLE_FLAG_INHERIT, 0)) goto end;
        }

        // Redirect stdin to NUL
        input = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            &security_attrs, OPEN_EXISTING, 0, NULL);

        if (input == INVALID_HANDLE_VALUE) goto end;

        info.dwFlags    = STARTF_USESTDHANDLES;
        info.hStdInput  = input;
        info.hStdOutput = stdout_write;
        info.hStdError  = stderr_write;
    }

    char *command_line_cstr = (char *)sb_to_cstr(&command_line);
    migi_log(Log_Info, "Running: '%s'", command_line_cstr);
    if (!CreateProcessA(NULL, command_line_cstr, NULL, NULL, true, 0, NULL, NULL, &info, &process_info)) {
        migi_log(Log_Error, "Failed to run `%.*s`: %.*s",
                SArg(cmd->args.head->string), SArg(str_last_error(tmp.arena)));
        result.error = true;
        goto end;
    }

    if (capture_output) {
        CloseHandle(stdout_write);
        stdout_write = NULL;
        CloseHandle(stderr_write);
        stderr_write = NULL;
        CloseHandle(input);
        input = INVALID_HANDLE_VALUE;

        bool stdout_over = !opt.stdout_sb;
        bool stderr_over = !opt.stderr_sb;
        while (!(stdout_over && stderr_over)) {
            if (!stdout_over) {
                if (!read_pipe(opt.stdout_sb, stdout_read, &stdout_over)) goto end;
            }

            if (!stderr_over) {
                if (!read_pipe(opt.stderr_sb, stderr_read, &stderr_over)) goto end;
            }
        }
    }

    if (WaitForSingleObject(process_info.hProcess, INFINITE) == WAIT_FAILED) {
        migi_log(Log_Error, "Failed to wait for child process: %.*s", SArg(str_last_error(tmp.arena)));
        result.error = true;
        goto end;
    }

    DWORD exit_code;
    if (!GetExitCodeProcess(process_info.hProcess, &exit_code)) {
        migi_log(Log_Error, "Failed to get process exit code: %.*s", SArg(str_last_error(tmp.arena)));
        result.error = true;
        goto end;
    }
    result.code = exit_code;


end:
    if (stdout_read)                   CloseHandle(stdout_read);
    if (stdout_write)                  CloseHandle(stdout_write);
    if (stderr_read)                   CloseHandle(stderr_read);
    if (stderr_write)                  CloseHandle(stderr_write);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (process_info.hProcess)         CloseHandle(process_info.hProcess);
    if (process_info.hThread)          CloseHandle(process_info.hThread);


    if (cmd->owns_arena) arena_rewind(tmp);
    if (!opt.no_reset) cmd_reset(cmd);

    MIGI_GLOBAL_LOG_LEVEL = prev_log_level;
    return result;
}

#else

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>


// Converts cmd to args to pass to exec functions
char **cmd__to_args(Arena *arena, Cmd *cmd) {
    char **args = arena_push(arena, char *, cmd->args.length + 1);
    args[cmd->args.length] = NULL;

    size_t i = 0;
    strlist_foreach(&cmd->args, arg) {
        args[i++] = str_to_cstr(arena, arg->string);
    }

    return args;
}

static CmdResult cmd_run_opt(Cmd *cmd, CmdOpt opt) {
    CmdResult result = {0};
    if (cmd->args.length == 0) return result;

    LogLevel prev_log_level = MIGI_GLOBAL_LOG_LEVEL;
    if (opt.no_log_cmd) {
        migi_log_set_level(Log_Error);
    }

    Temp tmp = arena_save(cmd->arena);
    migi_log(Log_Info, "Running: %.*s", SArg(strlist_join(tmp.arena, &cmd->args, S(" "))));

    pid_t child_exit_code = -1;
    pid_t ret = fork();
    switch (ret) {
        case -1: {
            migi_log(Log_Error, "Failed to create child process: %s", strerror(errno));
        } break;

        case 0: {
            char **command_args = NULL;
            if (opt.shell) {
                strlist_push(tmp.arena, &cmd->args, S("\0"));  // will convert to a cstring when joined
                command_args = arena_push(tmp.arena, char *, 4 + opt.background);
                int i = 0;
                command_args[i++] = "sh";
                command_args[i++] = "-c";
                command_args[i++] = strlist_join(tmp.arena, &cmd->args, S(" ")).data;
                if (opt.background) {
                    command_args[i++] = "&";
                }
                command_args[i++] = NULL;
            } else {
                command_args = cmd__to_args(tmp.arena, cmd);
            }

            int ret = execvp(command_args[0], command_args);
            if (ret == -1) {
                migi_log(Log_Error, "Failed to run `%s`: %s", command_args[0], strerror(errno));
                exit(1);
            }
            migi_unreachable();
        } break;

        default: {
            int wstatus;
            pid_t child_pid = waitpid(ret, &wstatus, 0);
            if (child_pid == -1) {
                migi_log(Log_Error, "Failed to wait on child process: %s", strerror(errno));
            } else {
                if (WIFEXITED(wstatus)) {
                    child_exit_code = WEXITSTATUS(wstatus);
                } else if (WIFSIGNALED(wstatus)) {
                    migi_log(Log_Error, "Child process killed by: %s", strsignal(WTERMSIG(wstatus)));
                }
            }
        } break;
    }

    arena_rewind(tmp);
    result.code = child_exit_code;

    if (!opt.no_reset) {
        cmd_reset(cmd);
    }
    MIGI_GLOBAL_LOG_LEVEL = prev_log_level;
    return result;
}


#endif

static bool cmd_ok(CmdResult res) {
    return !res.error && res.code == 0;
}

static void cmd_reset(Cmd *cmd) {
    if (cmd->owns_arena) arena_reset(cmd->arena);
    strlist_reset(&cmd->args);
}

static void cmd_free(Cmd *cmd) {
    if (cmd->owns_arena) arena_free(cmd->arena);
    mem_clear(cmd);
}

#endif // ifndef PROCESS_H


#endif // #ifdef MIGI_INCLUDE_PROCESS

#endif // #ifndef MIGI_AMALGAM_H
