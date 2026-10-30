# Menu do RetroArch

Menu externo em C++/Qt 6 para o [RetroArch](https://www.retroarch.com/), feito para usar com teclado ou
controle, com o jogo aberto. Funciona com o RetroArch do **flatpak** (`org.libretro.RetroArch`, o padrão)
ou com o **do sistema** (comando `retroarch`).

O menu conversa com o RetroArch pelos comandos de rede (UDP 55355) e pelos arquivos de configuração dele.

## Páginas

- **Jogo**: voltar ao jogo, reiniciar, tela cheia, captura de tela, menu do RetroArch, som, velocidade
  (acelerar, câmera lenta, pausa), troca de disco e outros. Cada botão mostra a tecla do RetroArch
  para a mesma ação.
- **Carregar jogo**: recentes do RetroArch ou a pasta de jogos. O núcleo é escolhido pela extensão
  (também dentro de `.zip`) e lembrado por pasta.
- **Saves**: slots com miniatura e data; salvar, carregar e apagar.
- **Filtros**: shaders (`.glslp`/`.slangp`) e filtros de vídeo (`.filt`), com favoritos.
- **Controles**, em duas abas:
  - *Configuração atual*: teclas e botões dos jogadores 1 e 2 e os atalhos; perfis do controle e do
    teclado com nome (salvar, restaurar, excluir); controle de 6 botões do Mega Drive.
  - *Esquemas dos consoles*: o desenho do controle de cada console (Mega Drive, SNES, Nintendo 64,
    PlayStation, Saturn, Dreamcast, GBA, Game Boy, DS, PSP, 3DS, Atari 2600 e Supermodel) com a tecla
    e o botão do controle de cada botão. O botão acende quando é apertado, no teclado ou no controle.
- **Núcleos**: instalar, atualizar e remover núcleos do buildbot do libretro.
- **Opções**: pasta de jogos, RetroArch do flatpak ou do sistema, pasta de configurações e atalho global
  (Plasma) para abrir e fechar o menu.

As preferências do menu ficam em `~/.config/retroarch-menu/`.

## Compilar

Dependências (Debian/Ubuntu): `cmake`, `g++`, `qt6-base-dev`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/retroarch-menu
```

## Pacote Debian

```sh
packaging/build-deb.sh                 # gera dist/retroarch-menu_<versão>-1_<arquitetura>.deb
sudo apt install ./dist/retroarch-menu_<versão>-1_amd64.deb
```

O pacote também está nas [Releases](../../releases).

## ROMs de teste de controle

Em `ferramentas/` há scripts em Python que geram, do zero, ROMs que mostram o controle na tela e acendem
cada botão apertado (e os bits lidos do hardware):

| Script | Console | Núcleo testado |
|---|---|---|
| `teste-controle-snes.py` | Super Nintendo | bsnes |
| `teste-controle-n64.py` | Nintendo 64 | Mupen64Plus-Next |
| `teste-controle-gba.py` | Game Boy Advance | mGBA |
| `teste-controle-sgb.py` | Game Boy / Super Game Boy | mGBA |
| `teste-controle-ps1.py` | PlayStation (PS-X EXE) | PCSX ReARMed |
| `teste-controle-nds.py` | Nintendo DS | melonDS DS |
| `teste-controle-psp.py` | PSP (ELF) | PPSSPP |
| `teste-controle-dc.py` | Dreamcast (ELF) | Flycast |
| `teste-controle-saturn.py` | Saturn (ISO) | Yabause (sem BIOS) |

```sh
python3 ferramentas/teste-controle-snes.py "Teste de Controle SNES.sfc"
```

Precisam do Python 3 com Pillow, do `clang` (para MIPS e ARM) e da fonte de console do Linux
(`/usr/share/consolefonts/Lat15-VGA8.psf.gz`, do pacote `kbd`). SH-2/SH-4 e 65816/SM83 são montados
pelos próprios scripts (`sh.py` e os montadores internos). As ROMs não levam código da Nintendo,
da Sony ou da Sega; a do Game Boy tem só os 4 primeiros bytes do logotipo no cabeçalho, que o mGBA
exige para reconhecer a ROM.

## Licença

[GPL-3.0-or-later](LICENSE).
