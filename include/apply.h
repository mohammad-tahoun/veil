#ifndef VEIL_APPLY_H
#define VEIL_APPLY_H

#include "diff.h"

int apply_changes(const char *target_dir, const char *upper_dir,
                  const veil_change_list_t *list);

#endif
