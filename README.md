# veil

**Preview before you apply.** Run any Linux command inside a fast, unprivileged OverlayFS + Namespace sandbox, inspect every created/modified/deleted file and diff, then decide whether to apply or discard.

## Why?

Ever wished Linux had `Ctrl+Z` before running:
```bash
veil rm -rf *.log
veil sed -i 's/old/new/g' *.conf
veil --no-net ./untrusted-script.sh
```
The command runs normally and believes it modified your directory—while your real files stay untouched until you press `a` to apply.

## Quick Start

```bash
# Interactive preview -> [a]pply, [d]iff, [q]uit
veil sh -c 'echo "hello" > test.txt && rm -f old.txt'

# Block all network access inside the sandbox
veil --no-net ./install.sh

# Dry-run or JSON output for scripts
veil --dry-run rm -rf build/
veil --json touch example.txt
```

## Build & Install

Requirements: Linux kernel >= 5.11 (unprivileged OverlayFS `userxattr`), `gcc`/`make`, and optionally `musl-tools` for static binaries.

```bash
make release          # Optimized build
make static           # Single ~66KB static binary via musl-gcc
sudo make install     # Installs to /usr/local/bin/veil
make test             # Run integration suite with ASan + UBSan
```

### Ubuntu 24.04+ AppArmor Note

Modern Ubuntu restricts unprivileged user namespaces by default. After `sudo make install`, install the bundled AppArmor profile:

```bash
sudo install -Dm644 contrib/apparmor/veil /etc/apparmor.d/veil
sudo apparmor_parser -r /etc/apparmor.d/veil
```

## License

MIT
