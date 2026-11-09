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
- **Saves**: slots com miniatura e data; salvar, carregar e apagar (também o save automático, ou todos de uma vez).
- **Filtros**: shaders (`.glslp`/`.slangp`) e filtros de vídeo (`.filt`), com favoritos.
- **Controles**, em três abas:
  - *Configuração atual*: teclas e botões dos jogadores 1 e 2 e os atalhos; perfis do controle e do
    teclado com nome (botões “Controle…” e “Teclado…”: salvar, substituir, restaurar, renomear, excluir); controle de 6 botões do Mega Drive.
  - *Esquemas dos consoles*: o desenho do controle de cada console (Mega Drive, SNES, Nintendo 64,
    PlayStation, Saturn, Dreamcast, GBA, Game Boy, DS, PSP, 3DS, Atari 2600 e Supermodel, além do
    controle 8BitDo M30) com a tecla
    e o botão do controle de cada botão. O botão acende quando é apertado, no teclado ou no controle,
    e clicar nele permite trocar o botão do controle ou a tecla dessa ação.
  - *Pistola (Saturn)*: liga, jogo a jogo, a pistola **Virtua Gun** ou **Stunner** do núcleo Beetle Saturn
    com o mouse como pistola do jogador 1 (Virtua Cop, Die Hard Arcade, House of the Dead…). Configura os
    botões da pistola (gatilho, recarregar e Start) no mouse, no teclado e no controle, e a mira na tela.
    O tipo de dispositivo fica no remapeamento do jogo (`config/remaps/Beetle Saturn/<jogo>.rmp`); os
    outros jogos de Saturn continuam com o controle. No Wayland, o RetroArch 1.22 ignora os botões
    configurados da pistola (esquerdo atira, meio recarrega e direito é o Start, fixos); por isso o menu
    abre os jogos com pistola pelo X11 (XWayland: `flatpak run --nosocket=wayland`).
- **Núcleos**: instalar, atualizar e remover núcleos do buildbot do libretro.
- **Netplay**: jogar pela internet ou pela rede local. Começa **desligado**: um botão no alto liga e desliga a
  página (desligada, o menu não busca salas, não hospeda, não entra em partidas e não procura na rede). Ajustes de apelido, porta, senhas, número de jogadores,
  anúncio na lista pública, servidor de retransmissão (relay: São Paulo, Nova York, Madri, Cingapura ou outro)
  e UPnP. Três abas: *Salas públicas* (lista de `lobby.libretro.com`, com busca; ao entrar, o menu acha o
  mesmo jogo nos recentes ou na pasta de jogos e o núcleo certo), *Hospedar (internet)* (o jogo aberto, sem
  fechá-lo, ou abrir um jogo já hospedando) e *Rede local* (hospedar só para a rede, sem anúncio público nem
  relay; achar sozinho as partidas da rede, como o RetroArch, ou entrar por endereço). Para receber jogadores, a porta (55435 por padrão, TCP e UDP) tem de estar liberada no
  firewall de quem hospeda, ou use o relay.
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

## Perfis prontos de teclado e de controle

A pasta [`perfis/`](perfis) traz perfis para usar na página **Controles** do menu. O pacote Debian
também os instala em `/usr/share/retroarch-menu/perfis/`.

| Pasta | Conteúdo | Onde colocar |
|---|---|---|
| `perfis/teclado/` | um perfil de teclado por console: Mega Drive (1, 2 e 3), Nintendo 64 (1 e 2), PlayStation, Saturn, Dreamcast, PSP, 3DS, Atari 2600, Supermodel e um geral (“Meu teclado”) | `~/.config/retroarch-menu/teclado/` |
| `perfis/controle/` | perfil do controle **8BitDo Ultimate wireless** (Bluetooth) | `~/.config/retroarch-menu/controle/` |

Para copiar (do pacote instalado; do código-fonte, troque `/usr/share/retroarch-menu/perfis` por `perfis`):

```sh
mkdir -p ~/.config/retroarch-menu/teclado ~/.config/retroarch-menu/controle
cp -n /usr/share/retroarch-menu/perfis/teclado/*.cfg  ~/.config/retroarch-menu/teclado/
cp -n /usr/share/retroarch-menu/perfis/controle/*.cfg ~/.config/retroarch-menu/controle/
```

(`-n` não substitui perfis seus com o mesmo nome.)

Depois, no menu, página **Controles**:

- **Teclado**: “Restaurar perfil do teclado…” e escolha o console. O perfil troca todas as teclas
  (jogadores 1 e 2 e atalhos) e vale na próxima vez que o jogo abrir. A aba *Esquemas dos consoles*
  mostra no desenho do controle qual tecla faz cada botão.
- **Controle**: ligue o controle e use “Restaurar perfil do controle…”. O perfil só serve para o mesmo
  modelo de controle (o RetroArch o reconhece pelo fabricante e pelo produto); vale na próxima vez que o
  RetroArch abrir ou quando o controle for religado.

Os perfis de teclado usam o teclado numérico para os botões e foram feitos num teclado ABNT2
(no PlayStation, 3DS e Supermodel o analógico direito fica em P, L, Ç e ~). Alguns deixam atalhos do
RetroArch sem tecla para não haver conflito, por exemplo a pausa (P) e o acelerar (L) no PlayStation.

No PlayStation, os dois analógicos só funcionam com o controle do tipo **DualShock** no núcleo
PCSX ReARMed. Para isso, crie `config/remaps/PCSX-ReARMed/PCSX-ReARMed.rmp` na pasta de configurações do
RetroArch com:

```
input_libretro_device_p1 = "517"
input_libretro_device_p2 = "517"
```

O modo analógico liga sozinho nos jogos que o usam, ou com L1 + R1 + Select.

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

Para o **Mega Drive** não há script aqui: use o *6 Button Controller Demo*, homebrew que testa o controle
de 3 e de 6 botões, disponível em <https://www.romhacking.net/homebrew/126/>.

Precisam do Python 3 com Pillow, do `clang` (para MIPS e ARM) e da fonte de console do Linux
(`/usr/share/consolefonts/Lat15-VGA8.psf.gz`, do pacote `kbd`). SH-2/SH-4 e 65816/SM83 são montados
pelos próprios scripts (`sh.py` e os montadores internos). As ROMs não levam código da Nintendo,
da Sony ou da Sega; a do Game Boy tem só os 4 primeiros bytes do logotipo no cabeçalho, que o mGBA
exige para reconhecer a ROM.

## Licença

[GPL-3.0-or-later](LICENSE).
