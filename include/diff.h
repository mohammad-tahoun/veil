#ifndef VEIL_DIFF_H
#define VEIL_DIFF_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    VEIL_CREATED = 0,
    VEIL_MODIFIED,
    VEIL_DELETED
} veil_change_kind_t;

typedef struct {
    veil_change_kind_t kind;
    char *rel_path;
    bool is_dir;
    bool is_opaque;
} veil_change_t;

typedef struct {
    veil_change_t *items;
    size_t count;
    size_t capacity;
} veil_change_list_t;

int diff_scan(const char *target_dir, const char *upper_dir, veil_change_list_t *out);
void diff_print(const veil_change_list_t *list, bool color);
void diff_print_json(const veil_change_list_t *list, const char *target_dir,
                     int cmd_exit, bool applied);
void diff_show_details(const char *target_dir, const char *upper_dir,
                       const veil_change_list_t *list);
void diff_free(veil_change_list_t *list);

#endif
