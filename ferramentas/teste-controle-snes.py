#!/usr/bin/env python3
"""
Gera uma ROM de Super Nintendo (LoROM, 32 KB) para testar os controles 1 e 2:
desenho do controle com os botões acendendo e os 16 bits lidos de $4218/$421A.

Não há montador de 65816 aqui; o código é montado por este script (mini-montador abaixo).
Uso: teste-controle-snes.py [saída.sfc]
"""
import gzip
import struct
import sys

# ---------------------------------------------------------------- fonte 8x8 (console do Linux)

def ler_fonte(caminho='/usr/share/consolefonts/Lat15-VGA8.psf.gz'):
    dados = gzip.open(caminho).read()
    assert dados[:2] == b'\x36\x04', 'esperava PSF1'
    modo, altura = dados[2], dados[3]
    n = 512 if modo & 1 else 256
    glifos = [dados[4 + i * altura:4 + (i + 1) * altura] for i in range(n)]
    mapa = {}
    if modo & 2:   # tabela unicode: por glifo, códigos de 16 bits até 0xFFFF
        p = 4 + n * altura
        for g in range(n):
            while True:
                (u,) = struct.unpack_from('<H', dados, p)
                p += 2
                if u == 0xFFFF:
                    break
                if u != 0xFFFE:
                    mapa.setdefault(chr(u), g)
    else:
        mapa = {chr(i): i for i in range(n)}
    return {c: [[(glifos[g][y] >> (7 - x)) & 1 for x in range(8)] for y in range(altura)] for c, g in mapa.items()}


FONTE = ler_fonte()

# ---------------------------------------------------------------- tiles 2bpp

class Tiles:
    def __init__(self):
        self.lista = [tuple([0] * 64)]   # tile 0 = vazio
        self.indice = {self.lista[0]: 0}

    def add(self, px):
        px = tuple(px)
        if px not in self.indice:
            self.indice[px] = len(self.lista)
            self.lista.append(px)
        return self.indice[px]

    def binario(self):
        out = bytearray()
        for px in self.lista:
            for y in range(8):
                lo = hi = 0
                for x in range(8):
                    c = px[y * 8 + x]
                    lo |= (c & 1) << (7 - x)
                    hi |= ((c >> 1) & 1) << (7 - x)
                out += bytes([lo, hi])
        return bytes(out)


TILES = Tiles()


def tile_texto(c):
    g = FONTE[c]
    return TILES.add([3 if g[y][x] else 0 for y in range(8) for x in range(8)])


def tile_mini(a, b):
    """Duas letras pequenas (3x5) num tile só: SE, ST, ID."""
    mini = {
        'S': ['111', '100', '111', '001', '111'], 'E': ['111', '100', '110', '100', '111'],
        'T': ['111', '010', '010', '010', '010'], 'I': ['111', '010', '010', '010', '111'],
        'D': ['110', '101', '101', '101', '110'],
    }
    px = [0] * 64
    for k, ch in enumerate((a, b)):
        for y, linha in enumerate(mini[ch]):
            for x, bit in enumerate(linha):
                if bit == '1':
                    px[(y + 2) * 8 + x + k * 4] = 3
    return TILES.add(px)


def tile_seta(direcao):
    formas = {
        '^': ['...##...', '..####..', '.######.', '########', '...##...', '...##...', '...##...', '........'],
    }
    base = [list(l) for l in formas['^']]
    if direcao == 'v':
        base = base[::-1][1:] + [list('........')]
    elif direcao in '<>':
        t = [[base[x][y] for x in range(8)] for y in range(8)]   # ^ transposta = <
        base = t if direcao == '<' else [l[::-1] for l in t]
    return TILES.add([3 if base[y][x] == '#' else 0 for y in range(8) for x in range(8)])

# ---------------------------------------------------------------- desenho do controle

# 24x9 tiles (192x72 px). Cores: 0 fundo, 1 corpo, 2 botão, 3 contorno (no corpo) / letra (no botão).
LARG, ALT = 192, 72
img = [[0] * LARG for _ in range(ALT)]
dono = [[None] * LARG for _ in range(ALT)]


def dentro_corpo(x, y):
    px, py = x + 0.5, y + 0.5
    if (px - 36) ** 2 + (py - 40) ** 2 <= 30 ** 2 or (px - 156) ** 2 + (py - 40) ** 2 <= 30 ** 2:
        return True
    return 36 <= px <= 156 and 18 <= py <= 62


for y in range(ALT):
    for x in range(LARG):
        if dentro_corpo(x, y):
            borda = any(not dentro_corpo(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            img[y][x] = 3 if borda else 1


def letra(cx, cy, ch, nome):
    g = FONTE[ch]
    for y in range(8):
        for x in range(8):
            if g[y][x]:
                img[cy - 4 + y][cx - 4 + x] = 3
                dono[cy - 4 + y][cx - 4 + x] = nome


def bloco(nome, x0, y0, l, a, forma):
    for y in range(y0, y0 + a):
        for x in range(x0, x0 + l):
            if forma(x - x0 + 0.5, y - y0 + 0.5):
                img[y][x] = 2
                dono[y][x] = nome


# botões de cima (L e R): pílulas na primeira linha de tiles
def pilula(l, a):
    r = a / 2
    return lambda x, y: (r <= x <= l - r) or (x - r) ** 2 + (y - r) ** 2 <= r * r or (x - (l - r)) ** 2 + (y - r) ** 2 <= r * r


bloco('L', 16, 0, 40, 8, pilula(40, 8))
bloco('R', 136, 0, 40, 8, pilula(40, 8))
letra(36, 4, 'L', 'L')
letra(156, 4, 'R', 'R')

# direcional: braços de 8 px alinhados aos tiles, centro (32..39, 40..47) sem dono
for x in range(32, 40):
    for y in range(24, 64):
        img[y][x] = 2
for y in range(40, 48):
    for x in range(16, 56):
        img[y][x] = 2
for nome, (x0, y0, x1, y1) in {'CIMA': (32, 24, 40, 40), 'BAIXO': (32, 48, 40, 64),
                               'ESQ': (16, 40, 32, 48), 'DIR': (40, 40, 56, 48)}.items():
    for y in range(y0, y1):
        for x in range(x0, x1):
            dono[y][x] = nome
for ch, (cx, cy) in {'^': (36, 30), 'v': (36, 58), '<': (22, 44), '>': (50, 44)}.items():
    seta = {'^': [(0, -2), (-1, -1), (0, -1), (1, -1), (-2, 0), (-1, 0), (0, 0), (1, 0), (2, 0)]}['^']
    for dx, dy in seta:
        if ch == 'v':
            dx, dy = dx, -dy
        elif ch == '<':
            dx, dy = dy, dx
        elif ch == '>':
            dx, dy = -dy, dx
        img[cy + dy][cx + dx] = 3

# Select e Start: pílulas em (80..95, 40..47) e (104..119, 40..47)
bloco('SELECT', 80, 41, 16, 6, pilula(16, 6))
bloco('START', 104, 41, 16, 6, pilula(16, 6))

# A B X Y: círculos de 15 px em blocos de 16x16
redondo = lambda x, y: (x - 8) ** 2 + (y - 8) ** 2 <= 7.3 ** 2
for nome, (x0, y0) in {'X': (152, 16), 'Y': (136, 32), 'A': (168, 32), 'B': (152, 48)}.items():
    bloco(nome, x0, y0, 16, 16, redondo)
    letra(x0 + 8, y0 + 8, nome, nome)

# tiles do controle: (col, lin) -> (tile, dono)
CONTROLE = {}
for ty in range(ALT // 8):
    for tx in range(LARG // 8):
        px = [img[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8)]
        donos = {dono[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8)} - {None}
        assert len(donos) <= 1, (tx, ty, donos)
        if donos and any(img[ty * 8 + y][tx * 8 + x] == 3 and dono[ty * 8 + y][tx * 8 + x] is None
                         for y in range(8) for x in range(8)):
            # contorno do corpo num tile de botão sairia na cor da letra: o desenho não pode deixar
            raise SystemExit(f'tile {tx},{ty} mistura contorno e botão {donos}')
        if any(px):
            CONTROLE[(tx, ty)] = (TILES.add(px), donos.pop() if donos else None)

# ---------------------------------------------------------------- paletas (BGR555)

def cor(r, g, b):
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


CORPO, CONTORNO, CINZA = cor(200, 200, 210), cor(70, 70, 85), cor(80, 80, 95)
FUNDO = cor(16, 24, 56)
PALETAS = [
    [FUNDO, CORPO, CINZA, CONTORNO],                              # 0 corpo
    [FUNDO, CORPO, CINZA, cor(230, 230, 240)],                    # 1 botão cinza (direcional, L, R, Select, Start)
    [FUNDO, CORPO, cor(64, 255, 64), cor(0, 0, 0)],               # 2 apertado
    [FUNDO, 0, 0, cor(255, 255, 255)],                            # 3 texto
    [FUNDO, CORPO, cor(200, 30, 40), cor(255, 255, 255)],         # 4 A vermelho
    [FUNDO, CORPO, cor(230, 180, 20), cor(255, 255, 255)],        # 5 B amarelo
    [FUNDO, CORPO, cor(40, 70, 200), cor(255, 255, 255)],         # 6 X azul
    [FUNDO, CORPO, cor(30, 140, 60), cor(255, 255, 255)],         # 7 Y verde
]
PAL_TEXTO, PAL_APERTADO = 3, 2
PAL_BOTAO = {'A': 4, 'B': 5, 'X': 6, 'Y': 7}

# bits da palavra lida de $4218 (byte baixo = $4218, alto = $4219)
MASCARA = {'B': 0x8000, 'Y': 0x4000, 'SELECT': 0x2000, 'START': 0x1000, 'CIMA': 0x0800, 'BAIXO': 0x0400,
           'ESQ': 0x0200, 'DIR': 0x0100, 'A': 0x0080, 'X': 0x0040, 'L': 0x0020, 'R': 0x0010}

# ---------------------------------------------------------------- tela (32x32, só 28 linhas aparecem)

MAPA = [0] * (32 * 32)
BUF = 0x0800         # cópia do mapa na WRAM (bank 0)
VARS_HELD = 0x0010   # palavras: controle 1 em $10, controle 2 em $12


def entrada(tile, pal):
    return tile | (pal << 10)


def escrever(col, lin, texto):
    for i, c in enumerate(texto):
        if c != ' ':
            MAPA[lin * 32 + col + i] = entrada(tile_texto(c), PAL_TEXTO)


T0, T1 = tile_texto('0'), tile_texto('1')
REGISTROS = []   # (endereço do byte alto na WRAM, máscara, deslocamento do controle, byte alto normal)
DIGITOS = []     # (endereço do primeiro dígito na WRAM, endereço da variável)

escrever(4, 0, 'TESTE DE CONTROLE  SNES')
for jog, lin0 in ((0, 2), (1, 15)):
    escrever(4, lin0, f'CONTROLE {jog + 1}')
    for (tx, ty), (tile, d) in CONTROLE.items():
        col, lin = 4 + tx, lin0 + 1 + ty
        if d is None:
            MAPA[lin * 32 + col] = entrada(tile, 0)
        else:
            normal = PAL_BOTAO.get(d, 1)
            MAPA[lin * 32 + col] = entrada(tile, normal)
            REGISTROS.append((BUF + (lin * 32 + col) * 2 + 1, MASCARA[d], jog * 2, normal << 2))
    # legenda e bits: B Y SE ST cima baixo esq dir A X L R id(4)
    lin = lin0 + 11
    legenda = [tile_texto('B'), tile_texto('Y'), tile_mini('S', 'E'), tile_mini('S', 'T'),
               tile_seta('^'), tile_seta('v'), tile_seta('<'), tile_seta('>'),
               tile_texto('A'), tile_texto('X'), tile_texto('L'), tile_texto('R'),
               0, tile_mini('I', 'D'), 0, 0]
    for i, t in enumerate(legenda):
        if t:
            MAPA[(lin - 1) * 32 + 12 + i] = entrada(t, PAL_TEXTO)
    escrever(4, lin, 'BITS')
    for i in range(16):
        MAPA[lin * 32 + 12 + i] = entrada(T0, PAL_TEXTO)
    DIGITOS.append((BUF + (lin * 32 + 12) * 2, VARS_HELD + jog * 2))

assert len(TILES.lista) <= 256   # o byte alto da entrada do mapa só leva a paleta

# ---------------------------------------------------------------- mini-montador 65816

class Asm:
    def __init__(self, origem=0x8000):
        self.org = origem
        self.b = bytearray()
        self.rotulos = {}
        self.pendentes = []   # (posição, rótulo, tipo)

    @property
    def pc(self):
        return self.org + len(self.b)

    def rot(self, nome):
        self.rotulos[nome] = self.pc

    def op(self, *bs):
        self.b += bytes(bs)

    def op8(self, o, v):
        self.op(o, v & 0xFF)

    def op16(self, o, v):
        if isinstance(v, str):
            self.op(o, 0, 0)
            self.pendentes.append((len(self.b) - 2, v, 'abs'))
        else:
            self.op(o, v & 0xFF, (v >> 8) & 0xFF)

    def desvio(self, o, alvo):
        self.op(o, 0)
        self.pendentes.append((len(self.b) - 1, alvo, 'rel'))

    def resolver(self):
        for pos, nome, tipo in self.pendentes:
            alvo = self.rotulos[nome]
            if tipo == 'abs':
                self.b[pos] = alvo & 0xFF
                self.b[pos + 1] = (alvo >> 8) & 0xFF
            else:
                d = alvo - (self.org + pos + 1)
                assert -128 <= d <= 127, (nome, d)
                self.b[pos] = d & 0xFF


a = Asm()

# --- reset
a.rot('reset')
a.op(0x78)              # sei
a.op(0x18, 0xFB)        # clc; xce -> modo nativo
a.op(0xC2, 0x30)        # rep #$30 (A, X, Y de 16 bits)
a.op16(0xA2, 0x1FFF)    # ldx #$1FFF
a.op(0x9A)              # txs
a.op16(0xA9, 0x0000)    # lda #0
a.op(0x5B)              # tcd (página direta = 0)
a.op(0xE2, 0x20)        # sep #$20 (A de 8 bits)
a.op8(0xA9, 0x80); a.op16(0x8D, 0x2100)    # tela apagada
a.op8(0xA9, 0x00); a.op16(0x8D, 0x4200)    # sem NMI por enquanto
# zera $2101-$2133 (registradores de vídeo) e as variáveis
a.op16(0xA2, 0x0001)
a.rot('zera_ppu')
a.op16(0x9E, 0x2100)    # stz $2100,x
a.op(0xE8)              # inx
a.op16(0xE0, 0x0034)    # cpx #$34
a.desvio(0xD0, 'zera_ppu')
a.op16(0x9C, 0x2115)    # (stz deixa VMAIN=0; ajustado abaixo)
a.op16(0x9C, VARS_HELD); a.op16(0x9C, VARS_HELD + 1)
a.op16(0x9C, VARS_HELD + 2); a.op16(0x9C, VARS_HELD + 3)
# rolagens: escreve duas vezes cada (BG1HOFS=0, BG1VOFS=-1)
a.op16(0x9C, 0x210D); a.op16(0x9C, 0x210D)
a.op8(0xA9, 0xFF); a.op16(0x8D, 0x210E); a.op16(0x8D, 0x210E)


def dma_vram(origem, destino_palavra, tamanho):
    a.op8(0xA9, 0x80); a.op16(0x8D, 0x2115)                       # VMAIN: +1 depois do byte alto
    a.op(0xC2, 0x20)
    a.op16(0xA9, destino_palavra); a.op16(0x8D, 0x2116)
    a.op(0xE2, 0x20)
    a.op8(0xA9, 0x01); a.op16(0x8D, 0x4300)                       # 2 registradores, 1 vez
    a.op8(0xA9, 0x18); a.op16(0x8D, 0x4301)                       # $2118
    a.op(0xC2, 0x20)
    a.op16(0xA9, origem)
    a.op16(0x8D, 0x4302)
    a.op16(0xA9, tamanho); a.op16(0x8D, 0x4305)
    a.op(0xE2, 0x20)
    a.op8(0xA9, 0x00); a.op16(0x8D, 0x4304)                       # banco 0
    a.op8(0xA9, 0x01); a.op16(0x8D, 0x420B)                       # vai


TAM_TILES = len(TILES.lista) * 16
dma_vram('tiles', 0x0000, TAM_TILES)
# paletas: CGRAM 0..31
a.op16(0x9C, 0x2121)
a.op8(0xA9, 0x00); a.op16(0x8D, 0x4300)                           # 1 registrador
a.op8(0xA9, 0x22); a.op16(0x8D, 0x4301)                           # $2122
a.op(0xC2, 0x20)
a.op16(0xA9, 'paletas'); a.op16(0x8D, 0x4302)
a.op16(0xA9, 64); a.op16(0x8D, 0x4305)
a.op(0xE2, 0x20)
a.op8(0xA9, 0x00); a.op16(0x8D, 0x4304)
a.op8(0xA9, 0x01); a.op16(0x8D, 0x420B)
# copia o mapa inicial para a WRAM ($0800, 2 KB)
a.op(0xC2, 0x30)
a.op16(0xA2, 0x0000)
a.rot('copia_mapa')
a.op16(0xBD, 'mapa')    # lda mapa,x
a.op16(0x9D, BUF)       # sta $0800,x
a.op(0xE8, 0xE8)        # inx; inx
a.op16(0xE0, 0x0800)
a.desvio(0xD0, 'copia_mapa')
a.op(0xE2, 0x20)
dma_vram(BUF, 0x0400, 0x0800)
# modo 0, BG1: mapa em $0400 (palavras), tiles em $0000
a.op8(0xA9, 0x00); a.op16(0x8D, 0x2105)
a.op8(0xA9, 0x04); a.op16(0x8D, 0x2107)
a.op8(0xA9, 0x00); a.op16(0x8D, 0x210B)
a.op8(0xA9, 0x01); a.op16(0x8D, 0x212C)
a.op8(0xA9, 0x81); a.op16(0x8D, 0x4200)   # NMI + leitura automática dos controles
a.op8(0xA9, 0x0F); a.op16(0x8D, 0x2100)   # tela acesa
a.rot('laco')
a.op(0xCB)              # wai
a.desvio(0x80, 'laco')

# --- NMI: lê os controles, atualiza o mapa na WRAM e manda para a VRAM
a.rot('nmi')
a.op(0xC2, 0x30)
a.op(0x48, 0xDA, 0x5A)  # pha phx phy
a.op(0xE2, 0x20)
a.op16(0xAD, 0x4210)    # lda $4210 (confirma o NMI)
# primeiro o mapa do quadro anterior vai para a VRAM (dá tempo de a leitura automática terminar)
dma_vram(BUF, 0x0400, 0x0800)
a.rot('espera_joy')
a.op16(0xAD, 0x4212)
a.op8(0x29, 0x01)
a.desvio(0xD0, 'espera_joy')
a.op(0xC2, 0x30)
a.op16(0xAD, 0x4218); a.op16(0x8D, VARS_HELD)
a.op16(0xAD, 0x421A); a.op16(0x8D, VARS_HELD + 2)
# botões: para cada registro, paleta de apertado ou a normal
a.op16(0xA2, 0x0000)
a.rot('reg')
a.op16(0xBC, 'regs+4')  # ldy regs+4,x (deslocamento do controle)
a.op16(0xB9, VARS_HELD) # lda $10,y
a.op16(0x3D, 'regs+2')  # and regs+2,x
a.op(0xE2, 0x20)
a.desvio(0xF0, 'solto')
a.op8(0xA9, PAL_APERTADO << 2)
a.desvio(0x80, 'grava')
a.rot('solto')
a.op16(0xBD, 'regs+6')  # lda regs+6,x (byte alto normal)
a.rot('grava')
a.op16(0xBC, 'regs')    # ldy regs,x
a.op16(0x99, 0x0000)    # sta $0000,y
a.op(0xC2, 0x20)
a.op(0x8A, 0x18); a.op16(0x69, 8); a.op(0xAA)   # txa; clc; adc #8; tax
a.op16(0xE0, len(REGISTROS) * 8)
a.desvio(0xD0, 'reg')
# bits
for i, (dest, var) in enumerate(DIGITOS):
    a.op16(0xAD, var); a.op16(0x8D, 0x0000)    # tmp = held
    a.op16(0xA2, dest)
    a.op16(0xA0, 16)
    a.rot(f'bit{i}')
    a.op16(0x0E, 0x0000)                        # asl tmp
    a.op16(0xA9, entrada(T0, PAL_TEXTO))
    a.desvio(0x90, f'zero{i}')
    a.op16(0xA9, entrada(T1, PAL_TEXTO))
    a.rot(f'zero{i}')
    a.op16(0x9D, 0x0000)                        # sta $0000,x
    a.op(0xE8, 0xE8, 0x88)                      # inx inx dey
    a.desvio(0xD0, f'bit{i}')
a.op(0xC2, 0x30)
a.op(0x7A, 0xFA, 0x68)  # ply plx pla
a.op(0x40)              # rti
a.rot('vazio')
a.op(0x40)

# --- dados
a.rot('paletas')
for p in PALETAS:
    for c in p:
        a.b += struct.pack('<H', c)
a.rot('regs')
for end, masc, desl, normal in REGISTROS:
    a.b += struct.pack('<HHHH', end, masc, desl, normal)
for k in (2, 4, 6):
    a.rotulos[f'regs+{k}'] = a.rotulos['regs'] + k
a.rot('mapa')
for e in MAPA:
    a.b += struct.pack('<H', e)
a.rot('tiles')
a.b += TILES.binario()
a.resolver()

# ---------------------------------------------------------------- cabeçalho e vetores (LoROM)

rom = bytearray(b'\xFF' * 0x8000)
assert len(a.b) <= 0x7FB0, f'código + dados = {len(a.b)} bytes'
rom[:len(a.b)] = a.b
titulo = b'TESTE CONTROLE SNES'.ljust(21)
rom[0x7FC0:0x7FD5] = titulo
rom[0x7FD5] = 0x20      # LoROM
rom[0x7FD6] = 0x00      # só ROM
rom[0x7FD7] = 0x05      # 32 KB
rom[0x7FD8] = 0x00      # sem SRAM
rom[0x7FD9] = 0x01      # América do Norte
rom[0x7FDA] = 0x00
rom[0x7FDB] = 0x00      # versão
vetores_nativos = {0x7FE4: 'vazio', 0x7FE6: 'vazio', 0x7FE8: 'vazio', 0x7FEA: 'nmi', 0x7FEE: 'vazio'}
vetores_emul = {0x7FF4: 'vazio', 0x7FF8: 'vazio', 0x7FFA: 'vazio', 0x7FFC: 'reset', 0x7FFE: 'vazio'}
for pos, nome in {**vetores_nativos, **vetores_emul}.items():
    struct.pack_into('<H', rom, pos, a.rotulos[nome])
struct.pack_into('<HH', rom, 0x7FDC, 0xFFFF, 0x0000)
soma = sum(rom) & 0xFFFF
struct.pack_into('<HH', rom, 0x7FDC, soma ^ 0xFFFF, soma)

saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle SNES.sfc'
open(saida, 'wb').write(rom)
print(f'{saida}: {len(a.b)} bytes usados, {len(TILES.lista)} tiles, {len(REGISTROS)} registros de botão')
