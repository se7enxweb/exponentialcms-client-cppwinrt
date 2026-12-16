#!/usr/bin/env bash
# Generates include/exponential/winrt/api.h from schema/exponential-core.openapi.json (scripts/generate.py, Python 3).
set -euo pipefail
cd "$(dirname "$0")/.."
python3 scripts/generate.py schema/exponential-core.openapi.json include/exponential/winrt/api.h
