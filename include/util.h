#ifndef VEIL_UTIL_H
#define VEIL_UTIL_H

#include <stdbool.h>
#include <sys/types.h>

bool util_use_color(void);
int util_mkdir_p(const char *path, mode_t mode);
int util_rm_rf(const char *path);
int util_copy_file(const char *src, const char *dst, mode_t mode);

#endif
