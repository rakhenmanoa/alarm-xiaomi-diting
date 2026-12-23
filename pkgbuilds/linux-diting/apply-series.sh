#!/bin/bash
# Applique la série diting (royka1/diting-ubuntu puis les patches locaux 09xx)
# sur les sources d'un noyau. Aucun « fuzz » : un patch dont le contexte a
# changé arrête tout, au lieu de s'appliquer au mauvais endroit.
#
#   apply-series.sh <sources du noyau> <dossier des patches diting-ubuntu>
#
# ports/<X.Y>/<nom du patch>  remplace le patch du même nom
# ports/<X.Y>/skip            patches à ne pas appliquer (un nom par ligne)
# ports/<X.Y>/fixups.patch    corrections de compilation, appliquées à la fin
# Une version sans dossier reprend le portage le plus récent.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$1" && pwd)"
upstream="$(cd "$2" && pwd)"

series="$(awk '$1=="VERSION"{v=$3} $1=="PATCHLEVEL"{print v "." $3; exit}' "$src/Makefile")"
ports="$here/ports/$series"
if [ ! -d "$ports" ]; then
  ports="$(printf '%s\n' "$here"/ports/*/ | sort -V | tail -n1)"
  ports="${ports%/}"
  echo "pas de portage pour $series : essai avec celui de ${ports##*/}"
fi

apply() {
  patch -d "$src" -Np1 -F0 --no-backup-if-mismatch -s < "$1" ||
    { echo "ÉCHEC : ${1#"$here"/} ne s'applique pas sur Linux $series" >&2; exit 1; }
}

for p in "$upstream"/*.patch "$here"/09*.patch; do
  name="${p##*/}"
  if grep -qxF "$name" "$ports/skip" 2>/dev/null; then
    echo "ignoré : $name"
  elif [ -f "$ports/$name" ]; then
    echo "porté  : $name"
    apply "$ports/$name"
  else
    echo "patch  : $name"
    apply "$p"
  fi
done
if [ -f "$ports/fixups.patch" ]; then
  echo "corrections ${ports##*/}"
  apply "$ports/fixups.patch"
fi
