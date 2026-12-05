# Bash completion for veil. Source this file from ~/.bashrc.
_veil_collect() {
    local line
    COMPREPLY=()
    while IFS= read -r line; do
        COMPREPLY+=("$line")
    done < <("$@")
}

_veil() {
    local cur prev
    COMPREPLY=()
    cur="${COMP_WORDS[COMP_CWORD]}"
    prev="${COMP_WORDS[COMP_CWORD - 1]}"

    case "$prev" in
        -d|--dir)
            _veil_collect compgen -d -- "$cur"
            compopt -o filenames 2>/dev/null || true
            return 0
            ;;
    esac

    if [[ "$cur" == -* ]]; then
        local opts="-d --dir --no-net --json -y --yes -n --dry-run -h --help -v --version"
        _veil_collect compgen -W "$opts" -- "$cur"
        return 0
    fi

    # Complete the command to sandbox. Once a command is present, offer its files.
    local i
    for ((i = 1; i < COMP_CWORD; i++)); do
        case "${COMP_WORDS[i]}" in
            -d|--dir) ((i++)) ;;
            -*) ;;
            *)
                _veil_collect compgen -f -- "$cur"
                compopt -o filenames 2>/dev/null || true
                return 0
                ;;
        esac
    done
    _veil_collect compgen -c -- "$cur"
}

complete -F _veil veil
