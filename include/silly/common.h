#pragma once
#include <stdint.h>
#include <assert.h>

#define WINDOW_NAME "silly"
#define DEFAULT_WIDTH 800
#define DEFAULT_HEIGHT 800

//
// helper macroses
//
#define WRAP_I(v,max) ((v >= 0) ? (v < max ? v : v - max) : v + max)
#define MIN(a,b) (a > b ? b : a)
#define MAX(a,b) (a > b ? a : b)
#define CLAMP(v,min_val,max_val) (MIN(MAX(v, min_val),max_val))

#define DEG_TO_RAD(deg) (deg * M_PI/180)
#define RAD_TO_DEG(rad) (rad * 180 / M_PI)
#define ROUND_UP_TO_NEAREST(n,x) (((n + x - 1) / x) * x)
#define MAP(v,old_min,old_max,new_min,new_max) (((v - old_min)/(old_max - old_min) ) * (new_max - new_min) + new_min)
#define SWAP(TYPE,a,b) do {TYPE t;t = a;a = b;b = t;} while(0)
// uncomment this to see every FREE/ALLOC operation
// #define SILLY_MEMORY_LOG

typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;

struct rendering_context_t;
typedef struct rendering_context_t rendering_context_t;

typedef enum {
    SEVERITY_INFO,
    SEVERITY_WARNING,
    SEVERITY_CRITICAL
} error_severity_e;

#ifdef SILLY_DEBUG
    #define LOG_INFO(message) (log_error(SEVERITY_INFO,message))
    #define LOG_WARNING(message) (log_error(SEVERITY_WARNING,message))
    #define LOG_CRITICAL(message) (log_error(SEVERITY_CRITICAL,message))
    #define SILLY_ASSERT(statement) (assert(statement))
#else
    #define SILLY_ASSERT(statement) ()
    #define LOG_INFO(message) ()
    #define LOG_WARNING(message) ()
    #define LOG_CRITICAL(message) ()
#endif

void log_error(error_severity_e severity,const char* message);

//
// MEMORY
//
char* kstrdup(const char *src);
void* kmalloc(u64 size);
void* krealloc(void* ptr,u64 new_size);
void kfree(void* ptr);
u64 get_num_allocated_bytes();

typedef struct
{
    u32     num_entries;
    char**  names;
    void**  pointers;
} ftable_t;

/*
 * Searches for a specific section and extracts all functions into a separate
 * <name,pointer> table
 *  Returns:
 *   0 - Success
 *  -1 - file operation failed
 *  -2 - target section not found
 *  -3 - no symbol table
 *  -4 - target section exists but has no functions inside
 *  -5/-6/-7 - error occured when trying to get base address of executable
 */
i32 get_function_table(const char* filename, const char* section_name,ftable_t* table);
void free_function_table(ftable_t* table);

//
// UTILITIES
//
u32 hash_32(const char* str);
float rand_float(float min,float max);
void cpuid(u32* eax,u32* ebx,u32* ecx,u32* edx);
void sleep(u32 ms);
