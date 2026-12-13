# How launchers pick this project's downloads

A release can be correct and still be unreachable: if a launcher's catalog looks
for `*-Linux-x64.zip` while CI ships `*-Linux-x64.tar.xz`, the catalog shows the
new version but Linux players never get it. Windows keeps working because its
own selector still matches. This file records what each launcher matches, where
that rule is kept, and how to check it.

## Naming scheme (owned by this repo)

```
Yoshis-Safari-Recomp-v<version>-<OS>-<arch>.<ext>
```

| Lane | Platform | OS word | Archive | Status |
| --- | --- | --- | --- | --- |
| stable | windows-x64 | `Windows` | `.zip` | shipped |
| stable | linux-x64 | `Linux` | `.tar.xz` | shipped |
| stable | macos-arm64, macos-x64 | `macOS` | `.zip` | planned, not available |

`scripts/package_release.sh` writes these names; the Linux tarball holds the same
folder as the zip, with Unix modes kept. This project publishes only stable
releases (no pre-release or early-access lane).

## Release path

1. **Release** workflow (`.github/workflows/release.yml`, started by hand):
   `build` packs one download per platform, then `verify` checks every file the
   builds produced with `scripts/check_release_artifacts.py`, then `release` checks
   the same files again after the transfer, tags `v<version>`, and publishes them
   with `SHA256SUMS`.
2. **Upstream discovery.** Each launcher's site notices the new GitHub release.
   That doesn't mean players get it yet.
3. **Approval.** Each catalog lets the release out on its own:
   RecompLauncher sets the entry's `tag` (and `files` with their SHA-256);
   Quiver sets `entry.verified` (stable) or `entry.verifiedPrerelease`.
4. **Install.** The launcher picks the file for the player's system from the
   approved release, by the rules below.

## RecompLauncher

- Catalog: `https://recomplauncher.com/pc-catalog.json`, entry `id` =
  `yoshissafarirecomp`. Kept by RecompLauncher's maintainers; editing
  `recomplauncher.json` here does **not** change it. The catalog keeps its own
  copy of that file under `launcher`.
- Selector: `assets.<system>`, a glob (`*` any run, `?` one character, case
  ignored; dots, dashes and underscores count alike when nothing matches
  exactly). Source: `src-tauri/src/assets.rs` in elripalda/RecompLauncher
  (`wild`, `matching`, `pick`).
- **A pattern that matches no file in a release means that release has no build
  for that system**: the launcher does not guess, and falls back to an older
  release. A stale pattern is silent.
- The release comes from `tag`, or `linux_tag` / `macos_tag` when those are set.

## Quiver

- Catalog: `https://api.quiverlauncher.com/api/v1/apps/yoshi-s-safari-yoshissafarirecomp`.
  Kept by Quiver's maintainers.
- Selector: Quiver's site labels each release file with an OS and
  architecture. The only per-app selector is `entry.launcher.releaseAssetFilter`, one
  case-insensitive substring for all systems (unset for this project). Source:
  `apps/launcher/src/assets.ts` (`bestAssets`) in tgeorgiadis/quiver.
- If nothing is labelled Linux, Quiver on Linux falls back to the **Windows
  build under Wine** rather than failing.

## Checking the live catalogs

```
python3 scripts/check_release_artifacts.py --dist dist --version <version> --live
python3 scripts/check_release_artifacts.py --version <version> --live-only   # no downloads needed
```

The output has two results: `LOCAL CHECK` for the downloads and
`release/launcher_selectors.json`, and `LIVE CATALOG` for the catalogs. A live
mismatch exits with code 3 and is a warning in CI. Fix it in the catalog, then
update `release/launcher_selectors.json` to match. Never rename a download to
fit a stale selector.

For an external fix, give the maintainers the catalog, the entry, the field, the
old value and the new value. For example, for RecompLauncher: entry
`yoshissafarirecomp`, field `assets.linux`, old `Yoshis-Safari-Recomp-*-Linux-x64.zip`,
new `Yoshis-Safari-Recomp-*-Linux-x64.tar.xz`.

## State at 2026-12-13

| Launcher | Platform | Approved tag | Archive | Selector | Match |
| --- | --- | --- | --- | --- | --- |
| RecompLauncher | windows-x64 | v1.0.0 (stable) | `Yoshis-Safari-Recomp-v1.0.0-Windows-x64.zip` | `assets.windows` = `Yoshis-Safari-Recomp-*-Windows-x64.zip` | yes |
| RecompLauncher | linux-x64 | v1.0.0 (stable; no `linux_tag`) | `Yoshis-Safari-Recomp-v1.0.0-Linux-x64.tar.xz` | `assets.linux` = `Yoshis-Safari-Recomp-*-Linux-x64.tar.xz` | yes |
| Quiver | windows-x64 | v1.0.0 (verified, stable, pinned) | `Yoshis-Safari-Recomp-v1.0.0-Windows-x64.zip` | labelled windows/x64, no filter | yes |
| Quiver | linux-x64 | v1.0.0 (verified, stable, pinned) | `Yoshis-Safari-Recomp-v1.0.0-Linux-x64.tar.xz` | labelled linux/x64, no filter | yes |

Checksums in both catalogs match the release's `SHA256SUMS`. These rows are
from catalog data and the launchers' source. Neither launcher was run to
install the game.
