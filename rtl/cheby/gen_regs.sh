#!/usr/bin/env bash
# Regenerate the TileVeil Cheby CSR block + C header from rtl/cheby/tileveil_regs.cheby.
#
# Requires CERN Cheby (the PyPI package is `cheby-hdl`, NOT `cheby`):
#   python3 -m venv .venv && .venv/bin/pip install cheby-hdl
# The generated files are committed so the normal build does not require Cheby.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT_DIR="$ROOT/rtl/cheby/gen"

if [[ -n "${CHEBY:-}" ]]; then
    CHEBY_BIN="$CHEBY"
elif [[ -x "$ROOT/.venv/bin/cheby" ]]; then
    CHEBY_BIN="$ROOT/.venv/bin/cheby"
else
    CHEBY_BIN="cheby"
fi

mkdir -p "$OUT_DIR"
cd "$ROOT"
"$CHEBY_BIN" -i rtl/cheby/tileveil_regs.cheby \
    --gen-hdl rtl/cheby/gen/tileveil_regs.v --hdl verilog \
    --gen-c rtl/cheby/gen/tileveil_regs.h \
    --header none
echo "Generated rtl/cheby/gen/tileveil_regs.v and rtl/cheby/gen/tileveil_regs.h with $("$CHEBY_BIN" --version)"
