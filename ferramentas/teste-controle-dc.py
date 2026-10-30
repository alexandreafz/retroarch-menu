#!/usr/bin/env python3
"""
Gera um executável de Dreamcast (ELF, carregado em 0x8C010000) para testar os controles 1 e 2:
desenho do controle com os botões acendendo, os bits, o analógico e os gatilhos.
O Flycast abre o ELF direto com a BIOS emulada. Código SH-4 montado por sh.py (o clang não tem SH).
Vídeo: framebuffer 640x480 RGB565 na VRAM, lido pelo PowerVR (sem desenhar com o PowerVR).
Controles: pedidos GET_CONDITION pelo DMA do Maple.
Uso: teste-controle-dc.py [saída.elf]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, pixels, texto
from sh import Sh

L1, A1 = 320, 240           # desenho; a tela é o dobro (640x480)
CORPO, CONTORNO = (225, 225, 230), (110, 110, 120)
ESCURO, CINZA = (80, 80, 95), (160, 160, 170)
POS = [(0, 22), (160, 22)]
CARGA = 0x8C010000
VRAM = 0xA5000000
PASSO = 1280

# bits da palavra de cada controle: botões do Maple (1 = apertado) + gatilhos acima da metade
BOTOES = {'B': 0x2, 'A': 0x4, 'START': 0x8, 'CIMA': 0x10, 'BAIXO': 0x20, 'ESQ': 0x40, 'DIR': 0x80,
          'Y': 0x200, 'X': 0x400, 'L': 0x10000, 'R': 0x20000}
CELULAS = ['A', 'B', 'X', 'Y', 'START', 'CIMA', 'BAIXO', 'ESQ', 'DIR', 'L', 'R']
ANALOG = (35, 30)


def controle(d, img, ox, oy, apertado):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    o = lambda *xy: [(ox + xy[i], oy + xy[i + 1]) for i in range(0, len(xy), 2)]
    d.rounded_rectangle(o(20, 0, 55, 9), 4, fill=cor('L', CINZA))
    d.rounded_rectangle(o(105, 0, 140, 9), 4, fill=cor('R', CINZA))
    for x0, x1 in ((12, 62), (98, 148)):
        d.ellipse(o(x0, 40, x1, 112), fill=CORPO, outline=CONTORNO)
    d.rounded_rectangle(o(8, 11, 152, 78), 26, fill=CORPO, outline=CONTORNO)
    d.rectangle(o(14, 70, 60, 80), fill=CORPO)
    d.rectangle(o(100, 70, 146, 80), fill=CORPO)
    d.rectangle(o(62, 16, 98, 46), fill=(60, 60, 75))
    texto(img, ox + 68, oy + 27, 'VMU', (150, 150, 170))
    d.ellipse(o(ANALOG[0] - 11, ANALOG[1] - 11, ANALOG[0] + 11, ANALOG[1] + 11), fill=ESCURO)
    d.rectangle(o(36, 59, 44, 66), fill=ESCURO)
    d.rectangle(o(36, 50, 44, 58), fill=cor('CIMA', ESCURO))
    d.rectangle(o(36, 67, 44, 75), fill=cor('BAIXO', ESCURO))
    d.rectangle(o(27, 59, 35, 66), fill=cor('ESQ', ESCURO))
    d.rectangle(o(45, 59, 53, 66), fill=cor('DIR', ESCURO))
    d.ellipse(o(76, 54, 84, 62), fill=cor('START', ESCURO))
    for nome, (x, y), c in (('X', (107, 44), (230, 190, 20)), ('Y', (120, 31), (40, 160, 70)),
                            ('B', (133, 44), (60, 90, 220)), ('A', (120, 57), (210, 40, 40))):
        d.ellipse(o(x - 6, y - 6, x + 6, y + 6), fill=cor(nome, c))
        texto(img, ox + x - 3, oy + y - 4, nome, BRANCO)
    texto(img, ox + 34, oy + 1, 'L', ESCURO)
    texto(img, ox + 119, oy + 1, 'R', ESCURO)


def tela(apertado=None):
    img = Image.new('RGB', (L1, A1), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 76, 2, 'TESTE DE CONTROLE  DC')
    for j, (ox, oy) in enumerate(POS):
        texto(img, ox + 40, oy - 10, f'CONTROLE {j + 1}')
        controle(d, img, ox, oy + 2, apertado[1] if apertado and apertado[0] == j else None)
        for i, c in enumerate(['A', 'B', 'X', 'Y', 'S', '^', 'v', '<', '>', 'L', 'R']):
            texto(img, ox + 14 + i * 12, oy + 140, c)
        texto(img, ox + 14, oy + 176, 'X')
        texto(img, ox + 70, oy + 176, 'Y')
    return img


def x2(img):
    return img.resize((img.width * 2, img.height * 2), Image.NEAREST)


def rgb565(c):
    r, g, b = c
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


base1 = tela()
base = x2(base1)
cx = {}
for j, (ox, oy) in enumerate(POS):
    for nome, c in caixas(lambda ap=None, j=j: tela((j, ap) if ap else None), list(BOTOES),
                          (ox, oy, ox + 160, oy + 118)).items():
        cx[(j, nome)] = c

D = Dados(0x8C020000)
D.add('FB', pixels(base, 0, 0, 640, 480, rgb565, '<H'))
glifos = Image.new('RGB', (8 * 10, 8), FUNDO)
texto(glifos, 0, 0, '0123456789')
g2 = x2(glifos)
for i in range(10):
    D.add(f'G{i}', pixels(g2, i * 16, 0, 16, 16, rgb565, '<H'))
avisos = Image.new('RGB', (112, 16), FUNDO)
texto(avisos, 0, 0, '  CONECTADO   ', (120, 255, 120))
texto(avisos, 0, 8, ' SEM CONTROLE ', (255, 120, 120))
a2 = x2(avisos)
D.add('AV_OK', pixels(a2, 0, 0, 224, 16, rgb565, '<H'))
D.add('AV_NAO', pixels(a2, 0, 16, 224, 16, rgb565, '<H'))
D.add('VARS', b'\0' * 32)            # botões j0, j1; analógico j0, j1 (x | y<<8)


def fb(x, y):                        # coordenadas do desenho (320x240)
    return VRAM + (y * 2 * 640 + x * 2) * 2


regs = b''
for (j, nome), (x, y, w, h, img) in cx.items():
    img2 = x2(img)
    n = D.add(f'N{j}{nome}', pixels(base, x * 2, y * 2, w * 2, h * 2, rgb565, '<H'))
    p = D.add(f'P{j}{nome}', pixels(img2, x * 2, y * 2, w * 2, h * 2, rgb565, '<H'))
    regs += struct.pack('<7I', D['VARS'] + j * 4, BOTOES[nome], n, p, fb(x, y), w * 2, h * 2)
for j, (ox, oy) in enumerate(POS):
    for i, nome in enumerate(CELULAS):
        regs += struct.pack('<7I', D['VARS'] + j * 4, BOTOES[nome], D['G0'], D['G1'],
                            fb(ox + 14 + i * 12, oy + 152), 16, 16)
    ax, ay = ox + ANALOG[0] - 13, oy + 2 + ANALOG[1] - 13
    regs += struct.pack('<7I', D['VARS'] + j * 4, 0, D.add(f'AN{j}', pixels(base, ax * 2, ay * 2, 54, 54, rgb565, '<H')),
                        0, fb(ax, ay), 54, 54)
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)

# Maple: dois pedidos GET_CONDITION (portas A e B), respostas em RX0/RX1 (32 bytes alinhados)
rx = [D.add(f'RX{p}', b'\0' * 64, 32) for p in range(2)]
fis = lambda a: a & 0x1FFFFFFF
desc = b''
for p in range(2):
    desc += struct.pack('<IIII', ((1 << 31) if p == 1 else 0) | (p << 16) | 1, fis(rx[p]),
                        0x09 | (((p << 6) | 0x20) << 8) | ((p << 6) << 16) | (1 << 24), 0x01000000)
DESC = D.add('DESC', desc, 32)
P2 = lambda a: fis(a) | 0xA0000000

# vídeo: 640x480 progressivo (VGA), RGB565, framebuffer no começo da VRAM
VIDEO = [
    (0xA05F8044, 0x00800005), (0xA05F8050, 0), (0xA05F8054, 0),
    (0xA05F805C, (1 << 20) | (479 << 10) | 319),
    (0xA05F80D0, 0x00000100), (0xA05F80D8, 0x020C0359), (0xA05F80CC, 0x00150104),
    (0xA05F80D4, 0x007E0345), (0xA05F80DC, 0x00240204), (0xA05F80E0, 0x07D6C63F),
    (0xA05F80EC, 0x000000A8), (0xA05F80F0, 0x00280028), (0xA05F80E8, 0x00160000),
]

a = Sh(CARGA)
a.li(0x8CFFF000, 'r15')
for reg, val in VIDEO:
    a.li(reg, 'r1')
    a.li(val, 'r0')
    a.movl_st('r0', 'r1')
a.li(D['FB'], 'r1')
a.li(VRAM, 'r2')
a.li(640 * 480 // 2, 'r3')
a.rot('copia')
a.movl_ldp('r1', 'r0')
a.movl_st('r0', 'r2')
a.add_i(4, 'r2')
a.dt('r3')
a.bf('copia')
# Maple
for reg, val in ((0xA05F6C8C, 0x6155404F), (0xA05F6C80, (50000 << 16)), (0xA05F6C10, 0), (0xA05F6C14, 1)):
    a.li(reg, 'r1')
    a.li(val, 'r0')
    a.movl_st('r0', 'r1')
a.bra('laco')
a.nop()
a.reserva()

a.rot('laco')
a.li(0xA05F6C04, 'r1')
a.li(fis(DESC), 'r0')
a.movl_st('r0', 'r1')
a.li(0xA05F6C18, 'r1')
a.mov_i(1, 'r0')
a.movl_st('r0', 'r1')
a.rot('maple')
a.movl_ld('r1', 'r0')
a.tst_i(1)
a.bf('maple')
# lê as respostas
for p in range(2):
    a.li(P2(rx[p]), 'r1')
    a.li(D['VARS'] + p * 4, 'r2')
    a.mov_i(0, 'r3')                 # botões
    a.li(0x8080, 'r4')               # analógico no centro
    a.movl_ld('r1', 'r0')
    a.extu_b('r0', 'r0')
    a.cmp_eq_i(8)                    # 8 = resposta com dados
    a.li(D['AV_NAO'], 'r10')
    a.bf(f'sem{p}')
    a.li(D['AV_OK'], 'r10')
    a.movl_ldd(8, 'r1', 'r5')        # botões | gatilho R << 16 | gatilho L << 24
    a.not_('r5', 'r3')
    a.extu_w('r3', 'r3')
    a.mov('r5', 'r6')
    a.shlr16('r6')
    a.extu_b('r6', 'r6')             # gatilho R
    a.li(0x80, 'r7')
    a.cmp_hi('r7', 'r6')
    a.bf(f'gr{p}')
    a.li(BOTOES['R'], 'r0')
    a.or_('r0', 'r3')
    a.rot(f'gr{p}')
    a.mov('r5', 'r6')
    a.shlr16('r6')
    a.shlr8('r6')                    # gatilho L
    a.cmp_hi('r7', 'r6')
    a.bf(f'gl{p}')
    a.li(BOTOES['L'], 'r0')
    a.or_('r0', 'r3')
    a.rot(f'gl{p}')
    a.movl_ldd(12, 'r1', 'r4')
    a.extu_w('r4', 'r4')
    a.rot(f'sem{p}')
    a.movl_st('r3', 'r2')
    a.movl_std('r4', 8, 'r2')
    ox, oy = POS[p]
    a.mov('r10', 'r4')
    a.li(fb(ox + 24, oy + 124), 'r5')
    a.li(224, 'r6')
    a.mov_i(16, 'r7')
    a.bsr('blit')
    a.nop()
    a.bra(f'cont{p}')
    a.nop()
    a.reserva()
    a.rot(f'cont{p}')
# botões, bits e bases dos analógicos
a.li(D['REGS'], 'r8')
a.li(FIM_REGS, 'r9')
a.rot('bt')
a.movl_ld('r8', 'r0')
a.movl_ld('r0', 'r0')
a.movl_ldd(4, 'r8', 'r1')
a.tst('r1', 'r0')
a.movl_ldd(8, 'r8', 'r4')
a.bt('bt2')
a.movl_ldd(12, 'r8', 'r4')
a.rot('bt2')
a.movl_ldd(16, 'r8', 'r5')
a.movl_ldd(20, 'r8', 'r6')
a.movl_ldd(24, 'r8', 'r7')
a.bsr('blit')
a.nop()
a.add_i(28, 'r8')
a.cmp_eq('r9', 'r8')
a.bf('bt')
a.bra('capas')
a.nop()
a.reserva()

a.rot('capas')
for p, (ox, oy) in enumerate(POS):
    cxp, cyp = ox + ANALOG[0], oy + 2 + ANALOG[1]
    a.li(D['VARS'] + 8 + p * 4, 'r1')
    a.movl_ld('r1', 'r12')
    # x: (valor-128)/16 px do desenho -> *2 na tela; capa de 10x10 px da tela
    a.mov('r12', 'r0')
    a.extu_b('r0', 'r0')
    a.add_i(-128, 'r0')
    a.shar('r0'); a.shar('r0'); a.shar('r0'); a.shar('r0')
    a.li(cxp, 'r1')
    a.add('r1', 'r0')
    a.shll('r0')
    a.add_i(-5, 'r0')
    a.mov('r0', 'r2')                # x na tela
    a.mov('r12', 'r0')
    a.shlr8('r0')
    a.extu_b('r0', 'r0')
    a.add_i(-128, 'r0')
    a.shar('r0'); a.shar('r0'); a.shar('r0'); a.shar('r0')
    a.li(cyp, 'r1')
    a.add('r1', 'r0')
    a.shll('r0')
    a.add_i(-5, 'r0')                # y na tela
    a.li(PASSO, 'r1')
    a.mul_l('r1', 'r0')
    a.sts_macl('r0')
    a.shll('r2')
    a.add('r2', 'r0')
    a.li(VRAM, 'r1')
    a.add('r1', 'r0')
    a.li(rgb565((235, 235, 240)), 'r3')
    a.mov_i(10, 'r4')
    a.rot(f'cy{p}')
    a.mov('r0', 'r5')
    a.mov_i(10, 'r6')
    a.rot(f'cx{p}')
    a.movw_st('r3', 'r5')
    a.add_i(2, 'r5')
    a.dt('r6')
    a.bf(f'cx{p}')
    a.li(PASSO, 'r1')
    a.add('r1', 'r0')
    a.dt('r4')
    a.bf(f'cy{p}')
    # números X e Y
    for k, (desloc, nx) in enumerate(((0, ox + 24), (8, ox + 80))):
        a.mov('r12', 'r13')
        for _ in range(desloc // 8):
            a.shlr8('r13')
        a.extu_b('r13', 'r13')
        a.li(fb(nx, oy + 176), 'r11')
        for passo, div in enumerate((100, 10)):
            a.mov_i(0, 'r4')
            a.li(div, 'r0')
            a.rot(f'd{p}{k}{passo}')
            a.cmp_hs('r0', 'r13')
            a.bf(f'e{p}{k}{passo}')
            a.sub('r0', 'r13')
            a.bra(f'd{p}{k}{passo}')
            a.add_i(1, 'r4')
            a.rot(f'e{p}{k}{passo}')
            a.bsr('digito')
            a.nop()
        a.mov('r13', 'r4')
        a.bsr('digito')
        a.nop()
    a.bra(f'fimcapa{p}')
    a.nop()
    a.reserva()
    a.rot(f'fimcapa{p}')
a.bra('laco')
a.nop()
a.reserva()

# digito: r4 = 0..9, desenha em r11 e avança 16 px
a.rot('digito')
a.sts_pr('r14')
a.shll8('r4')
a.shll('r4')
a.li(D['G0'], 'r0')
a.add('r0', 'r4')
a.mov('r11', 'r5')
a.mov_i(16, 'r6')
a.mov_i(16, 'r7')
a.bsr('blit')
a.nop()
a.add_i(32, 'r11')
a.lds_pr('r14')
a.rts()
a.nop()
a.reserva()
# blit: r4 origem, r5 destino, r6 largura, r7 altura (pixels de 16 bits)
a.rot('blit')
a.li(PASSO, 'r1')
a.mov('r6', 'r2')
a.add('r2', 'r2')
a.sub('r2', 'r1')
a.rot('b1')
a.mov('r6', 'r3')
a.rot('b2')
a.movw_ldp('r4', 'r0')
a.movw_st('r0', 'r5')
a.add_i(2, 'r5')
a.dt('r3')
a.bf('b2')
a.add('r1', 'r5')
a.dt('r7')
a.bf('b1')
a.rts()
a.nop()
a.reserva()
a.resolver()
codigo = bytes(a.b)
assert CARGA + len(codigo) <= D.base, len(codigo)
carga = codigo.ljust(D.base - CARGA, b'\0') + bytes(D.b)

OFS = 0x100
shstr = b'\0.text\0.shstrtab\0'
shoff = (OFS + len(carga) + len(shstr) + 3) & ~3
cab = struct.pack('<4sBBBB8sHHIIIIIHHHHHH', b'\x7fELF', 1, 1, 1, 0, b'\0' * 8, 2, 42, 1, CARGA, 0x34, shoff,
                  0, 0x34, 0x20, 1, 0x28, 3, 2)
ph = struct.pack('<IIIIIIII', 1, OFS, CARGA, CARGA, len(carga), len(carga), 7, 4)
secoes = (b'\0' * 0x28 +
          struct.pack('<IIIIIIIIII', 1, 1, 7, CARGA, OFS, len(carga), 0, 0, 4, 0) +
          struct.pack('<IIIIIIIIII', 7, 3, 0, 0, OFS + len(carga), len(shstr), 0, 0, 1, 0))
elf = bytearray(cab + ph)
elf += b'\0' * (OFS - len(elf))
elf += carga + shstr
elf += b'\0' * (shoff - len(elf))
elf += secoes
saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle DC.elf'
open(saida, 'wb').write(elf)
print(f'{saida}: código {len(codigo)} bytes, ELF {len(elf)} bytes')
