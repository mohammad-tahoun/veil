#define _GNU_SOURCE

#include "apply.h"
#include "diff.h"
#include "sandbox.h"
#include "util.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define VEIL_VERSION "0.1.0"

static void print_usage(FILE *stream) {
    fprintf(stream, "Usage: veil [OPTIONS] [--] <command> [args...]\n\n"
                    "Options:\n"
                    "  -d, --dir <path>   Directory to sandbox (default: current dir)\n"
                    "      --no-net       Disable network access inside sandbox\n"
                    "      --json         Print summary as JSON (implies dry-run unless -y)\n"
                    "  -y, --yes          Automatically apply changes without prompt\n"
                    "  -n, --dry-run      Discard changes automatically without prompt\n"
                    "  -h, --help         Show this help\n"
                    "  -v, --version      Show version\n");
}

static bool path_is_under(const char *child, const char *parent) {
    size_t plen = strlen(parent);
    if (plen == 1 && parent[0] == '/') {
        return child[0] == '/';
    }
    return strncmp(child, parent, plen) == 0 && (child[plen] == '\0' || child[plen] == '/');
}

static int create_sandbox_tmp(const char *target_dir, char *out, size_t out_sz) {
    const char *candidates[3] = {"/tmp", "/dev/shm", getenv("XDG_RUNTIME_DIR")};

    for (size_t i = 0; i < 3; i++) {
        const char *base = candidates[i];
        if (!base || base[0] == '\0') {
            continue;
        }
        char base_abs[PATH_MAX];
        if (!realpath(base, base_abs)) {
            continue;
        }
        if (path_is_under(base_abs, target_dir)) {
            continue;
        }
        if (snprintf(out, out_sz, "%s/veil-XXXXXX", base_abs) >= (int)out_sz) {
            continue;
        }
        if (mkdtemp(out)) {
            return 0;
        }
    }

    fprintf(stderr, "veil: failed to find usable temporary directory outside '%s'\n", target_dir);
    return -1;
}

static char prompt_action(void) {
    for (;;) {
        printf("\n[a]pply changes  [d]iff details  [q]uit (discard): ");
        fflush(stdout);

        char line[32];
        if (!fgets(line, sizeof(line), stdin)) {
            return 'q';
        }
        char c = line[0];
        if (c == 'a' || c == 'A') {
            return 'a';
        }
        if (c == 'd' || c == 'D') {
            return 'd';
        }
        if (c == 'q' || c == 'Q' || c == '\n') {
            return 'q';
        }
        printf("Invalid choice. Enter 'a', 'd', or 'q'.\n");
    }
}

int main(int argc, char *argv[]) {
    int rc = 1;
    veil_opts_t opts = {0};
    const char *dir_arg = ".";
    int cmd_idx = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) {
            cmd_idx = i + 1;
            break;
        }
        if (argv[i][0] != '-' || argv[i][1] == '\0') {
            cmd_idx = i;
            break;
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(stdout);
            return 0;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
            printf("veil %s\n", VEIL_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--no-net") == 0) {
            opts.no_net = true;
        } else if (strcmp(argv[i], "--json") == 0) {
            opts.json_out = true;
        } else if (strcmp(argv[i], "-y") == 0 || strcmp(argv[i], "--yes") == 0) {
            opts.auto_yes = true;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--dry-run") == 0) {
            opts.dry_run = true;
        } else if (strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--dir") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "veil: %s requires a path\n", argv[i]);
                return 2;
            }
            dir_arg = argv[++i];
        } else {
            fprintf(stderr, "veil: unknown option '%s'\n", argv[i]);
            print_usage(stderr);
            return 2;
        }
    }

    if (cmd_idx < 0 || cmd_idx >= argc) {
        print_usage(stderr);
        return 2;
    }

    char target_abs[PATH_MAX];
    if (!realpath(dir_arg, target_abs)) {
        fprintf(stderr, "veil: realpath('%s'): %s\n", dir_arg, strerror(errno));
        return 1;
    }
    opts.target_dir = target_abs;

    char tmp_root[PATH_MAX];
    if (create_sandbox_tmp(opts.target_dir, tmp_root, sizeof(tmp_root)) < 0) {
        return 1;
    }

    char upper_dir[PATH_MAX];
    char work_dir[PATH_MAX];
    if (snprintf(upper_dir, sizeof(upper_dir), "%s/upper", tmp_root) >= (int)sizeof(upper_dir) ||
        snprintf(work_dir, sizeof(work_dir), "%s/work", tmp_root) >= (int)sizeof(work_dir)) {
        fprintf(stderr, "veil: path too long\n");
        goto cleanup;
    }

    if (mkdir(upper_dir, 0700) < 0 || mkdir(work_dir, 0700) < 0) {
        perror("veil: mkdir sandbox dirs");
        goto cleanup;
    }

    int cmd_exit = 0;
    veil_change_list_t changes = {0};

    if (sandbox_run(&opts, upper_dir, work_dir, &argv[cmd_idx], &cmd_exit) < 0) {
        goto cleanup;
    }

    if (diff_scan(opts.target_dir, upper_dir, &changes) < 0) {
        goto cleanup;
    }

    if (opts.json_out) {
        bool applied = false;
        if (changes.count > 0 && opts.auto_yes && !opts.dry_run) {
            if (apply_changes(opts.target_dir, upper_dir, &changes) < 0) {
                goto cleanup_changes;
            }
            applied = true;
        }
        diff_print_json(&changes, opts.target_dir, cmd_exit, applied);
        rc = cmd_exit;
        goto cleanup_changes;
    }

    if (changes.count == 0) {
        printf("\nveil: no filesystem changes in %s\n", opts.target_dir);
        rc = cmd_exit;
        goto cleanup_changes;
    }

    diff_print(&changes, util_use_color());

    if (opts.dry_run) {
        printf("veil: dry-run mode, changes discarded.\n");
        rc = cmd_exit;
        goto cleanup_changes;
    }

    if (opts.auto_yes) {
        if (apply_changes(opts.target_dir, upper_dir, &changes) < 0) {
            goto cleanup_changes;
        }
        rc = cmd_exit;
        goto cleanup_changes;
    }

    for (;;) {
        char action = prompt_action();
        if (action == 'd') {
            diff_show_details(opts.target_dir, upper_dir, &changes);
        } else if (action == 'a') {
            if (apply_changes(opts.target_dir, upper_dir, &changes) < 0) {
                goto cleanup_changes;
            }
            printf("veil: applied %zu change(s).\n", changes.count);
            rc = cmd_exit;
            break;
        } else {
            printf("veil: changes discarded.\n");
            rc = cmd_exit;
            break;
        }
    }

cleanup_changes:
    diff_free(&changes);
cleanup:
    util_rm_rf(tmp_root);
    return rc;
}
