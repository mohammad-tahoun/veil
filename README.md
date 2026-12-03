# veil

![CI](https://github.com/mohammad-tahoun/veil/actions/workflows/ci.yml/badge.svg)

**Preview before you apply.** Run any Linux command inside a fast, unprivileged OverlayFS + Namespace sandbox, inspect every created/modified/deleted file and diff, then decide whether to apply or discard.

Ever wished Linux had `Ctrl+Z` before running a dangerous command? `veil` lets a command run normally inside an isolated copy-on-write layer—while your real files stay untouched until you approve.

---

## Real-World Use Cases

### 1. Safe wildcard deletion (`rm -rf`)
```bash
veil rm -rf *.tmp
veil rm -rf build_*
```
See the exact list of files that would be deleted—press `a` to apply, or `q` if something important got caught in the glob.

### 2. Defuse "tarbombs" before unpacking
```bash
veil tar -xzf unknown.tar.gz
# or
veil unzip archive.zip
```
Not sure if an archive extracts cleanly into one folder or scatters 200 files in your current directory? Run it under `veil` first; if it makes a mess, press `q` and nothing touched your disk.

### 3. Bulk edits with line-by-line diff preview
```bash
veil sed -i 's/127.0.0.1/10.0.0.5/g' *.conf
```
Press `d` to inspect the unified diff (`diff -u`) before deciding to apply (`a`) or discard (`q`).

### 4. Run untrusted scripts completely offline
```bash
veil --no-net ./unknown_script.sh
```
Disables network access inside the sandbox (`CLONE_NEWNET`) and catches every file the script tries to create, modify, or delete before it happens.

### 5. Target specific directories, dry-runs, and scripting
```bash
veil -d /path/to/dir --dry-run make clean   # preview and discard automatically
veil --json touch example.txt               # machine-readable JSON summary
```

---

## Example Output

```text
$ veil sh -c 'echo "hello" > demo.txt && rm -f old.log'

=== veil sandbox summary ===
  [+] demo.txt
  [-] old.log

Summary: +1 created, ~0 modified, -1 deleted

[a]pply changes  [d]iff details  [q]uit (discard):
```

---

## Options

| Flag | Description |
| --- | --- |
| `-d, --dir <path>` | Directory to sandbox (default: current working directory) |
| `--no-net` | Disable network access inside the sandbox (`CLONE_NEWNET`) |
| `--json` | Output change summary as JSON (implies `--dry-run` unless `-y`) |
| `-y, --yes` | Apply all changes automatically without prompting |
| `-n, --dry-run` | Discard all changes automatically without prompting |
| `-h, --help` | Show help message |
| `-v, --version` | Show version |

---

## Good to Know

1. **Shell redirections and pipes (`>`, `&&`, `|`):**
   Wrap compound shell expressions in `sh -c '...'` so the outer shell does not run `>` before `veil` starts:
   ```bash
   veil sh -c 'cat a.txt b.txt > merged.txt && rm a.txt'
   ```
2. **Scope in `v0.1.0`:**
   `veil` isolates your target directory (`.` or `-d <path>`) and everything inside it. Writes outside that directory are not covered yet (multi-dir / full-root mode is planned for `v0.2`).

---

## Build & Install

**Requirements:** Linux kernel >= 5.11 (unprivileged OverlayFS `userxattr`), `gcc`/`make`, and optionally `musl-tools` for static builds.

```bash
git clone https://github.com/mohammad-tahoun/veil.git
cd veil
make release          # Optimized build
make static           # Single ~66KB static binary via musl-gcc
sudo make install     # Installs to /usr/local/bin/veil
make test             # Run integration suite with ASan + UBSan
```

### Ubuntu 24.04+ AppArmor Note

Modern Ubuntu restricts unprivileged user namespaces by default. After `sudo make install`, install the bundled AppArmor profile once:

```bash
sudo install -Dm644 contrib/apparmor/veil /etc/apparmor.d/veil
sudo apparmor_parser -r /etc/apparmor.d/veil
```

## Roadmap (`v0.2`)

- `--export <file.tar>` to save sandbox changes as a tarball instead of applying
- Selective per-file apply (`[s]elect`)
- Multi-directory / full-root (`--root`) sandboxing via `pivot_root`

## License

MIT
