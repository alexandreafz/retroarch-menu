#!/usr/bin/env python3
"""
Gera uma imagem de CD de Sega Saturn (.iso) para testar os controles 1 e 2: desenho do controle
com os botões acendendo e os bits. Feita para o Yabause sem BIOS (carga rápida): ele lê o IP.BIN
do setor 0, copia o primeiro arquivo do diretório raiz para o endereço do IP.BIN (0x06004000)
e começa em 0x06002E00, onde há só um salto para o programa.
Código SH-2 (big-endian) montado por sh.py. Vídeo: NBG0 do VDP2 em bitmap de 32768 cores.
Controles: comando INTBACK do SMPC.
Uso: teste-controle-saturn.py [saída.iso]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, pixels, texto
from sh import Sh

LARG, ALT = 320, 224
CORPO, CONTORNO = (70, 70, 85), (30, 30, 40)
ESCURO, CINZA = (40, 40, 50), (150, 150, 165)
POS = [(0, 22), (160, 22)]
CARGA = 0x06004000
VRAM = 0x25E00000
PASSO = 1024                 # bitmap de 512 px

# palavra de cada controle (1 = apertado): OREG do pad digital (byte 1 << 8 | byte 2), invertida
BOTOES = {'DIR': 0x8000, 'ESQ': 0x4000, 'BAIXO': 0x2000, 'CIMA': 0x1000, 'START': 0x0800, 'A': 0x0400,
          'C': 0x0200, 'B': 0x0100, 'R': 0x0080, 'X': 0x0040, 'Y': 0x0020, 'Z': 0x0010, 'L': 0x0008}
CELULAS = ['A', 'B', 'C', 'X', 'Y', 'Z', 'L', 'R', 'START', 'CIMA', 'BAIXO', 'ESQ', 'DIR']


def controle(d, img, ox, oy, apertado):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    o = lambda *xy: [(ox + xy[i], oy + xy[i + 1]) for i in range(0, len(xy), 2)]
    d.rounded_rectangle(o(14, 0, 52, 9), 4, fill=cor('L', CINZA))
    d.rounded_rectangle(o(108, 0, 146, 9), 4, fill=cor('R', CINZA))
    d.rounded_rectangle(o(4, 10, 156, 82), 30, fill=CORPO, outline=CONTORNO)
    d.ellipse(o(14, 22, 62, 70), fill=(55, 55, 68))
    d.rectangle(o(34, 42, 42, 50), fill=ESCURO)
    d.rectangle(o(34, 32, 42, 41), fill=cor('CIMA', ESCURO))
    d.rectangle(o(34, 51, 42, 60), fill=cor('BAIXO', ESCURO))
    d.rectangle(o(24, 42, 33, 50), fill=cor('ESQ', ESCURO))
    d.rectangle(o(43, 42, 52, 50), fill=cor('DIR', ESCURO))
    d.rounded_rectangle(o(73, 50, 87, 55), 2, fill=cor('START', CINZA))
    for nome, (x, y) in {'X': (100, 30), 'Y': (117, 26), 'Z': (134, 22),
                         'A': (104, 51), 'B': (121, 47), 'C': (138, 43)}.items():
        rr = 7 if nome in 'ABC' else 6
        d.ellipse(o(x - rr, y - rr, x + rr, y + rr), fill=cor(nome, (200, 200, 210) if nome in 'ABC' else (130, 130, 145)))
        texto(img, ox + x - 3, oy + y - 4, nome, (40, 40, 50))
    texto(img, ox + 29, oy + 1, 'L', ESCURO)
    texto(img, ox + 123, oy + 1, 'R', ESCURO)


def tela(apertado=None):
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 68, 2, 'TESTE DE CONTROLE  SATURN')
    for j, (ox, oy) in enumerate(POS):
        texto(img, ox + 40, oy - 10, f'CONTROLE {j + 1}')
        controle(d, img, ox, oy + 2, apertado[1] if apertado and apertado[0] == j else None)
        for i, c in enumerate(['A', 'B', 'C', 'X', 'Y', 'Z', 'L', 'R', 'S', '^', 'v', '<', '>']):
            texto(img, ox + 2 + i * 12, oy + 120, c)
    return img


def rgb555(c):
    r, g, b = c
    return 0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)


base = tela()
cx = {}
for j, (ox, oy) in enumerate(POS):
    for nome, c in caixas(lambda ap=None, j=j: tela((j, ap) if ap else None), list(BOTOES),
                          (ox, oy, ox + 160, oy + 96)).items():
        cx[(j, nome)] = c

D = Dados(0x06010000)
D.add('FB', pixels(base, 0, 0, LARG, ALT, rgb555, '>H'))
glifos = Image.new('RGB', (16, 8), FUNDO)
texto(glifos, 0, 0, '01')
D.add('G0', pixels(glifos, 0, 0, 8, 8, rgb555, '>H'))
D.add('G1', pixels(glifos, 8, 0, 8, 8, rgb555, '>H'))
avisos = Image.new('RGB', (112, 16), FUNDO)
texto(avisos, 0, 0, '  CONECTADO   ', (120, 255, 120))
texto(avisos, 0, 8, ' SEM CONTROLE ', (255, 120, 120))
D.add('AV_OK', pixels(avisos, 0, 0, 112, 8, rgb555, '>H'))
D.add('AV_NAO', pixels(avisos, 0, 8, 112, 8, rgb555, '>H'))
D.add('VARS', b'\0' * 16)


def fb(x, y):
    return VRAM + y * PASSO + x * 2


regs = b''
for (j, nome), (x, y, w, h, img) in cx.items():
    n = D.add(f'N{j}{nome}', pixels(base, x, y, w, h, rgb555, '>H'))
    p = D.add(f'P{j}{nome}', pixels(img, x, y, w, h, rgb555, '>H'))
    regs += struct.pack('>7I', D['VARS'] + j * 4, BOTOES[nome], n, p, fb(x, y), w, h)
for j, (ox, oy) in enumerate(POS):
    for i, nome in enumerate(CELULAS):
        regs += struct.pack('>7I', D['VARS'] + j * 4, BOTOES[nome], D['G0'], D['G1'], fb(ox + 2 + i * 12, oy + 132), 8, 8)
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)

VDP2 = [(0x25F80000, 0x8000), (0x25F8000E, 0x0000), (0x25F80010, 0x4444), (0x25F80012, 0x4444),
        (0x25F80020, 0x0001), (0x25F80028, 0x0032), (0x25F8003C, 0x0000), (0x25F80070, 0), (0x25F80074, 0),
        (0x25F80078, 0x0001), (0x25F8007A, 0), (0x25F8007C, 0x0001), (0x25F8007E, 0), (0x25F800F8, 0x0007),
        (0x25F800F0, 0x0000)]
SMPC = 0x20100000
OREG = SMPC + 0x21

a = Sh(CARGA, big=True)
a.li(0x060FFFF0, 'r15')
for reg, val in VDP2:
    a.li(reg, 'r1')
    a.li(val, 'r0')
    a.movw_st('r0', 'r1')
a.li(D['FB'], 'r1')
a.li(VRAM, 'r2')
a.li(ALT, 'r4')
a.rot('cl')
a.mov('r2', 'r5')
a.li(LARG // 2, 'r3')
a.rot('cp')
a.movl_ldp('r1', 'r0')
a.movl_st('r0', 'r5')
a.add_i(4, 'r5')
a.dt('r3')
a.bf('cp')
a.li(PASSO, 'r0')
a.add('r0', 'r2')
a.dt('r4')
a.bf('cl')
a.bra('laco')
a.nop()
a.reserva()

a.rot('laco')
# INTBACK só com os dados dos controles
a.li(SMPC + 0x63, 'r1')                  # SF
a.rot('sf1')
a.movb_ld('r1', 'r0')
a.tst_i(1)
a.bf('sf1')
a.mov_i(1, 'r0')
a.movb_st('r0', 'r1')
a.li(SMPC + 0x01, 'r2'); a.mov_i(0x00, 'r0'); a.movb_st('r0', 'r2')      # IREG0
a.li(SMPC + 0x03, 'r2'); a.mov_i(0x08, 'r0'); a.movb_st('r0', 'r2')      # IREG1: dados dos controles
a.li(SMPC + 0x05, 'r2'); a.li(0xF0, 'r0'); a.movb_st('r0', 'r2')          # IREG2
a.li(SMPC + 0x1F, 'r2'); a.mov_i(0x10, 'r0'); a.movb_st('r0', 'r2')      # COMREG = INTBACK
a.rot('sf2')
a.movb_ld('r1', 'r0')
a.tst_i(1)
a.bf('sf2')
# percorre os OREG: porta = F1 -> id, dados; F0 = nada
a.li(OREG, 'r8')
a.li(D['VARS'], 'r9')
for p in range(2):
    a.mov_i(0, 'r3')
    a.li(D['AV_NAO'], 'r10')
    a.movb_ld('r8', 'r0'); a.extu_b('r0', 'r0'); a.add_i(2, 'r8')
    a.li(0xF1, 'r2')
    a.cmp_eq('r2', 'r0')
    a.bf(f'sem{p}')
    a.li(D['AV_OK'], 'r10')
    a.movb_ld('r8', 'r4'); a.extu_b('r4', 'r4'); a.add_i(2, 'r8')         # id: tamanho nos 4 bits de baixo
    a.movb_ld('r8', 'r0'); a.extu_b('r0', 'r0')
    a.shll8('r0')
    a.mov('r8', 'r5'); a.add_i(2, 'r5')
    a.movb_ld('r5', 'r6'); a.extu_b('r6', 'r6')
    a.or_('r6', 'r0')
    a.not_('r0', 'r3')
    a.li(0xFFF8, 'r0')
    a.and_('r0', 'r3')
    a.mov('r4', 'r0')
    a.li(0x0F, 'r2')
    a.and_('r2', 'r0')
    a.add('r0', 'r0')
    a.add('r0', 'r8')                    # pula os dados (2 endereços por byte)
    a.rot(f'sem{p}')
    a.movl_st('r3', 'r9')
    a.add_i(4, 'r9')
    ox, oy = POS[p]
    a.mov('r10', 'r4')
    a.li(fb(ox + 24, oy + 104), 'r5')
    a.li(112, 'r6')
    a.mov_i(8, 'r7')
    a.bsr('blit')
    a.nop()
    a.bra(f'c{p}')
    a.nop()
    a.reserva()
    a.rot(f'c{p}')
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
a.bra('laco')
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
programa = codigo.ljust(D.base - CARGA, b'\0') + bytes(D.b)

# IP.BIN: cabeçalho e, em 0xE00, o salto para o programa
ip = bytearray(0x1000)
ip[0x00:0x10] = b'SEGA SEGASATURN '
ip[0x10:0x20] = b'SEGA TP T-000   '
ip[0x20:0x2A] = b'T-000     '
ip[0x2A:0x30] = b'V1.000'
ip[0x30:0x38] = b'20261030'
ip[0x38:0x40] = b'CD-1/1  '
ip[0x40:0x50] = b'JTUBKAEL'.ljust(16)
ip[0x50:0x60] = b'J'.ljust(16)
ip[0x60:0xD0] = b'TESTE DE CONTROLE'.ljust(112)
struct.pack_into('>IIIIII', ip, 0xE0, len(ip), 0, 0, 0, CARGA, 0)
salto = Sh(0x06002E00, big=True)
salto.li(CARGA, 'r0')
salto.jmp('r0')
salto.nop()
salto.reserva()
salto.resolver()
ip[0xE00:0xE00 + len(salto.b)] = salto.b

# ISO 9660 mínimo: IP.BIN nos setores 0-15, PVD no 16, fim no 17, raiz no 18, programa a partir do 20
SETOR = 2048
LBA_RAIZ, LBA_PROG = 18, 20
n_prog = (len(programa) + SETOR - 1) // SETOR
total = LBA_PROG + n_prog
ambos32 = lambda v: struct.pack('<I', v) + struct.pack('>I', v)
ambos16 = lambda v: struct.pack('<H', v) + struct.pack('>H', v)


def registro(nome, lba, tamanho, pasta):
    corpo = (bytes([0]) + ambos32(lba) + ambos32(tamanho) + bytes([126, 10, 30, 0, 0, 0, 0]) +
             bytes([2 if pasta else 0, 0, 0]) + ambos16(1) + bytes([len(nome)]) + nome)
    reg = bytes([len(corpo) + 1]) + corpo
    return reg + (b'\0' if len(reg) % 2 else b'')


pvd = bytearray(SETOR)
pvd[0:7] = b'\x01CD001\x01'
pvd[8:40] = b'SEGA SEGASATURN'.ljust(32)
pvd[40:72] = b'TESTE_CONTROLE'.ljust(32)
pvd[80:88] = ambos32(total)
pvd[120:124] = ambos16(1)
pvd[124:128] = ambos16(1)
pvd[128:132] = ambos16(SETOR)
raiz = registro(b'\0', LBA_RAIZ, SETOR, True)
pvd[156:156 + len(raiz)] = raiz
pvd[881] = 1
fim = bytearray(SETOR)
fim[0:7] = b'\xffCD001\x01'
dir_raiz = bytearray(SETOR)
recs = registro(b'\0', LBA_RAIZ, SETOR, True) + registro(b'\1', LBA_RAIZ, SETOR, True) + \
    registro(b'0.BIN;1', LBA_PROG, len(programa), False)
dir_raiz[:len(recs)] = recs

iso = bytearray(ip.ljust(16 * SETOR, b'\0'))
iso += pvd + fim + dir_raiz + bytes(SETOR)
iso += programa.ljust(n_prog * SETOR, b'\0')
assert len(iso) == total * SETOR
saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle Saturn.iso'
open(saida, 'wb').write(iso)
print(f'{saida}: código {len(codigo)} bytes, imagem {len(iso)} bytes')
