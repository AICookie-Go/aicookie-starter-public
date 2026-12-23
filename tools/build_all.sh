#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
case "${1:-all}" in all|s3) ;; *) exit 2 ;; esac
exec python3 "$root/tools/aicookie.py" build
