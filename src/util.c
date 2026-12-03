#define _POSIX_C_SOURCE 200809L

#include "util.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

bool util_use_color(void) {
    return isatty(STDOUT_FILENO) && getenv("NO_COLOR") == NULL;
}

int util_mkdir_p(const char *path, mode_t mode) {
    char tmp[PATH_MAX];
    size_t len = strlen(path);

    if (len == 0 || len >= sizeof(tmp)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    memcpy(tmp, path, len + 1);
    if (len > 1 && tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }

    for (char *p = tmp + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, mode) < 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }

    if (mkdir(tmp, mode) < 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

int util_rm_rf(const char *path) {
    struct stat st;
    if (lstat(path, &st) < 0) {
        return (errno == ENOENT) ? 0 : -1;
    }

    if (!S_ISDIR(st.st_mode)) {
        return unlink(path);
    }

    DIR *dir = opendir(path);
    if (!dir) {
        return -1;
    }

    int rc = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char child[PATH_MAX];
        if (snprintf(child, sizeof(child), "%s/%s", path, ent->d_name) >= (int)sizeof(child)) {
            errno = ENAMETOOLONG;
            rc = -1;
            break;
        }
        if (util_rm_rf(child) < 0) {
            rc = -1;
            break;
        }
    }

    closedir(dir);
    if (rc < 0) {
        return -1;
    }
    return rmdir(path);
}

int util_copy_file(const char *src, const char *dst, mode_t mode) {
    int rc = -1;
    int in_fd = -1;
    int out_fd = -1;
    char buf[8192];

    in_fd = open(src, O_RDONLY);
    if (in_fd < 0) {
        goto cleanup;
    }

    out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode & 0777);
    if (out_fd < 0) {
        goto cleanup;
    }

    for (;;) {
        ssize_t nread = read(in_fd, buf, sizeof(buf));
        if (nread < 0) {
            if (errno == EINTR) {
                continue;
            }
            goto cleanup;
        }
        if (nread == 0) {
            break;
        }

        ssize_t written = 0;
        while (written < nread) {
            ssize_t n = write(out_fd, buf + written, (size_t)(nread - written));
            if (n < 0) {
                if (errno == EINTR) {
                    continue;
                }
                goto cleanup;
            }
            written += n;
        }
    }

    if (fchmod(out_fd, mode & 07777) < 0) {
        goto cleanup;
    }

    rc = 0;

cleanup:
    if (in_fd >= 0) {
        close(in_fd);
    }
    if (out_fd >= 0) {
        close(out_fd);
    }
    return rc;
}
