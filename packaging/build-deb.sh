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
Copyright: $(date +%Y) alexandreafz <113800917+alexandreafz@users.noreply.github.com>
License: GPL-3+
 On Debian systems, the full text of the GNU General Public License version 3
 can be found in /usr/share/common-licenses/GPL-3.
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
Description: menu em Qt6 para o RetroArch do flatpak
 Janela simples para carregar jogos (recentes ou da pasta de jogos), salvar
 e carregar em slots com miniatura, escolher shaders e filtros de vídeo e
 configurar teclado, controle e atalhos do RetroArch (org.libretro.RetroArch).
 Conversa com o RetroArch pelos comandos de rede (UDP 55355).
EOF

mkdir -p "${DIST}"
dpkg-deb --root-owner-group --build "${STAGE}" "${DEBFILE}" > /dev/null
echo ">> pronto: ${DEBFILE}"
