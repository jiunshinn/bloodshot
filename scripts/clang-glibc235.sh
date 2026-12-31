#!/usr/bin/env bash
# Blood compiler driver for Linux packages built on a newer distribution.
# Pass ordinary compile commands through. Only change the ELF link command.
set -euo pipefail
for flag in "$@"; do
    case $flag in -c|-S|-E|--version) exec clang "$@" ;; esac
done
exec clang "$@" -Wl,-z,nopack-relative-relocs
