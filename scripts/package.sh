#!/usr/bin/env bash
# Builds the downloads into dist/. Needs curl, unzip, zip and tar.
# Each one includes the official Deno program, checked against a known hash.
set -euo pipefail
cd "$(dirname "$0")/.."
DENO=2.9.9
LINUX_SHA=96d071a7efe3104f3aab665ea4cfd7be8268a9b0e1ecdb4648b0108da91dd909
WINDOWS_SHA=efdeb5d780faba02b4af2dddaaae6b360c188f97f0e43774df56e0240b7aeade
version="$(sed -n 's/^export const VERSION = "\(.*\)";/\1/p' src/util.ts)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
rm -rf dist
mkdir dist

fetch() { # target, hash
  curl -fsSL -o "$work/deno.zip" "https://github.com/denoland/deno/releases/download/v$DENO/deno-$1.zip"
  echo "$2  $work/deno.zip" | sha256sum -c --quiet
}

fetch x86_64-unknown-linux-gnu "$LINUX_SHA"
app="$work/exile-ledger/app"
mkdir -p "$app/runtime"
cp -R exile-ledger LICENSE README.md THIRD_PARTY.md data helper linux src web "$app/"
unzip -q "$work/deno.zip" -d "$app/runtime"
ln -s app/linux/install.sh "$work/exile-ledger/install.sh"
ln -s app/README.md "$work/exile-ledger/README.md"
tar -C "$work" --owner=0 --group=0 --exclude=__pycache__ -czf "dist/ExileLedger-$version-linux-x64.tar.gz" exile-ledger

fetch x86_64-pc-windows-msvc "$WINDOWS_SHA"
app="$work/Exile Ledger/app"
mkdir -p "$app/runtime"
cp -R LICENSE README.md THIRD_PARTY.md data src web windows "$app/"
unzip -q "$work/deno.zip" -d "$app/runtime"
mv "$app/windows/Install.cmd" "$work/Exile Ledger/"
out="$PWD/dist/ExileLedger-$version-windows-x64.zip"
(cd "$work" && zip -qrX "$out" "Exile Ledger")

(cd dist && sha256sum -- * >SHA256SUMS.txt)
ls -l dist
