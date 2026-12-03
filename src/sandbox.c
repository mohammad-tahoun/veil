#define _GNU_SOURCE

#include "sandbox.h"

#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <unistd.h>

static int write_proc_file(const char *path, const char *data) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return -1;
    }
    size_t len = strlen(data);
    ssize_t written = write(fd, data, len);
    int saved_errno = errno;
    close(fd);
    errno = saved_errno;
    return (written < 0 || (size_t)written != len) ? -1 : 0;
}

static int setup_user_ns(uid_t uid, gid_t gid) {
    char buf[64];

    if (write_proc_file("/proc/self/setgroups", "deny") < 0) {
        return -1;
    }

    int n = snprintf(buf, sizeof(buf), "0 %u 1\n", (unsigned)uid);
    if (n < 0 || n >= (int)sizeof(buf)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (write_proc_file("/proc/self/uid_map", buf) < 0) {
        return -1;
    }

    n = snprintf(buf, sizeof(buf), "0 %u 1\n", (unsigned)gid);
    if (n < 0 || n >= (int)sizeof(buf)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (write_proc_file("/proc/self/gid_map", buf) < 0) {
        return -1;
    }

    return 0;
}

int sandbox_run(const veil_opts_t *opts, const char *upper_dir, const char *work_dir,
                char *const cmd_argv[], int *cmd_exit_code) {
    if (strcmp(opts->target_dir, "/") == 0) {
        fprintf(stderr, "veil: sandboxing '/' directly is not supported in v0.1\n");
        return -1;
    }

    uid_t uid = getuid();
    gid_t gid = getgid();

    struct sigaction sa_ign;
    struct sigaction old_int;
    struct sigaction old_quit;
    memset(&sa_ign, 0, sizeof(sa_ign));
    sa_ign.sa_handler = SIG_IGN;
    sigemptyset(&sa_ign.sa_mask);

    if (sigaction(SIGINT, &sa_ign, &old_int) < 0 ||
        sigaction(SIGQUIT, &sa_ign, &old_quit) < 0) {
        perror("veil: sigaction");
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("veil: fork");
        sigaction(SIGINT, &old_int, NULL);
        sigaction(SIGQUIT, &old_quit, NULL);
        return -1;
    }

    if (pid == 0) {
        sigaction(SIGINT, &old_int, NULL);
        sigaction(SIGQUIT, &old_quit, NULL);

        int flags = CLONE_NEWUSER | CLONE_NEWNS | (opts->no_net ? CLONE_NEWNET : 0);
        if (unshare(flags) < 0) {
            perror("veil: unshare");
            _exit(126);
        }

        if (setup_user_ns(uid, gid) < 0) {
            perror("veil: setup_user_ns");
            _exit(126);
        }

        if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) < 0) {
            perror("veil: mount MS_PRIVATE");
            _exit(126);
        }

        char mount_opts[16384];
        int n = snprintf(mount_opts, sizeof(mount_opts),
                         "lowerdir=%s,upperdir=%s,workdir=%s,userxattr",
                         opts->target_dir, upper_dir, work_dir);
        if (n < 0 || n >= (int)sizeof(mount_opts)) {
            fprintf(stderr, "veil: mount options too long\n");
            _exit(126);
        }

        if (mount("overlay", opts->target_dir, "overlay", 0, mount_opts) < 0) {
            perror("veil: mount overlay");
            _exit(126);
        }

        if (chdir(opts->target_dir) < 0) {
            perror("veil: chdir");
            _exit(126);
        }

        execvp(cmd_argv[0], cmd_argv);
        fprintf(stderr, "veil: execvp('%s'): %s\n", cmd_argv[0], strerror(errno));
        _exit(127);
    }

    int status = 0;
    int wait_rc = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) {
            continue;
        }
        perror("veil: waitpid");
        wait_rc = -1;
        break;
    }

    sigaction(SIGINT, &old_int, NULL);
    sigaction(SIGQUIT, &old_quit, NULL);

    if (wait_rc < 0) {
        return -1;
    }

    if (WIFEXITED(status)) {
        *cmd_exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        *cmd_exit_code = 128 + WTERMSIG(status);
    } else {
        *cmd_exit_code = 1;
    }

    return 0;
}
