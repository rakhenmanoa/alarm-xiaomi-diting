#!/bin/bash
# Construit U-Boot pour le Xiaomi 12T Pro (diting) : uboot/out/boot-uboot.img
#   construire.sh [N]   N=1..4 : image d'essai qui redémarre à l'étape N (out/boot-uboot-essaiN.img)
#   ECRAN=0|1|2     rafraîchissement de la dalle : ABL seul, automatique, image par image
# Ne flashe rien. Outils : aarch64-linux-gnu-gcc, bc, bison, flex, git, openssl,
# gnutls, python, swig, xxd, mkbootimg.
set -euo pipefail
ici="$(cd "$(dirname "$0")" && pwd)"
commit=904d52b8cc8ae5e7983fc2a328a1fde200702c93
src="$ici/src" out="$ici/out"
essai="${1:-0}" nom=boot-uboot.img
[[ $essai =~ ^[0-4]$ ]] || { echo "étape inconnue : $essai" >&2; exit 1; }
[ "$essai" = 0 ] || nom="boot-uboot-essai$essai.img"
export CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}"

if [ "$(git -C "$src" rev-parse HEAD 2>/dev/null)" != "$commit" ] || [ ! -d "$src/.git" ]; then
	rm -rf "$src"; git init -q "$src"
	git -C "$src" fetch -q --depth 1 https://github.com/u-boot/u-boot "$commit"
	git -C "$src" checkout -q FETCH_HEAD
fi
git -C "$src" reset -q --hard "$commit"
git -C "$src" clean -qfd
for p in "$ici"/patches/*.patch; do git -C "$src" apply "$p"; done
cp "$ici/diting.config" "$ici/diting.env" "$src/board/qualcomm/"
printf '%s\n' "CONFIG_DITING_STOP_AT=$essai" "CONFIG_DITING_FBTRACE_REFRESH=${ECRAN:-2}" >> "$src/board/qualcomm/diting.config"

mkdir -p "$out"
make -s -C "$src" O="$out/build" qcom_defconfig qcom-phone.config diting.config >/dev/null
make -s -C "$src" O="$out/build" -j"$(nproc)"
# le binaire ne doit avoir aucun moyen d'ecrire sur le stockage
grep -q '^CONFIG_UFS_READ_ONLY=y' "$out/build/.config" || { echo "UFS_READ_ONLY manque" >&2; exit 1; }
for o in MMC NVME USB_GADGET CMD_USB_MASS_STORAGE EXT4_WRITE FAT_WRITE DFU FASTBOOT CMD_GPT CMD_WRITE SUPPORT_UFS_RPMB ENV_IS_IN_SCSI ENV_IS_IN_UFS; do
	! grep -q "^CONFIG_$o=y" "$out/build/.config" || { echo "CONFIG_$o est active" >&2; exit 1; }
done
# en-tete v4 : le device tree reste celui de vendor_boot, transmis par ABL
mkbootimg --header_version 4 --pagesize 4096 --os_version 12.0.0 --os_patch_level 2025-09 \
	--kernel "$out/build/u-boot-nodtb.bin" -o "$out/$nom"
ls -l "$out/$nom"
