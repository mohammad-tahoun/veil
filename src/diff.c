#define _GNU_SOURCE

#include "diff.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

static int add_change(veil_change_list_t *list, veil_change_kind_t kind, const char *rel_path,
                      bool is_dir, bool is_opaque) {
    if (list->count == list->capacity) {
        size_t new_cap = (list->capacity == 0) ? 16 : list->capacity * 2;
        veil_change_t *tmp = realloc(list->items, new_cap * sizeof(*tmp));
        if (!tmp) {
            perror("veil: realloc");
            return -1;
        }
        list->items = tmp;
        list->capacity = new_cap;
    }

    char *copy = strdup(rel_path);
    if (!copy) {
        perror("veil: strdup");
        return -1;
    }

    list->items[list->count].kind = kind;
    list->items[list->count].rel_path = copy;
    list->items[list->count].is_dir = is_dir;
    list->items[list->count].is_opaque = is_opaque;
    list->count++;
    return 0;
}

static bool dir_is_opaque(const char *upper_path) {
    char val[8];
    ssize_t n = lgetxattr(upper_path, "user.overlay.opaque", val, sizeof(val));
    return (n == 1 && val[0] == 'y');
}

static int scan_recursive(const char *target_root, const char *upper_root, const char *rel_prefix,
                          veil_change_list_t *out) {
    char upper_dir_path[PATH_MAX];
    if (rel_prefix[0] == '\0') {
        if (snprintf(upper_dir_path, sizeof(upper_dir_path), "%s", upper_root) >=
            (int)sizeof(upper_dir_path)) {
            errno = ENAMETOOLONG;
            return -1;
        }
    } else {
        if (snprintf(upper_dir_path, sizeof(upper_dir_path), "%s/%s", upper_root, rel_prefix) >=
            (int)sizeof(upper_dir_path)) {
            errno = ENAMETOOLONG;
            return -1;
        }
    }

    DIR *dir = opendir(upper_dir_path);
    if (!dir) {
        perror("veil: opendir upper");
        return -1;
    }

    int rc = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }

        char rel_path[PATH_MAX];
        if (rel_prefix[0] == '\0') {
            if (snprintf(rel_path, sizeof(rel_path), "%s", ent->d_name) >= (int)sizeof(rel_path)) {
                errno = ENAMETOOLONG;
                rc = -1;
                break;
            }
        } else {
            if (snprintf(rel_path, sizeof(rel_path), "%s/%s", rel_prefix, ent->d_name) >=
                (int)sizeof(rel_path)) {
                errno = ENAMETOOLONG;
                rc = -1;
                break;
            }
        }

        char upper_path[PATH_MAX];
        char target_path[PATH_MAX];
        if (snprintf(upper_path, sizeof(upper_path), "%s/%s", upper_root, rel_path) >=
                (int)sizeof(upper_path) ||
            snprintf(target_path, sizeof(target_path), "%s/%s", target_root, rel_path) >=
                (int)sizeof(target_path)) {
            errno = ENAMETOOLONG;
            rc = -1;
            break;
        }

        struct stat u_st;
        if (lstat(upper_path, &u_st) < 0) {
            perror("veil: lstat upper");
            rc = -1;
            break;
        }

        struct stat t_st;
        bool exists_in_target = (lstat(target_path, &t_st) == 0);
        if (!exists_in_target && errno != ENOENT) {
            perror("veil: lstat target");
            rc = -1;
            break;
        }

        /* OverlayFS marks deletions as char device (0, 0) */
        if (S_ISCHR(u_st.st_mode) && major(u_st.st_rdev) == 0 && minor(u_st.st_rdev) == 0) {
            if (exists_in_target) {
                if (add_change(out, VEIL_DELETED, rel_path, S_ISDIR(t_st.st_mode), false) < 0) {
                    rc = -1;
                    break;
                }
            }
            continue;
        }

        if (S_ISDIR(u_st.st_mode)) {
            bool opaque = dir_is_opaque(upper_path);
            if (!exists_in_target) {
                if (add_change(out, VEIL_CREATED, rel_path, true, opaque) < 0) {
                    rc = -1;
                    break;
                }
            } else if (opaque) {
                if (add_change(out, VEIL_MODIFIED, rel_path, true, true) < 0) {
                    rc = -1;
                    break;
                }
            }
            if (scan_recursive(target_root, upper_root, rel_path, out) < 0) {
                rc = -1;
                break;
            }
            continue;
        }

        veil_change_kind_t kind = exists_in_target ? VEIL_MODIFIED : VEIL_CREATED;
        if (add_change(out, kind, rel_path, false, false) < 0) {
            rc = -1;
            break;
        }
    }

    closedir(dir);
    return rc;
}

static int cmp_change(const void *a, const void *b) {
    const veil_change_t *ca = (const veil_change_t *)a;
    const veil_change_t *cb = (const veil_change_t *)b;
    return strcmp(ca->rel_path, cb->rel_path);
}

int diff_scan(const char *target_dir, const char *upper_dir, veil_change_list_t *out) {
    out->items = NULL;
    out->count = 0;
    out->capacity = 0;

    if (scan_recursive(target_dir, upper_dir, "", out) < 0) {
        diff_free(out);
        return -1;
    }

    if (out->count > 1) {
        qsort(out->items, out->count, sizeof(out->items[0]), cmp_change);
    }
    return 0;
}

void diff_print(const veil_change_list_t *list, bool color) {
    size_t n_created = 0;
    size_t n_modified = 0;
    size_t n_deleted = 0;

    const char *c_green = color ? "\033[32m" : "";
    const char *c_yellow = color ? "\033[33m" : "";
    const char *c_red = color ? "\033[31m" : "";
    const char *c_bold = color ? "\033[1m" : "";
    const char *c_reset = color ? "\033[0m" : "";

    printf("\n%s=== veil sandbox summary ===%s\n", c_bold, c_reset);
    for (size_t i = 0; i < list->count; i++) {
        const veil_change_t *item = &list->items[i];
        const char *suffix = item->is_dir ? "/" : "";
        if (item->kind == VEIL_CREATED) {
            n_created++;
            printf("  %s[+] %s%s%s\n", c_green, item->rel_path, suffix, c_reset);
        } else if (item->kind == VEIL_MODIFIED) {
            n_modified++;
            printf("  %s[~] %s%s%s%s\n", c_yellow, item->rel_path, suffix,
                   item->is_opaque ? " (replaced dir)" : "", c_reset);
        } else {
            n_deleted++;
            printf("  %s[-] %s%s%s\n", c_red, item->rel_path, suffix, c_reset);
        }
    }

    printf("\nSummary: %s+%zu created%s, %s~%zu modified%s, %s-%zu deleted%s\n", c_green, n_created,
           c_reset, c_yellow, n_modified, c_reset, c_red, n_deleted, c_reset);
}

static void print_json_str(const char *s) {
    putchar('"');
    for (size_t i = 0; s[i] != '\0'; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            printf("\\%c", c);
        } else if (c == '\n') {
            printf("\\n");
        } else if (c == '\r') {
            printf("\\r");
        } else if (c == '\t') {
            printf("\\t");
        } else if (c < 0x20) {
            printf("\\u%04x", c);
        } else {
            putchar(c);
        }
    }
    putchar('"');
}

void diff_print_json(const veil_change_list_t *list, const char *target_dir, int cmd_exit,
                     bool applied) {
    printf("{\n  \"target\": ");
    print_json_str(target_dir);
    printf(",\n  \"exit_code\": %d,\n  \"applied\": %s,\n  \"changes\": [", cmd_exit,
           applied ? "true" : "false");

    for (size_t i = 0; i < list->count; i++) {
        const veil_change_t *item = &list->items[i];
        const char *kind_str = "deleted";
        if (item->kind == VEIL_CREATED) {
            kind_str = "created";
        } else if (item->kind == VEIL_MODIFIED) {
            kind_str = "modified";
        }
        printf("%s\n    {\"kind\": \"%s\", \"path\": ", (i == 0) ? "" : ",", kind_str);
        print_json_str(item->rel_path);
        printf(", \"is_dir\": %s}", item->is_dir ? "true" : "false");
    }

    printf("%s]\n}\n", (list->count > 0) ? "\n  " : "");
}

static void run_diff_cmd(const char *old_file, const char *new_file, const char *rel_path) {
    char label_old[PATH_MAX + 4];
    char label_new[PATH_MAX + 4];
    snprintf(label_old, sizeof(label_old), "a/%s", rel_path);
    snprintf(label_new, sizeof(label_new), "b/%s", rel_path);

    pid_t pid = fork();
    if (pid < 0) {
        perror("veil: fork diff");
        return;
    }
    if (pid == 0) {
        char *const args[] = {"diff",
                              "-u",
                              "--label",
                              label_old,
                              "--label",
                              label_new,
                              (char *)(uintptr_t)old_file,
                              (char *)(uintptr_t)new_file,
                              NULL};
        execvp("diff", args);
        perror("veil: execvp diff");
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
}

void diff_show_details(const char *target_dir, const char *upper_dir,
                       const veil_change_list_t *list) {
    for (size_t i = 0; i < list->count; i++) {
        const veil_change_t *item = &list->items[i];
        if (item->is_dir) {
            continue;
        }
        if (item->kind == VEIL_DELETED) {
            printf("\n--- deleted: %s\n", item->rel_path);
            continue;
        }

        char upper_path[PATH_MAX];
        char target_path[PATH_MAX];
        if (snprintf(upper_path, sizeof(upper_path), "%s/%s", upper_dir, item->rel_path) >=
                (int)sizeof(upper_path) ||
            snprintf(target_path, sizeof(target_path), "%s/%s", target_dir, item->rel_path) >=
                (int)sizeof(target_path)) {
            continue;
        }

        const char *old_file = (item->kind == VEIL_CREATED) ? "/dev/null" : target_path;
        printf("\n");
        run_diff_cmd(old_file, upper_path, item->rel_path);
    }
}

void diff_free(veil_change_list_t *list) {
    if (!list) {
        return;
    }
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].rel_path);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}
