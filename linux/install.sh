#!/usr/bin/env bash
# Installs Exile Ledger for the current user. Needs no root.
#   ./install.sh                  asks before adding a desktop icon
#   ./install.sh --desktop=yes    (or =no) answers in advance
#   ./install.sh --uninstall      removes it, but keeps your saved ledger
set -euo pipefail
from="$(dirname "$(dirname "$(realpath "${BASH_SOURCE[0]}")")")"
to="$HOME/.local/lib/exile-ledger"
bin="$HOME/.local/bin/exile-ledger"
menu="${XDG_DATA_HOME:-$HOME/.local/share}/applications/exile-ledger.desktop"
saved="${XDG_DATA_HOME:-$HOME/.local/share}/exile-ledger"
desk="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
desktop=ask

[[ $EUID -ne 0 ]] || { echo "Run this as yourself, not as root." >&2; exit 1; }
for a in "$@"; do
  case "$a" in
    --desktop=yes | --desktop=no) desktop="${a#*=}" ;;
    --uninstall)
      rm -f "$menu"
      [[ -L "$bin" && "$(readlink "$bin")" == "$to/exile-ledger" ]] && rm -f "$bin"
      [[ "$desk" != "$HOME" ]] && rm -f "$desk/exile-ledger.desktop"
      [[ -f "$to/exile-ledger" ]] && rm -rf "$to"
      echo "Exile Ledger has been removed. Your saved ledger is still in $saved"
      exit 0 ;;
    *) echo "Usage: ./install.sh [--desktop=yes|no] [--uninstall]" >&2; exit 2 ;;
  esac
done

if [[ ! -x "$from/runtime/deno" ]] && ! command -v deno >/dev/null; then
  echo "Deno is missing. Use the Linux download from the Releases page, which includes it, or see https://deno.com" >&2
  exit 1
fi
if ! /usr/bin/python3 -I -c 'import Xlib' 2>/dev/null; then
  echo "One thing is missing: the Xlib package for Python. Install it, then run this again:" >&2
  if command -v rpm-ostree >/dev/null; then echo "  rpm-ostree install python3-xlib    (then restart)" >&2
  elif command -v dnf >/dev/null; then echo "  sudo dnf install python3-xlib" >&2
  elif command -v apt >/dev/null; then echo "  sudo apt install python3-xlib" >&2
  elif command -v pacman >/dev/null; then echo "  sudo pacman -S python-xlib" >&2
  elif command -v zypper >/dev/null; then echo "  sudo zypper install python3-python-xlib" >&2
  else echo "  python3-xlib or python-xlib" >&2; fi
  exit 1
fi

if [[ "$from" != "$to" ]]; then
  if [[ -e "$to" && ! -f "$to/exile-ledger" ]]; then
    echo "$to already exists and isn't Exile Ledger." >&2; exit 1
  fi
  rm -rf "$to"
  mkdir -p "$to"
  for f in exile-ledger LICENSE README.md THIRD_PARTY.md data helper linux runtime src web; do
    [[ -e "$from/$f" ]] && cp -R "$from/$f" "$to/"
  done
fi
mkdir -p "$(dirname "$bin")" "$(dirname "$menu")"
if [[ -e "$bin" && ! -L "$bin" ]]; then
  echo "$bin already exists, so the exile-ledger command wasn't added." >&2
else
  ln -sfn "$to/exile-ledger" "$bin"
fi

# Desktop files need these characters escaped inside quotes.
exec_path="$(sed 's/[\\"`$]/\\\\&/g; s/%/%%/g' <<<"$to/exile-ledger")"
cat >"$menu" <<END
[Desktop Entry]
Type=Application
Name=Exile Ledger
Comment=Path of Exile 2 price ledger
Exec="$exec_path"
Icon=$to/web/art/icon.png
Terminal=true
Categories=Game;
END
echo "Installed. Exile Ledger is in your app menu."

if [[ "$desktop" == ask ]]; then
  desktop=no
  if [[ -t 0 ]]; then
    read -rp "Put an icon on your desktop? [Y/n] " answer
    [[ "$answer" =~ ^[[:space:]]*[nN] ]] || desktop=yes
  fi
fi
if [[ "$desktop" == yes && -d "$desk" ]]; then
  install -m 755 "$menu" "$desk/exile-ledger.desktop"
  # GNOME asks before running desktop files it hasn't been told to trust.
  gio set "$desk/exile-ledger.desktop" metadata::trusted true 2>/dev/null || true
  echo "Added to your desktop."
fi
echo "You can also start it with: exile-ledger"
