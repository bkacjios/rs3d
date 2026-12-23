#!/bin/sh
# Addresses in script values, with the 64-bit compiler.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp)
trap 'rm -f "$out"' EXIT
${CC:-cc} -w -Isrc -include re/prelude.h -DRE_STANDALONE tests/scripts/t_value.c -o "$out"
"$out"
