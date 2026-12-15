// What two PrBoom files (lprintf.c, d_main.c) use from retro-go, for the PC tools: implemented in pc_platform.c.
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>

#define RG_LOG_PRINTF 0
void rg_system_vlog(int level, const char *context, const char *format, va_list va);
void rg_system_panic(const char *context, const char *message) __attribute__((noreturn));
#define RG_PANIC(message) rg_system_panic(__func__, message)
bool rg_extension_match(const char *filename, const char *extensions);
bool rg_storage_unzip_file(const char *zip_path, const char *filter, void **data_ptr, size_t *data_len, int flags);
