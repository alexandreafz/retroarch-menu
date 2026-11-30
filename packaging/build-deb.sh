#!/usr/bin/env bash
#
# build-deb.sh - gera o pacote Debian do Menu do RetroArch
#
# Uso:  packaging/build-deb.sh            -> dist/retroarch-menu_<versão>-<revisão>_<arq>.deb
#       REVISION=2 packaging/build-deb.sh
#
# Instalar:    sudo apt install ./dist/retroarch-menu_<versão>-<revisão>_<arq>.deb
# Desinstalar: sudo apt remove retroarch-menu

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${ROOT}/build-deb"
STAGE="${BUILD}/stage"
DIST="${ROOT}/dist"
PKG="retroarch-menu"
VERSION="$(sed -n 's/^project(retroarch-menu VERSION \([^ ]*\) .*/\1/p' "${ROOT}/CMakeLists.txt")"
REVISION="${REVISION:-1}"
ARCH="$(dpkg --print-architecture)"
DEBVERSION="${VERSION}-${REVISION}"
DEBFILE="${DIST}/${PKG}_${DEBVERSION}_${ARCH}.deb"

echo "-- Compilando ${PKG} ${DEBVERSION} (${ARCH})"
cmake -S "${ROOT}" -B "${BUILD}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr > /dev/null
cmake --build "${BUILD}" -j "$(nproc)"

echo "-- Montando"
rm -rf "${STAGE}"
DESTDIR="${STAGE}" cmake --install "${BUILD}" > /dev/null
strip --strip-unneeded "${STAGE}/usr/bin/${PKG}"

DOC="${STAGE}/usr/share/doc/${PKG}"
mkdir -p "${DOC}"
cp "${ROOT}/README.md" "${DOC}/"
cat > "${DOC}/copyright" << EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: retroarch-menu

Files: *
Copyright: $(date +%Y) Alexandre Ferreira <alexandreafz@users.noreply.github.com>
License: MIT


License: MIT
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 .
 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.
 .
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
EOF
gzip -9n -c > "${DOC}/changelog.gz" << EOF
${PKG} (${DEBVERSION}) unstable; urgency=low

  * Pacote gerado por packaging/build-deb.sh.

 -- alexandreafz <113800917+alexandreafz@users.noreply.github.com>  $(date -R)
EOF

# dependências das bibliotecas compartilhadas
SHLIBDIR="$(mktemp -d)"
mkdir -p "${SHLIBDIR}/debian"
printf "Source: %s\n\nPackage: %s\nArchitecture: any\n" "${PKG}" "${PKG}" > "${SHLIBDIR}/debian/control"
DEPENDS="$(cd "${SHLIBDIR}" && dpkg-shlibdeps -O "${STAGE}/usr/bin/${PKG}" 2>/dev/null | \
             sed -n 's/^shlibs:Depends=//p')"
rm -rf "${SHLIBDIR}"
[[ -n "${DEPENDS}" ]] || { echo "erro: dpkg-shlibdeps não achou as dependências"; exit 1; }

INSTALLED_SIZE="$(du -sk --exclude=DEBIAN "${STAGE}" | cut -f1)"
mkdir -p "${STAGE}/DEBIAN"
cat > "${STAGE}/DEBIAN/control" << EOF
Package: ${PKG}
Version: ${DEBVERSION}
Architecture: ${ARCH}
Maintainer: alexandreafz <113800917+alexandreafz@users.noreply.github.com>
Section: games
Priority: optional
Installed-Size: ${INSTALLED_SIZE}
Depends: ${DEPENDS}, flatpak, unzip
Recommends: qt6-wayland
Suggests: kglobalacceld
Description: external Qt6 menu for RetroArch / menu externo em Qt6 para o RetroArch
 Simple window to load games (recent ones or from the games folder), save and
 load slots with thumbnails, pick shaders and video filters, set up keyboard,
 controller and hotkeys, install cores and play over netplay, for the RetroArch
 flatpak (org.libretro.RetroArch) or the system RetroArch. Talks to RetroArch
 through its network commands (UDP 55355). Interface in English or Brazilian
 Portuguese.
EOF

mkdir -p "${DIST}"
dpkg-deb --root-owner-group --build "${STAGE}" "${DEBFILE}" > /dev/null
echo ">> pronto: ${DEBFILE}"
