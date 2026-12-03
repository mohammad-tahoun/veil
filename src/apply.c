#define _POSIX_C_SOURCE 200809L

#include "apply.h"
#include "util.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int ensure_parent_dir(const char *path) {
    char tmp[PATH_MAX];
    size_t len = strlen(path);
    if (len >= sizeof(tmp)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(tmp, path, len + 1);
    char *slash = strrchr(tmp, '/');
    if (!slash || slash == tmp) {
        return 0;
    }
    *slash = '\0';
    return util_mkdir_p(tmp, 0755);
}

int apply_changes(const char *target_dir, const char *upper_dir,
                  const veil_change_list_t *list) {
    for (size_t i = 0; i < list->count; i++) {
        const veil_change_t *item = &list->items[i];

        char target_path[PATH_MAX];
        char upper_path[PATH_MAX];
        if (snprintf(target_path, sizeof(target_path), "%s/%s", target_dir, item->rel_path) >=
                (int)sizeof(target_path) ||
            snprintf(upper_path, sizeof(upper_path), "%s/%s", upper_dir, item->rel_path) >=
                (int)sizeof(upper_path)) {
            errno = ENAMETOOLONG;
            perror("veil: path");
            return -1;
        }

        if (item->kind == VEIL_DELETED) {
            if (util_rm_rf(target_path) < 0) {
                fprintf(stderr, "veil: failed to remove '%s': %s\n", target_path,
                        strerror(errno));
                return -1;
            }
            continue;
        }

        struct stat u_st;
        if (lstat(upper_path, &u_st) < 0) {
            fprintf(stderr, "veil: lstat('%s'): %s\n", upper_path, strerror(errno));
            return -1;
        }

        if (S_ISDIR(u_st.st_mode)) {
            if (item->is_opaque) {
                if (util_rm_rf(target_path) < 0) {
                    fprintf(stderr, "veil: failed to replace dir '%s': %s\n", target_path,
                            strerror(errno));
                    return -1;
                }
            }
            if (util_mkdir_p(target_path, u_st.st_mode & 07777) < 0) {
                fprintf(stderr, "veil: mkdir('%s'): %s\n", target_path, strerror(errno));
                return -1;
            }
            if (chmod(target_path, u_st.st_mode & 07777) < 0) {
                fprintf(stderr, "veil: chmod('%s'): %s\n", target_path, strerror(errno));
                return -1;
            }
            continue;
        }

        if (ensure_parent_dir(target_path) < 0) {
            fprintf(stderr, "veil: mkdir parent for '%s': %s\n", target_path, strerror(errno));
            return -1;
        }

        struct stat t_st;
        if (lstat(target_path, &t_st) == 0) {
            if (S_ISDIR(t_st.st_mode) || S_ISLNK(t_st.st_mode) || S_ISLNK(u_st.st_mode)) {
                if (util_rm_rf(target_path) < 0) {
                    fprintf(stderr, "veil: failed to clear '%s': %s\n", target_path,
                            strerror(errno));
                    return -1;
                }
            }
        }

        if (S_ISLNK(u_st.st_mode)) {
            char link_target[PATH_MAX];
            ssize_t link_len = readlink(upper_path, link_target, sizeof(link_target) - 1);
            if (link_len < 0) {
                fprintf(stderr, "veil: readlink('%s'): %s\n", upper_path, strerror(errno));
                return -1;
            }
            link_target[link_len] = '\0';
            if (symlink(link_target, target_path) < 0) {
                fprintf(stderr, "veil: symlink('%s'): %s\n", target_path, strerror(errno));
                return -1;
            }
            continue;
        }

        if (S_ISREG(u_st.st_mode)) {
            if (util_copy_file(upper_path, target_path, u_st.st_mode) < 0) {
                fprintf(stderr, "veil: copy to '%s': %s\n", target_path, strerror(errno));
                return -1;
            }
        }
    }

    return 0;
}
