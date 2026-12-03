#ifndef VEIL_SANDBOX_H
#define VEIL_SANDBOX_H

#include <stdbool.h>

typedef struct {
    bool no_net;
    bool auto_yes;
    bool dry_run;
    bool json_out;
    const char *target_dir;
} veil_opts_t;

int sandbox_run(const veil_opts_t *opts, const char *upper_dir, const char *work_dir,
                char *const cmd_argv[], int *cmd_exit_code);

#endif
