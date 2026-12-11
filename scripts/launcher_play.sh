#!/usr/bin/env bash
# What RecompLauncher's Play starts on Linux: the game built by the setup step,
# without its own launcher window. See recomplauncher.json.
set -eo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GAME="${ROOT}/build/YoshisSafariSNESRecomp"
if [[ ! -x "${GAME}" ]]; then
  echo "The game has not been built yet. Set it up again from the game's page."
  exit 1
fi
export SNESRECOMP_NO_LAUNCHER=1
exec "${GAME}" "$@"
