#!/usr/bin/env python3
"""
Gera um executável de PSP (ELF estático, carregado em 0x08900000) para testar o controle:
desenho do PSP com os botões acendendo, os bits e o analógico.
Código MIPS (little-endian) montado pelo clang, sem ligador. As funções do sistema
(sceDisplay*, sceCtrl*) entram por "stubs" que o carregador (PPSSPP) troca por syscalls,
achados pela tabela .lib.stub apontada pelo sceModuleInfo.
Uso: teste-controle-psp.py [saída.elf]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, montar, pixels, texto

LARG, ALT, PASSO = 480, 272, 512
CORPO, CONTORNO = (45, 45, 55), (20, 20, 25)
ESCURO, CINZA, CLARO = (90, 90, 105), (150, 150, 165), (210, 210, 220)
CARGA = 0x08900000
VRAM = 0x44000000          # sem cache

BOTOES = {'SELECT': 0x1, 'START': 0x8, 'CIMA': 0x10, 'DIR': 0x20, 'BAIXO': 0x40, 'ESQ': 0x80,
          'L': 0x100, 'R': 0x200, 'TRIANGULO': 0x1000, 'BOLA': 0x2000, 'XIS': 0x4000, 'QUADRADO': 0x8000}
NUB = (95, 140)             # centro do analógico


def simbolo(d, nome, cx, cy, cor):
    if nome == 'TRIANGULO':
        d.polygon([(cx, cy - 4), (cx - 4, cy + 3), (cx + 4, cy + 3)], outline=cor)
    elif nome == 'BOLA':
        d.ellipse((cx - 4, cy - 4, cx + 4, cy + 4), outline=cor)
    elif nome == 'XIS':
        d.line((cx - 4, cy - 4, cx + 4, cy + 4), fill=cor)
        d.line((cx - 4, cy + 4, cx + 4, cy - 4), fill=cor)
    else:
        d.rectangle((cx - 4, cy - 4, cx + 4, cy + 4), outline=cor)


def tela(apertado=None):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 156, 4, 'TESTE DE CONTROLE  PSP')
    d.rounded_rectangle((60, 18, 150, 36), 8, fill=cor('L', CINZA))
    d.rounded_rectangle((330, 18, 420, 36), 8, fill=cor('R', CINZA))
    texto(img, 100, 21, 'L', ESCURO)
    texto(img, 372, 21, 'R', ESCURO)
    d.rounded_rectangle((30, 28, 450, 190), 60, fill=CORPO, outline=CONTORNO)
    d.rectangle((160, 46, 320, 172), fill=(15, 15, 20))
    texto(img, 220, 104, 'PSP', (90, 90, 110))
    # direcional (centro 95,85)
    for nome, (x0, y0, x1, y1) in {'CIMA': (89, 62, 101, 78), 'BAIXO': (89, 92, 101, 108),
                                   'ESQ': (72, 79, 88, 91), 'DIR': (102, 79, 118, 91)}.items():
        d.rectangle((x0, y0, x1, y1), fill=cor(nome, ESCURO))
    d.rectangle((89, 79, 101, 91), fill=ESCURO)
    # analógico (base; a capa é desenhada pelo programa)
    d.ellipse((NUB[0] - 14, NUB[1] - 14, NUB[0] + 14, NUB[1] + 14), fill=(25, 25, 30))
    # botões da direita (centro 385,85)
    for nome, (cx, cy), sc in (('TRIANGULO', (385, 66), (40, 170, 110)), ('BOLA', (405, 85), (220, 60, 60)),
                               ('XIS', (385, 104), (80, 120, 220)), ('QUADRADO', (365, 85), (220, 110, 180))):
        d.ellipse((cx - 8, cy - 8, cx + 8, cy + 8), fill=cor(nome, ESCURO))
        simbolo(d, nome, cx, cy, sc)
    # Select e Start embaixo da tela
    d.rounded_rectangle((300, 176, 316, 182), 3, fill=cor('SELECT', CINZA))
    d.rounded_rectangle((330, 176, 346, 182), 3, fill=cor('START', CINZA))
    texto(img, 284, 194, 'SELECT', BRANCO)
    texto(img, 336, 194, 'START', BRANCO)
    # legenda dos bits e valores
    for i, c in enumerate(['Q', 'X', 'O', 'T', 'R', 'L', '<', 'v', '>', '^', 'ST', 'SE']):
        x = 96 + i * 24
        if c in ('Q', 'X', 'O', 'T'):
            simbolo(d, {'Q': 'QUADRADO', 'X': 'XIS', 'O': 'BOLA', 'T': 'TRIANGULO'}[c], x + 4, 222, BRANCO)
        else:
            texto(img, x, 218, c)
    texto(img, 40, 232, 'BITS')
    texto(img, 40, 252, 'ANALOGICO  X')
    texto(img, 176, 252, 'Y')
    return img


CELULAS = ['QUADRADO', 'XIS', 'BOLA', 'TRIANGULO', 'R', 'L', 'ESQ', 'BAIXO', 'DIR', 'CIMA', 'START', 'SELECT']
BASE_NUB = (NUB[0] - 16, NUB[1] - 16, 33, 33)


def abgr(rgb):
    r, g, b = rgb
    return 0xFF000000 | (b << 16) | (g << 8) | r


base = tela()
cx = caixas(tela, list(BOTOES), (0, 14, LARG, 200))
D = Dados(0x08910000)
D.add('FB', pixels(base, 0, 0, LARG, ALT, abgr, '<I'))
glifos = Image.new('RGB', (8 * 10, 8), FUNDO)
texto(glifos, 0, 0, '0123456789')
for i in range(10):
    D.add(f'G{i}', pixels(glifos, i * 8, 0, 8, 8, abgr, '<I'))
D.add('PAD', b'\0' * 16)
regs = b''
for nome, masc in BOTOES.items():
    x, y, w, h, img = cx[nome]
    n = D.add('N_' + nome, pixels(base, x, y, w, h, abgr, '<I'))
    p = D.add('P_' + nome, pixels(img, x, y, w, h, abgr, '<I'))
    regs += struct.pack('<6I', masc, n, p, VRAM + (y * PASSO + x) * 4, w, h)
for i, nome in enumerate(CELULAS):          # bits: "0" ou "1" em cada célula
    regs += struct.pack('<6I', BOTOES[nome], D['G0'], D['G1'], VRAM + (232 * PASSO + 96 + i * 24) * 4, 8, 8)
x, y, w, h = BASE_NUB                         # base do analógico: sempre redesenhada (máscara 0)
regs += struct.pack('<6I', 0, D.add('NUB', pixels(base, x, y, w, h, abgr, '<I')), 0, VRAM + (y * PASSO + x) * 4, w, h)
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)

# importações: (biblioteca, [(nome, nid)])
IMPORTS = [
    ('sceDisplay', [('sceDisplaySetMode', 0x0E20F177), ('sceDisplaySetFrameBuf', 0x289D82FE),
                    ('sceDisplayWaitVblankStart', 0x984C27E7)]),
    ('sceCtrl', [('sceCtrlSetSamplingCycle', 0x6A2774F3), ('sceCtrlSetSamplingMode', 0x1F4011E6),
                 ('sceCtrlReadBufferPositive', 0x1F803938)]),
]

cx_nub = BASE_NUB[0] + 16 - 4
cy_nub = BASE_NUB[1] + 16 - 4
asm = ['.set noat', '.set noreorder', '.text', 'inicio:']
e = asm.append


def chama(nome):
    e(f'  bal {nome}')
    e('  nop')


e('  move $a0, $zero'); e('  li $a1, 480'); e('  li $a2, 272'); chama('sceDisplaySetMode')
e('  li $a0, 0x04000000'); e(f'  li $a1, {PASSO}'); e('  li $a2, 3'); e('  li $a3, 1'); chama('sceDisplaySetFrameBuf')
e('  move $a0, $zero'); chama('sceCtrlSetSamplingCycle')
e('  li $a0, 1'); chama('sceCtrlSetSamplingMode')
# copia a imagem (linhas de 480 px num passo de 512)
e(f'  li $s0, {D["FB"]:#x}')
e(f'  li $s1, {VRAM:#x}')
e(f'  li $s2, {ALT}')
e('cl: li $t0, 480')
e('  move $t1, $s1')
e('cp: lw $t2, 0($s0)')
e('  addiu $s0, $s0, 4')
e('  sw $t2, 0($t1)')
e('  addiu $t0, $t0, -1')
e('  bnez $t0, cp')
e('  addiu $t1, $t1, 4')
e(f'  addiu $s1, $s1, {PASSO * 4}')
e('  addiu $s2, $s2, -1')
e('  bnez $s2, cl')
e('  nop')
e('laco:')
chama('sceDisplayWaitVblankStart')
e(f'  li $a0, {D["PAD"]:#x}'); e('  li $a1, 1'); chama('sceCtrlReadBufferPositive')
e(f'  li $t0, {D["PAD"]:#x}')
e('  lw $s4, 4($t0)')          # botões
e('  lbu $s5, 8($t0)')         # X
e('  lbu $s6, 9($t0)')         # Y
e(f'  li $s0, {D["REGS"]:#x}')
e(f'  li $s1, {FIM_REGS:#x}')
e('bt: lw $t0, 0($s0)')
e('  lw $a0, 4($s0)')
e('  and $t0, $t0, $s4')
e('  beqz $t0, bt2')
e('  nop')
e('  lw $a0, 8($s0)')
e('bt2: lw $a1, 12($s0)')
e('  lw $a2, 16($s0)')
e('  lw $a3, 20($s0)')
chama('blit')
e('  addiu $s0, $s0, 24')
e('  bne $s0, $s1, bt')
e('  nop')
# capa do analógico: (valor-128)/16, para não sair da base
e('  addiu $t0, $s5, -128')
e('  sra $t0, $t0, 4')
e(f'  addiu $t0, $t0, {cx_nub}')
e('  addiu $t1, $s6, -128')
e('  sra $t1, $t1, 4')
e(f'  addiu $t1, $t1, {cy_nub}')
e(f'  li $t2, {PASSO * 4}')
e('  mult $t1, $t2')
e('  mflo $t1')
e('  sll $t0, $t0, 2')
e('  addu $t1, $t1, $t0')
e(f'  li $t0, {VRAM:#x}')
e('  addu $t1, $t1, $t0')
e(f'  li $t3, {abgr(CLARO):#x}')
e('  li $t4, 9')
e('ny: li $t5, 9')
e('  move $t6, $t1')
e('nx: sw $t3, 0($t6)')
e('  addiu $t5, $t5, -1')
e('  bnez $t5, nx')
e('  addiu $t6, $t6, 4')
e('  addiu $t4, $t4, -1')
e(f'  bnez $t4, ny')
e(f'  addiu $t1, $t1, {PASSO * 4}')
# números X e Y (3 dígitos)
for k, (reg, nx) in enumerate((('$s5', 144), ('$s6', 192))):
    e(f'  move $s7, {reg}')
    e(f'  li $s3, {VRAM + (252 * PASSO + nx) * 4:#x}')
    for passo, div in enumerate((100, 10)):
        e('  move $a0, $zero')
        e(f'd{k}{passo}: sltiu $t1, $s7, {div}')
        e(f'  bnez $t1, e{k}{passo}')
        e('  nop')
        e(f'  addiu $s7, $s7, -{div}')
        e(f'  b d{k}{passo}')
        e('  addiu $a0, $a0, 1')
        e(f'e{k}{passo}:')
        chama('digito')
    e('  move $a0, $s7')
    chama('digito')
e('  b laco')
e('  nop')
# digito: $a0 = 0..9 em $s3 (avança 8 px); guarda $ra em $v1
e('digito:')
e('  move $v1, $ra')
e('  sll $a0, $a0, 8')
e(f'  li $t0, {D["G0"]:#x}')
e('  addu $a0, $a0, $t0')
e('  move $a1, $s3')
e('  li $a2, 8')
e('  li $a3, 8')
chama('blit')
e('  addiu $s3, $s3, 32')
e('  jr $v1')
e('  nop')
# blit: $a0 origem, $a1 destino, $a2 largura, $a3 altura (pixels de 32 bits)
e('blit:')
e(f'  li $t8, {PASSO * 4}')
e('  sll $t9, $a2, 2')
e('  subu $t8, $t8, $t9')
e('b1: move $t9, $a2')
e('b2: lw $v0, 0($a0)')
e('  addiu $a0, $a0, 4')
e('  sw $v0, 0($a1)')
e('  addiu $t9, $t9, -1')
e('  bnez $t9, b2')
e('  addiu $a1, $a1, 4')
e('  addiu $a3, $a3, -1')
e('  bnez $a3, b1')
e('  addu $a1, $a1, $t8')
e('  jr $ra')
e('  nop')
# stubs: o carregador troca por "jr $ra; syscall"
e('.p2align 2')
e('stubs:')
for _, funcs in IMPORTS:
    for nome, _ in funcs:
        e(f'{nome}:')
        e('  jr $ra')
        e('  nop')

codigo = montar('\n'.join(asm) + '\n', ['--target=mipsel-unknown-elf', '-march=mips2', '-mabi=32',
                                         '-mno-abicalls', '-fno-pic'])
n_stubs = sum(len(f) for _, f in IMPORTS)
STUBS = CARGA + len(codigo) - n_stubs * 8
assert CARGA + len(codigo) <= D.base

# tabelas de importação e sceModuleInfo
nomes_lib = {lib: D.add('LIB_' + lib, lib.encode() + b'\0') for lib, _ in IMPORTS}
ents = b''
st = STUBS
for lib, funcs in IMPORTS:
    nids = D.add('NID_' + lib, b''.join(struct.pack('<I', n) for _, n in funcs))
    ents += struct.pack('<IHHBBHII', nomes_lib[lib], 0x0000, 0x4001, 5, 0, len(funcs), nids, st)
    st += len(funcs) * 8
libstub = D.add('LIBSTUB', ents)
D.add('LIBENT', b'')
modinfo = D.add('MODINFO', struct.pack('<HH28sIIIII', 0x0000, 0x0101, b'TesteControle', 0,
                                       D['LIBENT'], D['LIBENT'], libstub, libstub + len(ents)))

carga = codigo.ljust(D.base - CARGA, b'\0') + bytes(D.b)

# ELF: um segmento PT_LOAD e as seções .text, .rodata.sceModuleInfo, .lib.stub e .shstrtab
shstr = b'\0.text\0.rodata.sceModuleInfo\0.lib.stub\0.shstrtab\0'
o_text, o_mi, o_ls, o_sh = 1, 7, 30, 40
OFS = 0x100
fim_carga = OFS + len(carga)
shoff = (fim_carga + len(shstr) + 3) & ~3
cab = struct.pack('<4sBBBB8sHHIIIIIHHHHHH', b'\x7fELF', 1, 1, 1, 0, b'\0' * 8, 2, 8, 1, CARGA, 0x34, shoff,
                  0x10A23001, 0x34, 0x20, 1, 0x28, 5, 4)
ph = struct.pack('<IIIIIIII', 1, OFS, CARGA, CARGA, len(carga), len(carga), 7, 0x10)


def sh(nome, tipo, flags, addr, off, size, align):
    return struct.pack('<IIIIIIIIII', nome, tipo, flags, addr, off, size, 0, 0, align, 0)


secoes = (sh(0, 0, 0, 0, 0, 0, 0) +
          sh(o_text, 1, 6, CARGA, OFS, len(codigo), 4) +
          sh(o_mi, 1, 2, modinfo, OFS + modinfo - CARGA, 52, 4) +
          sh(o_ls, 1, 2, libstub, OFS + libstub - CARGA, len(ents), 4) +
          sh(o_sh, 3, 0, 0, fim_carga, len(shstr), 1))
elf = bytearray(cab + ph)
elf += b'\0' * (OFS - len(elf))
elf += carga + shstr
elf += b'\0' * (shoff - len(elf))
elf += secoes

saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle PSP.elf'
open(saida, 'wb').write(elf)
print(f'{saida}: código {len(codigo)} bytes, ELF {len(elf)} bytes')
