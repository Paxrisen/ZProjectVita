#!/usr/bin/env bash
# Quellen ins oeffentliche Repo kopieren (nur versionierte Dateien, keine Spieldaten): tools/sync_public.sh ../z-vita
set -euo pipefail
Z=$(cd "$1" && pwd); cd "$(dirname "$0")/.."
git ls-files -z CMakeLists.txt THIRD-PARTY-NOTICES.md .gitignore src patcher info pkg/sce_sys tests/chat tests/difftest tests/original tests/patcher_linux.sh tools/recomp_z.py tools/make_patcher.sh tools/make_font.py tools/build_linux.sh | xargs -0 cp --parents -t "$Z"
