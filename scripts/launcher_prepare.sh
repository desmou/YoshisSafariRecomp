#!/usr/bin/env bash
# RecompLauncher's setup step on Linux: put the pack's build tools on PATH and
# run launcher_prepare.py. See recomplauncher.json.
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -f "${ROOT}/toolchain/env.sh" ]]; then
  # shellcheck disable=SC1091
  source "${ROOT}/toolchain/env.sh" >/dev/null 2>&1 || true
fi
PY="${RETCOMM_PYTHON:-}"
if [[ -z "${PY}" || ! -x "${PY}" ]]; then
  PY="$(command -v python3 || true)"
fi
if [[ -z "${PY}" ]]; then
  echo "Python 3 was not found, and this download has no build tools in its toolchain folder."
  echo "Download the release again and set it up once more."
  exit 1
fi
exec "${PY}" "${ROOT}/scripts/launcher_prepare.py" "$@"
