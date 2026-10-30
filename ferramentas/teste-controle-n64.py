#!/usr/bin/env python3
"""
Gera uma ROM de Nintendo 64 (.z64) para testar os controles 1 e 2: desenho do controle com os
botões acendendo, a posição do analógico, os 16 bits dos botões e os valores X/Y do analógico.

O código é MIPS montado pelo clang (--target=mips-unknown-elf, só o montador; sem ligador).
Nada é relocado: os dados ficam num endereço fixo (DADOS) e os desvios são relativos ao PC.
Boot: a IPL3 é nossa (copia o programa do cartucho para a RDRAM e pula para ele); não usa a da Nintendo.
O desenho é feito pela CPU direto no framebuffer (sem RDP).
Uso: teste-controle-n64.py [saída.z64]
"""
import gzip
import os
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw

# ---------------------------------------------------------------- fonte 8x8 (console do Linux)

def ler_fonte(caminho='/usr/share/consolefonts/Lat15-VGA8.psf.gz'):
    dados = gzip.open(caminho).read()
    assert dados[:2] == b'\x36\x04', 'esperava PSF1'
    modo, altura = dados[2], dados[3]
    n = 512 if modo & 1 else 256
    glifos = [dados[4 + i * altura:4 + (i + 1) * altura] for i in range(n)]
    mapa = {}
    p = 4 + n * altura
    for g in range(n):
        while modo & 2:
            (u,) = struct.unpack_from('<H', dados, p)
            p += 2
            if u == 0xFFFF:
                break
            if u != 0xFFFE:
                mapa.setdefault(chr(u), g)
    return {c: glifos[g] for c, g in mapa.items()}


FONTE = ler_fonte()


def texto(img, x, y, s, cor):
    px = img.load()
    for i, c in enumerate(s):
        g = FONTE[c]
        for yy in range(8):
            for xx in range(8):
                if (g[yy] >> (7 - xx)) & 1:
                    px[x + i * 8 + xx, y + yy] = cor

# ---------------------------------------------------------------- tela

LARG, ALT = 320, 240
FUNDO = (16, 24, 56)
BRANCO = (255, 255, 255)
CORPO = (165, 165, 175)
ESCURO = (70, 70, 80)
CONTORNO = (50, 50, 60)
APERTADO = (64, 255, 64)
CAPA = (215, 215, 225)


def controle(d, ox, oy, apertado=None):
    """Desenha o controle em (ox, oy), 156x118. apertado: nome do botão a pintar como apertado."""
    def cor(nome, normal):
        return APERTADO if apertado == nome else normal

    o = lambda pts: [(ox + x, oy + y) for x, y in pts]
    # gatilhos L e R (em cima)
    d.rounded_rectangle(o([(12, 0), (56, 9)]), 4, fill=cor('L', ESCURO))
    d.rounded_rectangle(o([(100, 0), (144, 9)]), 4, fill=cor('R', ESCURO))
    # corpo: barra de cima + três pontas
    d.rounded_rectangle(o([(4, 12), (152, 62)]), 22, fill=CORPO, outline=CONTORNO)
    for (x0, x1, xb0, xb1, yb) in ((6, 44, 12, 38, 112), (56, 100, 64, 92, 104), (112, 150, 118, 144, 112)):
        d.polygon(o([(x0, 50), (x1, 50), (xb1, yb - 6), (xb0, yb - 6)]), fill=CORPO, outline=CONTORNO)
        d.ellipse(o([(xb0, yb - 14), (xb1, yb)]), fill=CORPO, outline=CONTORNO)
        d.polygon(o([(x0 + 1, 48), (x1 - 1, 48), (xb1 - 1, yb - 7), (xb0 + 1, yb - 7)]), fill=CORPO)
    d.rectangle(o([(6, 40), (150, 56)]), fill=CORPO)
    # direcional (centro 32,36)
    d.rectangle(o([(27, 31), (37, 41)]), fill=ESCURO)
    d.rectangle(o([(27, 20), (37, 30)]), fill=cor('CIMA', ESCURO))
    d.rectangle(o([(27, 42), (37, 52)]), fill=cor('BAIXO', ESCURO))
    d.rectangle(o([(16, 31), (26, 41)]), fill=cor('ESQ', ESCURO))
    d.rectangle(o([(38, 31), (48, 41)]), fill=cor('DIR', ESCURO))
    # Start (centro 78,32)
    d.ellipse(o([(73, 27), (83, 37)]), fill=cor('START', (200, 30, 40)))
    # analógico: só a base; a capa é desenhada pelo programa
    d.regular_polygon((ox + 78, oy + 66, 14), 8, rotation=22.5, fill=ESCURO)
    # Z (atrás, no meio): mostrado na ponta do meio
    d.rounded_rectangle(o([(70, 86), (86, 96)]), 3, fill=cor('Z', ESCURO))
    # B e A
    d.ellipse(o([(104, 38), (118, 52)]), fill=cor('B', (20, 150, 70)))
    d.ellipse(o([(120, 54), (136, 70)]), fill=cor('A', (40, 80, 210)))
    # C (amarelos, losango centrado em 136,28)
    for nome, (cx, cy) in {'C_CIMA': (136, 19), 'C_BAIXO': (136, 37), 'C_ESQ': (127, 28), 'C_DIR': (145, 28)}.items():
        d.ellipse(o([(cx - 4, cy - 4), (cx + 4, cy + 4)]), fill=cor(nome, (230, 190, 20)))


def letras(img, ox, oy):
    texto(img, ox + 30, oy + 1, 'L', BRANCO)
    texto(img, ox + 118, oy + 1, 'R', BRANCO)
    texto(img, ox + 74, oy + 87, 'Z', BRANCO)
    texto(img, ox + 107, oy + 41, 'B', BRANCO)
    texto(img, ox + 124, oy + 58, 'A', BRANCO)


BOTOES = ['A', 'B', 'Z', 'START', 'CIMA', 'BAIXO', 'ESQ', 'DIR', 'L', 'R', 'C_CIMA', 'C_BAIXO', 'C_ESQ', 'C_DIR']
# bits na palavra de 16 bits da resposta do controle (byte 0 em cima)
MASCARA = {'A': 0x8000, 'B': 0x4000, 'Z': 0x2000, 'START': 0x1000, 'CIMA': 0x0800, 'BAIXO': 0x0400,
           'ESQ': 0x0200, 'DIR': 0x0100, 'L': 0x0020, 'R': 0x0010,
           'C_CIMA': 0x0008, 'C_BAIXO': 0x0004, 'C_ESQ': 0x0002, 'C_DIR': 0x0001}

POS = [(2, 26), (162, 26)]   # canto de cada controle


def tela(apertado=None):
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 72, 4, 'TESTE DE CONTROLE  N64', BRANCO)
    for j, (ox, oy) in enumerate(POS):
        texto(img, ox + 38, oy - 10, f'CONTROLE {j + 1}', BRANCO)
        controle(d, ox, oy + 6, apertado)
        letras(img, ox, oy + 6)
        # legenda dos bits: A B Z S ^ v < > - - L R e as setas amarelas dos C
        lx, ly = ox + 14, oy + 146
        for i, c in enumerate('ABZS^v<>--LR^v<>'):
            texto(img, lx + i * 8, ly, {'^': '↑', 'v': '↓', '<': '←', '>': '→'}.get(c, c),
                  (230, 190, 20) if i >= 12 else BRANCO)
        texto(img, ox + 14, oy + 186, 'X', BRANCO)
        texto(img, ox + 86, oy + 186, 'Y', BRANCO)
    return img


def rgba5551(rgb):
    r, g, b = rgb
    return ((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | 1


def bloco(img, x0, y0, w, h):
    px = img.load()
    return b''.join(struct.pack('>H', rgba5551(px[x, y])) for y in range(y0, y0 + h) for x in range(x0, x0 + w))


base = tela()
for c in '↑↓←→':
    assert c in FONTE, c

# caixas dos botões: onde a imagem com o botão apertado difere da normal
caixas = {}
for nome in BOTOES:
    dif = Image.new('L', (LARG, ALT))
    a, b = base.load(), tela(nome).load()
    dp = dif.load()
    for y in range(ALT):
        for x in range(LARG):
            if a[x, y] != b[x, y]:
                dp[x, y] = 255
    caixa = dif.crop((0, 0, LARG // 2, ALT)).getbbox()    # do controle 1; o 2 é igual, deslocado
    x0, y0, x1, y1 = caixa
    x0 -= x0 % 2                                          # largura par não é exigida, mas fica arrumado
    caixas[nome] = (x0, y0, x1 - x0, y1 - y0, tela(nome))
lista = list(caixas.items())
for i, (n1, c1) in enumerate(lista):
    for n2, c2 in lista[i + 1:]:
        sobre = not (c1[0] + c1[2] <= c2[0] or c2[0] + c2[2] <= c1[0] or c1[1] + c1[3] <= c2[1] or c2[1] + c2[3] <= c1[1])
        assert not sobre, f'caixas de {n1} e {n2} se sobrepõem'

# ---------------------------------------------------------------- dados (endereço fixo)

DADOS = 0xA0010000            # KSEG1 (sem cache); o programa começa em 0x80000400 e tem de caber antes
FIS = lambda end: end & 0x1FFFFFFF
dados = bytearray()
simb = {}


def add(nome, b, alinhar=8):
    while len(dados) % alinhar:
        dados.append(0)
    simb[nome] = DADOS + len(dados)
    dados.extend(b)


add('FB', bloco(base, 0, 0, LARG, ALT), 64)
cmd = b''.join(b'\xff\x01\x04\x01\xff\xff\xff\xff' for _ in range(4)) + b'\xfe' + b'\0' * 30 + b'\x01'
assert len(cmd) == 64
add('CMD', cmd, 64)
add('SIBUF', b'\0' * 64, 64)
add('VARS', b'\0' * 16)

# glifos 0-9 + - e espaço, brancos no fundo (8x8)
glifos = Image.new('RGB', (8 * 13, 8), FUNDO)
texto(glifos, 0, 0, '0123456789+- ', BRANCO)
add('GLIFOS', b''.join(bloco(glifos, i * 8, 0, 8, 8) for i in range(13)))
G_MAIS, G_MENOS = 10, 11

# avisos de conexão (14 caracteres)
avisos = Image.new('RGB', (8 * 14, 16), FUNDO)
texto(avisos, 0, 0, '  CONECTADO   ', (120, 255, 120))
texto(avisos, 0, 8, ' SEM CONTROLE ', (255, 120, 120))
add('AV_OK', bloco(avisos, 0, 0, 112, 8))
add('AV_NAO', bloco(avisos, 0, 8, 112, 8))

# base do analógico (sem a capa)
BASE_AN = (POS[0][0] + 78 - 20, POS[0][1] + 6 + 66 - 20, 40, 40)   # a capa anda até ±16+4 px
add('ANALOG', bloco(base, *BASE_AN))

registros = []
for nome, (x0, y0, w, h, img) in caixas.items():
    add('N_' + nome, bloco(base, x0, y0, w, h))
    add('P_' + nome, bloco(img, x0, y0, w, h))
    for j in range(2):
        dx = POS[j][0] - POS[0][0]
        dst = simb['FB'] + ((y0) * LARG + x0 + dx) * 2
        registros.append((simb['VARS'] + j * 4, MASCARA[nome], simb['N_' + nome], simb['P_' + nome], dst, w, h))
add('REGS', b''.join(struct.pack('>7I', *r) for r in registros))
simb['REGS_FIM'] = simb['REGS'] + len(registros) * 28


def fb(x, y):
    return simb['FB'] + (y * LARG + x) * 2

# ---------------------------------------------------------------- programa

asm = []
e = asm.append
e('.set noat')
e('.text')
e('inicio:')
e('  li $sp, 0xA0380000')
# VI: NTSC 320x240, 16 bits
vi = [0x0000320E, FIS(simb['FB']), 320, 2, 0, 0x03E52239, 0x0000020D, 0x00000C15, 0x0C150C15,
      0x006C02EC, 0x002501FF, 0x000E0204, 0x00000200, 0x00000400]
e('  li $t0, 0xA4400000')
for i, v in enumerate(vi):
    e(f'  li $t1, {v:#x}')
    e(f'  sw $t1, {i * 4}($t0)')

e('laco:')
# espera o fim do quadro (linha 0x1E0 em diante, depois a volta)
e('  li $t0, 0xA4400010')
e('q1: lw $t1, 0($t0)')
e('  sltiu $t2, $t1, 0x1E0')
e('  bnez $t2, q1')
e('q2: lw $t1, 0($t0)')
e('  sltiu $t2, $t1, 0x1E0')
e('  beqz $t2, q2')

# lê os controles pela PIF
e(f'  li $t0, {simb["SIBUF"]:#x}')
e(f'  li $t1, {simb["CMD"]:#x}')
e('  li $t3, 16')
e('cp: lw $t4, 0($t1)')
e('  sw $t4, 0($t0)')
e('  addiu $t0, $t0, 4')
e('  addiu $t1, $t1, 4')
e('  addiu $t3, $t3, -1')
e('  bnez $t3, cp')
e('  li $t2, 0xA4800000')
# espera cada DMA pelo aviso de fim no MI (bit SI), que vale também em emulador sem o bit de ocupado
e('  li $t5, 0xA4300008')
for k, (reg_pif, nome) in enumerate(((0x10, 'escreve'), (0x04, 'le'))):
    e('  sw $zero, 0x18($t2)')
    e(f'  li $t3, {FIS(simb["SIBUF"]):#x}')
    e('  sw $t3, 0($t2)')
    e('  li $t3, 0x1FC007C0')
    e(f'  sw $t3, {reg_pif}($t2)')
    e(f'si{k}: lw $t3, 0($t5)')
    e('  andi $t3, $t3, 2')
    e(f'  beqz $t3, si{k}')
e('  sw $zero, 0x18($t2)')

# por controle: palavra dos botões em VARS (0 se não há controle) e o aviso
for j in range(2):
    e(f'  li $s0, {simb["SIBUF"] + j * 8:#x}')
    e('  lbu $t0, 2($s0)')
    e('  andi $t0, $t0, 0xC0')
    e('  move $t1, $zero')
    e(f'  li $a0, {simb["AV_NAO"]:#x}')
    e(f'  bnez $t0, sem{j}')
    e('  lhu $t1, 4($s0)')
    e(f'  li $a0, {simb["AV_OK"]:#x}')
    e(f'sem{j}:')
    e(f'  li $t2, {simb["VARS"] + j * 4:#x}')
    e('  sw $t1, 0($t2)')
    e(f'  sw $t0, 8($t2)')     # VARS+8+4j: diferente de 0 = sem controle
    ox, oy = POS[j]
    e(f'  li $a1, {fb(ox + 22, oy + 132):#x}')
    e('  li $a2, 112')
    e('  li $a3, 8')
    e('  bal blit')

# botões
e(f'  li $s0, {simb["REGS"]:#x}')
e(f'  li $s1, {simb["REGS_FIM"]:#x}')
e('bt: lw $t0, 0($s0)')
e('  lw $t0, 0($t0)')
e('  lw $t1, 4($s0)')
e('  and $t0, $t0, $t1')
e('  lw $a0, 8($s0)')
e('  beqz $t0, bt2')
e('  lw $a0, 12($s0)')
e('bt2: lw $a1, 16($s0)')
e('  lw $a2, 20($s0)')
e('  lw $a3, 24($s0)')
e('  bal blit')
e('  addiu $s0, $s0, 28')
e('  bne $s0, $s1, bt')

# bits, analógico e números
for j in range(2):
    ox, oy = POS[j]
    e(f'  li $t0, {simb["VARS"] + j * 4:#x}')
    e('  lw $s2, 0($t0)')
    e('  li $s3, 16')
    e(f'  li $s4, {fb(ox + 14, oy + 156):#x}')
    e(f'bits{j}: srl $t0, $s2, 15')
    e('  andi $t0, $t0, 1')
    e('  sll $t0, $t0, 7')
    e(f'  li $a0, {simb["GLIFOS"]:#x}')
    e('  addu $a0, $a0, $t0')
    e('  move $a1, $s4')
    e('  li $a2, 8')
    e('  li $a3, 8')
    e('  bal blit')
    e('  sll $s2, $s2, 1')
    e('  addiu $s4, $s4, 16')
    e('  addiu $s3, $s3, -1')
    e(f'  bnez $s3, bits{j}')
    # base do analógico e a capa deslocada (X/8, -Y/8)
    bx, by = BASE_AN[0] + ox - POS[0][0], BASE_AN[1]
    e(f'  li $a0, {simb["ANALOG"]:#x}')
    e(f'  li $a1, {fb(bx, by):#x}')
    e('  li $a2, 40')
    e('  li $a3, 40')
    e('  bal blit')
    e(f'  li $s0, {simb["SIBUF"] + j * 8:#x}')
    e(f'  li $t0, {simb["VARS"] + 8 + j * 4:#x}')
    e('  lw $t0, 0($t0)')
    e('  move $s5, $zero')
    e('  move $s6, $zero')
    e(f'  bnez $t0, semx{j}')
    e('  lb $s5, 6($s0)')
    e('  lb $s6, 7($s0)')
    e(f'semx{j}:')
    e('  sra $t0, $s5, 3')
    e('  sra $t1, $s6, 3')
    e('  subu $t1, $zero, $t1')
    # topo-esquerda da capa: centro (bx+20, by+20) - 4
    e(f'  addiu $t0, $t0, {bx + 20 - 4}')
    e(f'  addiu $t1, $t1, {by + 20 - 4}')
    e(f'  li $t2, {LARG * 2}')
    e('  multu $t1, $t2')
    e('  mflo $t1')
    e('  sll $t0, $t0, 1')
    e('  addu $t1, $t1, $t0')
    e(f'  li $t0, {simb["FB"]:#x}')
    e('  addu $t1, $t1, $t0')
    e(f'  li $t3, {rgba5551(CAPA):#x}')
    e('  li $t4, 9')
    e(f'capy{j}: li $t5, 9')
    e('  move $t6, $t1')
    e(f'capx{j}: sh $t3, 0($t6)')
    e('  addiu $t6, $t6, 2')
    e('  addiu $t5, $t5, -1')
    e(f'  bnez $t5, capx{j}')
    e(f'  addiu $t1, $t1, {LARG * 2}')
    e('  addiu $t4, $t4, -1')
    e(f'  bnez $t4, capy{j}')
    # números: X em (ox+30), Y em (ox+102)
    for k, (reg, nx) in enumerate((('$s5', ox + 30), ('$s6', ox + 102))):
        rot = f'n{j}{k}'
        e(f'  move $s7, {reg}')
        e(f'  li $s4, {fb(nx, oy + 186):#x}')
        e(f'  li $t0, {G_MAIS}')
        e(f'  bgez $s7, {rot}p')
        e('  subu $s7, $zero, $s7')
        e(f'  li $t0, {G_MENOS}')
        e(f'{rot}p:')
        e('  bal glifo')
        for passo, div in enumerate((100, 10)):
            e('  move $t0, $zero')
            e(f'{rot}d{passo}: sltiu $t1, $s7, {div}')
            e(f'  bnez $t1, {rot}e{passo}')
            e(f'  addiu $s7, $s7, -{div}')
            e('  addiu $t0, $t0, 1')
            e(f'  b {rot}d{passo}')
            e(f'{rot}e{passo}:')
            e('  bal glifo')
        e('  move $t0, $s7')
        e('  bal glifo')
e('  b laco')

# glifo: $t0 = índice, $s4 = destino (avança 16 bytes). Chama blit (guarda $ra em $s3).
e('glifo:')
e('  move $s3, $ra')
e('  sll $t0, $t0, 7')
e(f'  li $a0, {simb["GLIFOS"]:#x}')
e('  addu $a0, $a0, $t0')
e('  move $a1, $s4')
e('  li $a2, 8')
e('  li $a3, 8')
e('  bal blit')
e('  addiu $s4, $s4, 16')
e('  jr $s3')

# blit: $a0 origem, $a1 destino no framebuffer, $a2 largura (px), $a3 altura
e('blit:')
e(f'  li $t8, {LARG * 2}')
e('  sll $t9, $a2, 1')
e('  subu $t8, $t8, $t9')
e('bl1: move $t9, $a2')
e('bl2: lhu $v0, 0($a0)')
e('  sh $v0, 0($a1)')
e('  addiu $a0, $a0, 2')
e('  addiu $a1, $a1, 2')
e('  addiu $t9, $t9, -1')
e('  bnez $t9, bl2')
e('  addu $a1, $a1, $t8')
e('  addiu $a3, $a3, -1')
e('  bnez $a3, bl1')
e('  jr $ra')


def montar(fonte):
    with tempfile.TemporaryDirectory() as d:
        s, o = os.path.join(d, 'p.s'), os.path.join(d, 'p.o')
        open(s, 'w').write(fonte)
        subprocess.run(['clang', '--target=mips-unknown-elf', '-march=mips3', '-mabi=32', '-mno-abicalls',
                        '-fno-pic', '-c', s, '-o', o], check=True)
        elf = open(o, 'rb').read()
    # ELF32 big-endian: acha .text e confere que não sobrou relocação
    shoff, = struct.unpack_from('>I', elf, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('>HHH', elf, 0x2E)
    secs = [struct.unpack_from('>IIIIIIIIII', elf, shoff + i * shentsize) for i in range(shnum)]
    strtab = secs[shstrndx]
    nome = lambda s: elf[strtab[4] + s[0]:elf.index(b'\0', strtab[4] + s[0])].decode()
    texto_ = None
    for s in secs:
        if nome(s).startswith('.rel'):
            assert not nome(s).endswith('.text'), 'sobrou relocação no código'
        if nome(s) == '.text':
            texto_ = elf[s[4]:s[4] + s[5]]
    return texto_


codigo = montar('\n'.join(asm) + '\n')
LIMITE = FIS(DADOS) - 0x400
assert len(codigo) <= LIMITE, f'código grande demais: {len(codigo)}'
carga = codigo.ljust(LIMITE, b'\0') + bytes(dados)
while len(carga) % 8:
    carga += b'\0'

# IPL3 (roda na DMEM do RSP em 0xA4000040): termina o boot da PIF, copia a carga para 0x400 e pula
ipl3 = montar(f'''
.set noat
.text
  li $t0, 0xBFC007FC
  li $t1, 8
  sw $t1, 0($t0)
  li $t0, 0xA4600000
w1: lw $t1, 0x10($t0)
  andi $t1, $t1, 3
  bnez $t1, w1
  li $t1, 0x400
  sw $t1, 0($t0)
  li $t1, 0x10001000
  sw $t1, 4($t0)
  li $t1, {len(carga) - 1:#x}
  sw $t1, 0xC($t0)
w2: lw $t1, 0x10($t0)
  andi $t1, $t1, 3
  bnez $t1, w2
  li $t0, 0x80000400
  jr $t0
''')
assert len(ipl3) <= 0xFC0

# ---------------------------------------------------------------- cabeçalho

cab = bytearray(0x40)
struct.pack_into('>IIII', cab, 0, 0x80371240, 0x0000000F, 0x80000400, 0x0000144C)
cab[0x20:0x34] = b'TESTE CONTROLE N64'.ljust(20)
cab[0x3B] = ord('N')
cab[0x3C:0x3E] = b'TC'
cab[0x3E] = ord('E')
rom = cab + ipl3.ljust(0xFC0, b'\0') + carga
# CRC do cabeçalho (algoritmo do CIC-6102, semente 0xF8CA4DDC) sobre 1 MB a partir de 0x1000
dados_crc = (rom[0x1000:] + b'\0' * 0x100000)[:0x100000]
t1 = t2 = t3 = t4 = t5 = t6 = 0xF8CA4DDC
M = 0xFFFFFFFF
for i in range(0, 0x100000, 4):
    d, = struct.unpack_from('>I', dados_crc, i)
    if (t6 + d) & M < t6:
        t4 = (t4 + 1) & M
    t6 = (t6 + d) & M
    t3 ^= d
    r = ((d << (d & 0x1F)) | (d >> (32 - (d & 0x1F)))) & M if d & 0x1F else d
    t5 = (t5 + r) & M
    t2 = t2 ^ r if t2 > d else t2 ^ (t6 ^ d)
    t1 = (t1 + (t5 ^ d)) & M
struct.pack_into('>II', rom, 0x10, t6 ^ t4 ^ t3, t5 ^ t2 ^ t1)
while len(rom) % 0x100000:      # 1 MB, 2 MB…
    rom += b'\0'

saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle N64.z64'
open(saida, 'wb').write(rom)
print(f'{saida}: código {len(codigo)} bytes, dados {len(dados)} bytes, {len(registros)} registros de botão')
