#!/usr/bin/env python3
"""
Gera uma ROM de Game Boy com recursos de Super Game Boy para testar os controles:
pede ao SGB o modo de 2 jogadores (MLT_REQ) e mostra os dois controles, com os botões acendendo
e os 8 bits de cada um; também troca as cores pelo PAL01. Num Game Boy comum só o jogador 1 responde.
O código (SM83) é montado por este script. O cabeçalho só tem os 4 primeiros bytes do logotipo, que o mGBA usa para
reconhecer a ROM (sem BIOS ele não confere o resto).
Uso: teste-controle-sgb.py [saída.gb]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import texto

# as 4 cores (índices do Game Boy); no SGB viram as do PAL01
CORES = [(16, 24, 56), (235, 235, 240), (120, 120, 135), (64, 230, 64)]
FUNDO, CLARO, CINZA, VERDE = CORES
BOTOES = ['A', 'B', 'SELECT', 'START', 'DIR', 'ESQ', 'CIMA', 'BAIXO']   # bits 0..7 (1 = apertado)
LINHAS = [(1, 0), (9, 1)]   # (linha do nome, jogador)


def tela(apertado=None):
    img = Image.new('RGB', (160, 144), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 8, 0, 'TESTE CONTROLE SGB', CLARO)
    for lin, j in LINHAS:
        y = lin * 8
        cor = lambda nome, normal: VERDE if apertado == (j, nome) else normal
        texto(img, 0, y, f'JOGADOR {j + 1}', CLARO)
        oy = y + 8
        d.rounded_rectangle((8, oy, 151, oy + 31), 8, fill=CLARO)
        # direcional: braços de 8x8 alinhados aos tiles, centro (32..39, oy+12..19)
        cx, cy = 32, oy + 12
        d.rectangle((cx, cy, cx + 7, cy + 7), fill=CINZA)
        d.rectangle((cx, cy - 8, cx + 7, cy - 1), fill=cor('CIMA', CINZA))
        d.rectangle((cx, cy + 8, cx + 7, cy + 15), fill=cor('BAIXO', CINZA))
        d.rectangle((cx - 8, cy, cx - 1, cy + 7), fill=cor('ESQ', CINZA))
        d.rectangle((cx + 8, cy, cx + 15, cy + 7), fill=cor('DIR', CINZA))
        # Select e Start (um tile e meio cada, em tiles próprios)
        d.rounded_rectangle((64, oy + 18, 77, oy + 22), 2, fill=cor('SELECT', CINZA))
        d.rounded_rectangle((80, oy + 18, 93, oy + 22), 2, fill=cor('START', CINZA))
        # B e A (2x2 tiles cada)
        d.ellipse((105, oy + 9, 118, oy + 22), fill=cor('B', CINZA))
        d.ellipse((125, oy + 3, 138, oy + 16), fill=cor('A', CINZA))
        texto(img, 108, oy + 12, 'B', FUNDO)
        texto(img, 128, oy + 6, 'A', FUNDO)
        # legenda dos bits (7 a 0): baixo cima esq dir start select B A
        ly = (lin + 5) * 8
        for i, c in enumerate('v^<>TSBA'):
            texto(img, 64 + i * 8, ly, c, CLARO)
        texto(img, 0, ly + 8, 'BITS', CLARO)
    texto(img, 0, 136, 'SUPER GAME BOY:', CLARO)
    return img


def indices(img):
    px = img.load()
    return [[CORES.index(px[x, y]) for x in range(160)] for y in range(144)]


TILES, IDX = [], {}


def tile(idx, tx, ty):
    t = tuple(idx[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8))
    if t not in IDX:
        IDX[t] = len(TILES)
        TILES.append(t)
    return IDX[t]


def tile_texto(s):
    img = Image.new('RGB', (8, 8), FUNDO)
    texto(img, 0, 0, s, CLARO)
    return tile(indices(img.resize((160, 144))) if False else [[CORES.index(img.load()[x, y]) for x in range(8)] for y in range(8)], 0, 0)


base = indices(tela())
MAPA = [[tile(base, tx, ty) for tx in range(20)] for ty in range(18)]
T0, T1 = tile_texto('0'), tile_texto('1')
T_SIM = [tile_texto(c) for c in 'SIM']
T_NAO = [tile_texto(c) for c in 'NAO']

REGS = []   # (endereço no mapa, máscara, variável, tile normal, tile apertado)
VARS = 0xC000   # C000 jogador 1, C001 jogador 2, C002 é SGB
usadas = {}
for lin, j in LINHAS:
    for bit, nome in enumerate(BOTOES):
        img = indices(tela((j, nome)))
        for ty in range(18):
            for tx in range(20):
                t = tile(img, tx, ty)
                if t != MAPA[ty][tx]:
                    assert (tx, ty) not in usadas, f'tile {tx},{ty} de {nome} e {usadas[(tx, ty)]}'
                    usadas[(tx, ty)] = nome
                    REGS.append((0x9800 + ty * 32 + tx, 1 << bit, (VARS + j) & 0xFF, MAPA[ty][tx], t))
assert len(TILES) <= 256 and len(REGS) < 256, (len(TILES), len(REGS))

# ---------------------------------------------------------------- mini-montador SM83

class Asm:
    def __init__(self, org):
        self.org, self.b, self.rot, self.pend = org, bytearray(), {}, []

    @property
    def pc(self):
        return self.org + len(self.b)

    def __call__(self, *bs):
        for v in bs:
            if isinstance(v, str):            # rótulo absoluto de 16 bits
                self.pend.append((len(self.b), v, 'abs'))
                self.b += b'\0\0'
            else:
                self.b.append(v & 0xFF)

    def w(self, v):
        self.b += struct.pack('<H', v)

    def jr(self, op, alvo):
        self.b.append(op)
        self.pend.append((len(self.b), alvo, 'rel'))
        self.b.append(0)

    def r(self, nome):
        self.rot[nome] = self.pc

    def resolver(self):
        for pos, nome, tipo in self.pend:
            alvo = self.rot[nome]
            if tipo == 'abs':
                struct.pack_into('<H', self.b, pos, alvo)
            else:
                d = alvo - (self.org + pos + 1)
                assert -128 <= d <= 127, nome
                self.b[pos] = d & 0xFF


JR, JRNZ, JRZ, JRNC, JRC = 0x18, 0x20, 0x28, 0x30, 0x38
a = Asm(0x150)


def ldh_w(reg, val):          # ld a,val ; ldh (reg),a
    a(0x3E, val, 0xE0, reg)


def espera_vram():            # espera o modo 0 ou 1 (VRAM livre); usa a
    n = f'ev{len(a.b)}'
    a.r(n)
    a(0xF0, 0x41, 0xE6, 0x02)
    a.jr(JRNZ, n)


a.r('inicio')
a(0xF3, 0x31); a.w(0xFFFE)                      # di; ld sp,$FFFE
a.r('vb'); a(0xF0, 0x44, 0xFE, 144); a.jr(JRNZ, 'vb')
a(0xAF, 0xE0, 0x40)                             # LCD desligado
a(0x21, 'tiles', 0x11); a.w(0x8000); a(0x01); a.w(len(TILES) * 16); a(0xCD, 'copia')
a(0x21, 'mapa', 0x11); a.w(0x9800); a(0x01); a.w(18 * 32); a(0xCD, 'copia')
ldh_w(0x47, 0b11100100)
a(0xAF, 0xEA); a.w(VARS); a(0xEA); a.w(VARS + 1); a(0xEA); a.w(VARS + 2)
ldh_w(0x40, 0b10010001)                         # LCD ligado, tiles em $8000, mapa $9800
# SGB: espera ~1 s, manda as cores e o pedido de 2 jogadores
a(0x0E, 60, 0xCD, 'quadros')
a(0x21, 'pal01', 0xCD, 'pacote')
a(0x21, 'mlt', 0xCD, 'pacote')
# é SGB se o número do controle muda depois de uma leitura
a(0x3E, 0x30, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xE6, 0x0F, 0x57)     # d = id
a(0xCD, 'le')
a(0x3E, 0x30, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xE6, 0x0F, 0xBA)     # cp d
a(0x3E, 0x00); a.jr(JRZ, 'nao_sgb'); a(0x3C)                            # a = 1 se mudou
a.r('nao_sgb'); a(0xEA); a.w(VARS + 2)
# escreve SIM/NAO
a(0xFA); a.w(VARS + 2); a(0xB7)                                          # or a
a(0x21, 'txt_nao'); a.jr(JRZ, 'tx'); a(0x21, 'txt_sim')
a.r('tx'); a(0x11); a.w(0x9800 + 17 * 32 + 16); a(0x0E, 3)
a.r('tx1'); a(0x2A, 0x47); espera_vram(); a(0x78, 0x12, 0x13, 0x0D); a.jr(JRNZ, 'tx1')

a.r('laco')
a(0x0E, 1, 0xCD, 'quadros')
# acerta a ordem: o próximo a ser lido tem de ser o jogador 1 (id $F)
a(0x3E, 0x30, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xE6, 0x0F, 0xFE, 0x0F)
a.jr(JRZ, 'j1'); a(0xCD, 'le')
a.r('j1'); a(0xCD, 'le', 0xEA); a.w(VARS)
a(0xFA); a.w(VARS + 2); a(0xB7); a.jr(JRZ, 'so1')
a(0xCD, 'le', 0xEA); a.w(VARS + 1)
a.r('so1')
# botões
a(0x21, 'regs', 0x0E, len(REGS))
a.r('rg')
a(0x2A, 0x5F, 0x2A, 0x57, 0x2A, 0x47, 0x2A)     # e,d = endereço; b = máscara; a = variável
a(0xE5, 0x6F, 0x26, VARS >> 8, 0x7E, 0xE1)      # push hl; ld l,a; ld h,$C0; ld a,(hl); pop hl
a(0xA0, 0x2A)                                   # and b; ld a,(hl+) (normal; não mexe nas flags)
a.jr(JRZ, 'rg_n'); a(0x7E)                      # apertado
a.r('rg_n'); a(0x23, 0x47)
espera_vram()
a(0x78, 0x12, 0x0D); a.jr(JRNZ, 'rg')
# bits dos dois jogadores
for lin, j in LINHAS:
    a(0xFA); a.w(VARS + j); a(0x47)
    a(0x11); a.w(0x9800 + (lin + 6) * 32 + 8); a(0x0E, 8)
    a.r(f'bt{j}')
    a(0xCB, 0x20, 0x3E, T0); a.jr(JRNC, f'bz{j}'); a(0x3E, T1)       # sla b
    a.r(f'bz{j}'); a(0x67)                                           # ld h,a
    espera_vram()
    a(0x7C, 0x12, 0x13, 0x0D); a.jr(JRNZ, f'bt{j}')
a(0xC3, 'laco')

# le: lê um controle -> a (1 = apertado: baixo cima esq dir start select B A) e passa ao próximo
a.r('le')
a(0x3E, 0x20, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xE6, 0x0F, 0xCB, 0x37, 0x47)
a(0x3E, 0x10, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00)
a(0xE6, 0x0F, 0xB0, 0x2F, 0x47)
a(0x3E, 0x30, 0xE0, 0x00, 0x78, 0xC9)
# copia hl -> de, bc bytes
a.r('copia')
a(0x2A, 0x12, 0x13, 0x0B, 0x78, 0xB1); a.jr(JRNZ, 'copia'); a(0xC9)
# quadros: espera c quadros
a.r('quadros')
a.r('q1'); a(0xF0, 0x44, 0xFE, 144); a.jr(JRZ, 'q1')
a.r('q2'); a(0xF0, 0x44, 0xFE, 144); a.jr(JRNZ, 'q2')
a(0x0D); a.jr(JRNZ, 'quadros'); a(0xC9)
# pacote: manda os 16 bytes em hl ao SGB e espera 4 quadros
a.r('pacote')
a(0xAF, 0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00, 0x06, 16)
a.r('pb'); a(0x2A, 0x5F, 0x16, 8)
a.r('pbit'); a(0xCB, 0x43, 0x3E, 0x10); a.jr(JRNZ, 'p1'); a(0x3E, 0x20)
a.r('p1'); a(0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00, 0xCB, 0x3B, 0x15); a.jr(JRNZ, 'pbit')
a(0x05); a.jr(JRNZ, 'pb')
a(0x3E, 0x20, 0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00)
a(0x0E, 4, 0xCD, 'quadros', 0xC9)

# dados
def bgr(c):
    r, g, b = c
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


a.r('pal01'); a(0x01); [a.w(bgr(c)) for c in CORES]; a.b += b'\0' * 7
a.r('mlt'); a(0x89, 0x01); a.b += b'\0' * 14
a.r('txt_sim'); a(*T_SIM)
a.r('txt_nao'); a(*T_NAO)
a.r('regs')
for end, masc, var, n, p in REGS:
    a.w(end); a(masc, var, n, p)
a.r('mapa')
for linha in MAPA:
    a(*(linha + [0] * 12))
a.r('tiles')
for t in TILES:
    for y in range(8):
        lo = hi = 0
        for x in range(8):
            c = t[y * 8 + x]
            lo |= (c & 1) << (7 - x)
            hi |= (c >> 1) << (7 - x)
        a(lo, hi)
a.resolver()

rom = bytearray(0x8000)
rom[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01])     # nop; jp $0150
rom[0x104:0x108] = bytes([0xCE, 0xED, 0x66, 0x66])   # o mGBA só reconhece a ROM com estes 4 bytes
rom[0x134:0x143] = b'TESTE CONTROLE '
rom[0x143] = 0x00
rom[0x146] = 0x03       # recursos de SGB
rom[0x147] = 0x00
rom[0x148] = 0x00       # 32 KB
rom[0x14A] = 0x01
rom[0x14B] = 0x33       # obrigatório para o SGB
x = 0
for i in range(0x134, 0x14D):
    x = (x - rom[i] - 1) & 0xFF
rom[0x14D] = x
assert 0x150 + len(a.b) <= 0x8000, len(a.b)
rom[0x150:0x150 + len(a.b)] = a.b
struct.pack_into('>H', rom, 0x14E, (sum(rom) - rom[0x14E] - rom[0x14F]) & 0xFFFF)

saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle SGB.gb'
open(saida, 'wb').write(rom)
print(f'{saida}: {len(a.b)} bytes, {len(TILES)} tiles, {len(REGS)} registros')
