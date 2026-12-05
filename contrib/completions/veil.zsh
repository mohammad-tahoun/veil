#compdef veil
# Zsh completion for veil. Source this file after compinit, or place it in
# your fpath as _veil.

_veil() {
    _arguments -s \
        '(-d --dir)'{-d,--dir}'[directory to sandbox]:directory:_directories' \
        '--no-net[disable network access inside the sandbox]' \
        '--json[print the change summary as JSON]' \
        '(-y --yes)'{-y,--yes}'[apply all changes without prompting]' \
        '(-n --dry-run)'{-n,--dry-run}'[discard all changes without prompting]' \
        '(-h --help)'{-h,--help}'[show help]' \
        '(-v --version)'{-v,--version}'[show version]' \
        '1:command:_command_names' \
        '*::command argument:_normal'
}

if (( $+functions[compdef] )); then
    compdef _veil veil
fi
