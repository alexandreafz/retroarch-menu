# RetroArch Menu

**An external menu for RetroArch, written in C++/Qt6.**
**Um menu externo para o RetroArch, feito em C++/Qt6.**

[English](#english) · [Português](#português)

![RetroArch Menu](docs/screenshot.png)

---

## English

RetroArch Menu is a window that sits next to [RetroArch](https://www.retroarch.com/) and is made to be
used with the keyboard or a controller while the game is open. It works with the RetroArch **flatpak**
(`org.libretro.RetroArch`, the default) or with the **system** RetroArch (the `retroarch` command).

The menu talks to RetroArch through its network commands (UDP 55355) and its configuration files.

The interface is in English or Brazilian Portuguese, following the system language
(force one with `RETROARCH_MENU_IDIOMA=en` or `RETROARCH_MENU_IDIOMA=pt`).

### 📥 Download the package (no building needed)

1. Open the [**latest release**][release] and download `retroarch-menu_….deb` under *Assets*.
2. Install it with a double click in your package installer, or in the terminal:
   ```sh
   sudo apt install ./retroarch-menu_*.deb
   ```
3. Open **RetroArch Menu** from the application menu, or run `retroarch-menu`.

Requires Debian 13 (trixie) or newer, or Ubuntu/Kubuntu 25.04 or newer, with Qt 6.
Other distributions: see below.

> [!NOTE]
> RetroArch Menu has **only been tested on Debian 13.8** (KDE Plasma 6). It should work on other
> distributions and versions, but they have not been tested.

### Building from source

**Debian / Ubuntu** — build a `.deb`:

```sh
packaging/build-deb.sh                 # creates dist/retroarch-menu_<version>-1_<arch>.deb
sudo apt install ./dist/retroarch-menu_*.deb
```

**Any distribution** — with CMake (requirements: CMake ≥ 3.16, a C++17 compiler and Qt 6 with
Widgets, Network and DBus; on Debian: `cmake g++ qt6-base-dev`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
sudo cmake --install build
```

### Using

- Open the menu while playing: `retroarch-menu`. A global shortcut (KDE Plasma) to open and close
  it can be set in **Options**, or with `retroarch-menu --shortcut "Meta+Alt+R"`.
- `retroarch-menu --toggle` opens the menu, or closes it if it is already open.
- Esc (or “Back to the game”) closes the menu. The buttons show the RetroArch key for the same action
  (F2 save, F4 load, H reset…), and that key also triggers the button in the menu.

### Pages

- **Game**: back to the game, reset, fullscreen, screenshot, RetroArch's own menu, sound, speed
  (fast-forward, slow motion, pause), disc swapping and more.
- **Load game**: RetroArch's recent games or the games folder. The core is chosen by the file extension
  (also inside `.zip` files) and remembered per folder.
- **Saves**: slots with thumbnail and date; save, load and delete (also the auto save, or all at once).
- **Filters**: shaders (`.glslp`/`.slangp`) and video filters (`.filt`), with favorites.
- **Controls**, in three tabs:
  - *Current settings*: keys and buttons for players 1 and 2 and the hotkeys; named controller and
    keyboard profiles (save, replace, restore, rename, delete); Mega Drive 6-button controller.
  - *Console layouts*: a drawing of each console's controller (Mega Drive, SNES, Nintendo 64,
    PlayStation, Saturn, Dreamcast, GBA, Game Boy, DS, PSP, 3DS, Atari 2600 and Supermodel, plus the
    8BitDo M30) with the key and the controller button of each button. Buttons light up when pressed,
    and clicking one lets you change its key or controller button.
  - *Light gun (Saturn)*: turns on, game by game, the **Virtua Gun** or **Stunner** of the Beetle Saturn
    core with the mouse as player 1's gun (Virtua Cop, Die Hard Arcade, House of the Dead…), with the
    gun buttons and the on-screen crosshair.
- **Cores**: install, update and remove cores from the libretro buildbot.
- **Netplay**: play over the internet or the local network. It starts **off**: a button at the top turns
  the page on and off. Public rooms (`lobby.libretro.com`), hosting (with relay server and UPnP) and
  local network play. To receive players, the port (55435 by default, TCP and UDP) must be open in the
  host's firewall, or use the relay.
- **Options**: games folder, flatpak or system RetroArch, settings folder and global shortcut.

The menu's preferences are kept in `~/.config/retroarch-menu/`.

### 📸 Screenshots

*Taken with Metal Slug open in RetroArch.*

| | |
|---|---|
| **Game** — commands sent to RetroArch | **Load game** — recent games and the core for each one |
| ![Game](docs/screenshots/en/game.png) | ![Load game](docs/screenshots/en/load-game.png) |
| **Saves** — slots with thumbnail and date | **Filters** — shaders with favorites |
| ![Saves](docs/screenshots/en/saves.png) | ![Filters](docs/screenshots/en/filters.png) |
| **Controls** — keyboard and controller for each button | **Console layouts** — Mega Drive 6-button controller |
| ![Controls](docs/screenshots/en/controls.png) | ![Console layouts](docs/screenshots/en/console-layouts.png) |
| **Light gun (Saturn)** — mouse as the gun | **Cores** — install, update and remove |
| ![Light gun](docs/screenshots/en/light-gun-saturn.png) | ![Cores](docs/screenshots/en/cores.png) |

### Ready-made keyboard and controller profiles

The [`perfis/`](perfis) folder has profiles for the **Controls** page; the `.deb` also installs them
in `/usr/share/retroarch-menu/perfis/`.

| Folder | Contents | Where to put it |
|---|---|---|
| `perfis/teclado/` | one keyboard profile per console (Mega Drive, Nintendo 64, PlayStation, Saturn, Dreamcast, PSP, 3DS, Atari 2600, Supermodel) and a general one | `~/.config/retroarch-menu/teclado/` |
| `perfis/controle/` | profile for the **8BitDo Ultimate wireless** controller (Bluetooth) | `~/.config/retroarch-menu/controle/` |

```sh
mkdir -p ~/.config/retroarch-menu/teclado ~/.config/retroarch-menu/controle
cp -n /usr/share/retroarch-menu/perfis/teclado/*.cfg  ~/.config/retroarch-menu/teclado/
cp -n /usr/share/retroarch-menu/perfis/controle/*.cfg ~/.config/retroarch-menu/controle/
```

Then use **Keyboard…** or **Controller…** on the **Controls** page to restore one. The keyboard profiles
use the numeric keypad for the buttons and were made on a Brazilian ABNT2 keyboard.

On PlayStation, both analog sticks only work with the **DualShock** controller type in the
PCSX ReARMed core. To get it, create `config/remaps/PCSX-ReARMed/PCSX-ReARMed.rmp` in RetroArch's
settings folder with:

```
input_libretro_device_p1 = "517"
input_libretro_device_p2 = "517"
```

### Controller test ROMs

[`ferramentas/`](ferramentas) has Python scripts that build, from scratch, ROMs that draw the controller
on screen and light up each button pressed, for SNES, Nintendo 64, GBA, Game Boy / Super Game Boy,
PlayStation, Nintendo DS, PSP, Dreamcast and Saturn:

```sh
python3 ferramentas/teste-controle-snes.py "Teste de Controle SNES.sfc"
```

They need Python 3 with Pillow, `clang` and the Linux console font (`kbd` package). The ROMs contain
no code from Nintendo, Sony or Sega.

### ☕ Support the project

If RetroArch Menu helped you, consider buying me a coffee:

<a href="https://buymeacoffee.com/alexandreafz"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy me a coffee" height="60" width="217"></a>

### Author and license

Made by **Alexandre Ferreira** — <https://github.com/alexandreafz/alexandreafz>.
Project page: <https://github.com/alexandreafz/retroarch-menu>.
Released under the [MIT License](LICENSE).

*RetroArch Menu is an independent project, not affiliated with or endorsed by libretro or RetroArch.
All product names mentioned belong to their owners.*

---

## Português

![Menu do RetroArch](docs/captura.png)

O Menu do RetroArch é uma janela que fica ao lado do [RetroArch](https://www.retroarch.com/), feita para
usar com teclado ou controle, com o jogo aberto. Funciona com o RetroArch do **flatpak**
(`org.libretro.RetroArch`, o padrão) ou com o **do sistema** (comando `retroarch`).

O menu conversa com o RetroArch pelos comandos de rede (UDP 55355) e pelos arquivos de configuração dele.

A interface fica em português do Brasil ou em inglês, conforme o idioma do sistema
(para forçar um deles: `RETROARCH_MENU_IDIOMA=pt` ou `RETROARCH_MENU_IDIOMA=en`).

### 📥 Baixar o pacote (sem compilar)

1. Abra a [**versão mais recente**][release] e baixe o `retroarch-menu_….deb` em *Assets*.
2. Instale com dois cliques no instalador de pacotes, ou no terminal:
   ```sh
   sudo apt install ./retroarch-menu_*.deb
   ```
3. Abra o **Menu do RetroArch** pelo menu de aplicativos, ou rode `retroarch-menu`.

Precisa do Debian 13 (trixie) ou mais novo, ou do Ubuntu/Kubuntu 25.04 ou mais novo, com Qt 6.
Outras distribuições: veja abaixo.

> [!NOTE]
> O Menu do RetroArch **só foi testado no Debian 13.8** (KDE Plasma 6). Deve funcionar em outras
> distribuições e versões, mas elas não foram testadas.

### Compilar a partir do código

**Debian / Ubuntu** — gerar o `.deb`:

```sh
packaging/build-deb.sh                 # gera dist/retroarch-menu_<versão>-1_<arquitetura>.deb
sudo apt install ./dist/retroarch-menu_*.deb
```

**Qualquer distribuição** — com o CMake (precisa do CMake ≥ 3.16, de um compilador C++17 e do Qt 6
com Widgets, Network e DBus; no Debian: `cmake g++ qt6-base-dev`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
sudo cmake --install build
```

### Uso

- Abra o menu durante o jogo: `retroarch-menu`. Um atalho global (KDE Plasma) para abrir e fechar o
  menu pode ser definido em **Opções**, ou com `retroarch-menu --atalho "Meta+Alt+R"`.
- `retroarch-menu --alternar` abre o menu, ou fecha se ele já estiver aberto.
- Esc (ou “Voltar ao jogo”) fecha o menu. Os botões mostram a tecla do RetroArch para a mesma ação
  (F2 salvar, F4 carregar, H reiniciar…), e essa tecla também aciona o botão no menu.

### Páginas

- **Jogo**: voltar ao jogo, reiniciar, tela cheia, captura de tela, gravar vídeo, menu do RetroArch, som, velocidade
  (acelerar, câmera lenta, pausa), troca de disco e outros.
- **Carregar jogo**: recentes do RetroArch ou a pasta de jogos. O núcleo é escolhido pela extensão
  (também dentro de `.zip`) e lembrado por pasta.
- **Saves**: slots com miniatura e data; salvar, carregar e apagar (também o save automático, ou todos de uma vez).
- **Filtros**: shaders (`.glslp`/`.slangp`) e filtros de vídeo (`.filt`), com favoritos.
- **Controles**, em três abas:
  - *Configuração atual*: teclas e botões dos jogadores 1 e 2 e os atalhos; perfis do controle e do
    teclado com nome (salvar, substituir, restaurar, renomear, excluir); controle de 6 botões do Mega Drive.
  - *Esquemas dos consoles*: o desenho do controle de cada console (Mega Drive, SNES, Nintendo 64,
    PlayStation, Saturn, Dreamcast, GBA, Game Boy, DS, PSP, 3DS, Atari 2600 e Supermodel, além do
    8BitDo M30) com a tecla e o botão do controle de cada botão. O botão acende quando é apertado, e
    clicar nele permite trocar a tecla ou o botão do controle.
  - *Pistola (Saturn)*: liga, jogo a jogo, a pistola **Virtua Gun** ou **Stunner** do núcleo Beetle Saturn
    com o mouse como pistola do jogador 1 (Virtua Cop, Die Hard Arcade, House of the Dead…), com os
    botões da pistola e a mira na tela.
- **Núcleos**: instalar, atualizar e remover núcleos do buildbot do libretro.
- **Netplay**: jogar pela internet ou pela rede local. Começa **desligado**: um botão no alto liga e
  desliga a página. Salas públicas (`lobby.libretro.com`), hospedar (com servidor de retransmissão e UPnP)
  e rede local. Para receber jogadores, a porta (55435 por padrão, TCP e UDP) tem de estar liberada no
  firewall de quem hospeda, ou use o relay.
- **Opções**: pasta de jogos, RetroArch do flatpak ou do sistema, pasta de configurações e atalho global.

As preferências do menu ficam em `~/.config/retroarch-menu/`.

### 📸 Capturas de tela

*Feitas com o Metal Slug aberto no RetroArch.*

| | |
|---|---|
| **Jogo** — comandos enviados ao RetroArch | **Carregar jogo** — jogos recentes e o núcleo de cada um |
| ![Jogo](docs/screenshots/pt/jogo.png) | ![Carregar jogo](docs/screenshots/pt/carregar-jogo.png) |
| **Saves** — slots com miniatura e data | **Filtros** — shaders com favoritos |
| ![Saves](docs/screenshots/pt/saves.png) | ![Filtros](docs/screenshots/pt/filtros.png) |
| **Controles** — teclado e controle de cada botão | **Esquemas dos consoles** — controle de 6 botões do Mega Drive |
| ![Controles](docs/screenshots/pt/controles.png) | ![Esquemas dos consoles](docs/screenshots/pt/esquemas-dos-consoles.png) |
| **Pistola (Saturn)** — o mouse como pistola | **Núcleos** — instalar, atualizar e remover |
| ![Pistola](docs/screenshots/pt/pistola-saturn.png) | ![Núcleos](docs/screenshots/pt/nucleos.png) |

### Perfis prontos de teclado e de controle

A pasta [`perfis/`](perfis) traz perfis para a página **Controles**; o `.deb` também os instala em
`/usr/share/retroarch-menu/perfis/`.

| Pasta | Conteúdo | Onde colocar |
|---|---|---|
| `perfis/teclado/` | um perfil de teclado por console (Mega Drive, Nintendo 64, PlayStation, Saturn, Dreamcast, PSP, 3DS, Atari 2600, Supermodel) e um geral (“Meu teclado”) | `~/.config/retroarch-menu/teclado/` |
| `perfis/controle/` | perfil do controle **8BitDo Ultimate wireless** (Bluetooth) | `~/.config/retroarch-menu/controle/` |

```sh
mkdir -p ~/.config/retroarch-menu/teclado ~/.config/retroarch-menu/controle
cp -n /usr/share/retroarch-menu/perfis/teclado/*.cfg  ~/.config/retroarch-menu/teclado/
cp -n /usr/share/retroarch-menu/perfis/controle/*.cfg ~/.config/retroarch-menu/controle/
```

Depois, na página **Controles**, use **Teclado…** ou **Controle…** para restaurar um deles. Os perfis
de teclado usam o teclado numérico para os botões e foram feitos num teclado ABNT2.

No PlayStation, os dois analógicos só funcionam com o controle do tipo **DualShock** no núcleo
PCSX ReARMed. Para isso, crie `config/remaps/PCSX-ReARMed/PCSX-ReARMed.rmp` na pasta de configurações
do RetroArch com:

```
input_libretro_device_p1 = "517"
input_libretro_device_p2 = "517"
```

### ROMs de teste de controle

Em [`ferramentas/`](ferramentas) há scripts em Python que geram, do zero, ROMs que mostram o controle na
tela e acendem cada botão apertado, para SNES, Nintendo 64, GBA, Game Boy / Super Game Boy,
PlayStation, Nintendo DS, PSP, Dreamcast e Saturn:

```sh
python3 ferramentas/teste-controle-snes.py "Teste de Controle SNES.sfc"
```

Precisam do Python 3 com Pillow, do `clang` e da fonte de console do Linux (pacote `kbd`). As ROMs não
levam código da Nintendo, da Sony ou da Sega. Para o **Mega Drive**, use o *6 Button Controller Demo*
(<https://www.romhacking.net/homebrew/126/>).

### ☕ Apoie o projeto

Se o Menu do RetroArch te ajudou, considere me pagar um café:

<a href="https://buymeacoffee.com/alexandreafz"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Me pague um café" height="60" width="217"></a>

### Autor e licença

Feito por **Alexandre Ferreira** — <https://github.com/alexandreafz/alexandreafz>.
Página do projeto: <https://github.com/alexandreafz/retroarch-menu>.
Distribuído sob a [Licença MIT](LICENSE).

*O Menu do RetroArch é um projeto independente, sem ligação com o libretro ou o RetroArch nem
endosso deles. Os nomes de produtos citados pertencem aos seus donos.*

[release]: https://github.com/alexandreafz/retroarch-menu/releases/latest
