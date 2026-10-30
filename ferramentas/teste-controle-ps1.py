#!/usr/bin/env python3
"""
Gera um executável de PlayStation (PS-X EXE) para testar os controles 1 e 2: desenho do controle
com os botões acendendo, os 16 bits, os analógicos (se o controle for analógico) e o tipo do controle.
Código MIPS (little-endian) montado pelo clang, sem ligador; dados em endereço fixo.
A imagem vai para a VRAM pela GPU (GP0 A0).
Os controles são lidos direto pela SIO0 (sem a BIOS), o que vale também com a BIOS emulada (HLE).
Uso: teste-controle-ps1.py [saída.exe]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, montar, pixels, texto

LARG, ALT = 320, 240
SIO = False   # True: lê direto pela SIO0 em vez da BIOS
CORPO, CONTORNO = (175, 175, 185), (60, 60, 70)
ESCURO, CINZA = (70, 70, 80), (130, 130, 140)
POS = [(2, 24), (162, 24)]

BOTOES = ['SELECT', 'L3', 'R3', 'START', 'CIMA', 'DIR', 'BAIXO', 'ESQ',
          'L2', 'R2', 'L1', 'R1', 'TRIANGULO', 'BOLA', 'XIS', 'QUADRADO']   # bits 0..15

MINI = {
    'R': ['110', '101', '110', '101', '101'], 'L': ['100', '100', '100', '100', '111'],
    'S': ['111', '100', '111', '001', '111'], 'T': ['111', '010', '010', '010', '010'],
    'E': ['111', '100', '110', '100', '111'], '1': ['010', '110', '010', '010', '111'],
    '2': ['110', '001', '010', '100', '111'], '3': ['110', '001', '010', '001', '110'],
}


def mini(img, x, y, s, cor=BRANCO):
    px = img.load()
    for k, ch in enumerate(s):
        for yy, linha in enumerate(MINI[ch]):
            for xx, b in enumerate(linha):
                if b == '1':
                    px[x + k * 4 + xx, y + yy] = cor


def simbolo(d, nome, cx, cy, cor):
    if nome == 'TRIANGULO':
        d.polygon([(cx, cy - 3), (cx - 3, cy + 2), (cx + 3, cy + 2)], outline=cor)
    elif nome == 'BOLA':
        d.ellipse((cx - 3, cy - 3, cx + 3, cy + 3), outline=cor)
    elif nome == 'XIS':
        d.line((cx - 3, cy - 3, cx + 3, cy + 3), fill=cor)
        d.line((cx - 3, cy + 3, cx + 3, cy - 3), fill=cor)
    else:
        d.rectangle((cx - 3, cy - 3, cx + 3, cy + 3), outline=cor)


def controle(img, d, ox, oy, apertado):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    o = lambda *xy: [(ox + xy[i], oy + xy[i + 1]) for i in range(0, len(xy), 2)]
    d.rounded_rectangle(o(16, 0, 50, 6), 3, fill=cor('L2', CINZA))
    d.rounded_rectangle(o(16, 8, 50, 14), 3, fill=cor('L1', CINZA))
    d.rounded_rectangle(o(106, 0, 140, 6), 3, fill=cor('R2', CINZA))
    d.rounded_rectangle(o(106, 8, 140, 14), 3, fill=cor('R1', CINZA))
    for x0, x1 in ((4, 50), (106, 152)):         # pegadores
        d.polygon(o(x0, 40, x1, 40, x1 - 6, 92, x0 + 6, 92), fill=CORPO, outline=CONTORNO)
        d.ellipse(o(x0 + 6, 84, x1 - 6, 100), fill=CORPO, outline=CONTORNO)
    d.rounded_rectangle(o(2, 16, 154, 66), 20, fill=CORPO, outline=CONTORNO)
    d.rectangle(o(6, 50, 49, 66), fill=CORPO)
    d.rectangle(o(107, 50, 150, 66), fill=CORPO)
    # direcional (centro 28,38)
    d.rectangle(o(24, 34, 32, 42), fill=ESCURO)
    d.rectangle(o(24, 25, 32, 33), fill=cor('CIMA', ESCURO))
    d.rectangle(o(24, 43, 32, 51), fill=cor('BAIXO', ESCURO))
    d.rectangle(o(15, 34, 23, 42), fill=cor('ESQ', ESCURO))
    d.rectangle(o(33, 34, 41, 42), fill=cor('DIR', ESCURO))
    # Select e Start
    d.rounded_rectangle(o(58, 34, 70, 39), 2, fill=cor('SELECT', ESCURO))
    d.polygon(o(86, 33, 86, 40, 97, 36), fill=cor('START', ESCURO))
    # botões da direita (centro 128,38)
    for nome, (cx, cy), simb in (('TRIANGULO', (128, 25), (40, 170, 110)), ('BOLA', (142, 38), (220, 60, 60)),
                                 ('XIS', (128, 51), (80, 120, 220)), ('QUADRADO', (114, 38), (220, 110, 180))):
        d.ellipse(o(cx - 6, cy - 6, cx + 6, cy + 6), fill=cor(nome, ESCURO))
        simbolo(d, nome, ox + cx, oy + cy, simb)
    # bases dos analógicos (a capa é desenhada pelo programa)
    for nome, cx in (('L3', 52), ('R3', 104)):
        d.ellipse(o(cx - 12, 60, cx + 12, 84), fill=cor(nome, ESCURO))


LEGENDA = ['Q', 'X', 'O', 'T', 'R1', 'L1', 'R2', 'L2', '<', 'v', '>', '^', 'ST', 'R3', 'L3', 'SE']   # bits 15..0


def tela(apertado=None):
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 64, 2, 'TESTE DE CONTROLE  PS1')
    for j, (ox, oy) in enumerate(POS):
        texto(img, ox + 38, oy - 10, f'CONTROLE {j + 1}')
        controle(img, d, ox, oy + 2, apertado[1] if apertado and apertado[0] == j else None)
        lx, ly = ox + 14, oy + 124
        for i, c in enumerate(LEGENDA):
            x = lx + i * 8
            if c in ('Q', 'X', 'O', 'T'):
                simbolo(d, {'Q': 'QUADRADO', 'X': 'XIS', 'O': 'BOLA', 'T': 'TRIANGULO'}[c], x + 3, ly + 3, BRANCO)
            elif len(c) == 2 and c[0] in MINI:
                mini(img, x, ly + 1, c)
            else:
                texto(img, x, ly, c)
        texto(img, ox + 2, oy + 160, 'L')
        texto(img, ox + 82, oy + 160, 'R')
    return img


def bgr15(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


base = tela()
cx = {}
for j in range(2):
    ox, oy = POS[j]
    for nome, caixa in caixas(lambda ap=None, j=j: tela((j, ap) if ap else None), BOTOES,
                              (ox, oy, ox + 158, oy + 106)).items():
        cx[(j, nome)] = caixa

D = Dados(0x80030000)
D.add('FB', pixels(base, 0, 0, LARG, ALT, bgr15, '<H'))
glifos = Image.new('RGB', (8 * 11, 8), FUNDO)
texto(glifos, 0, 0, '0123456789 ')
D.add('GLIFOS', b''.join(pixels(glifos, i * 8, 0, 8, 8, bgr15, '<H') for i in range(11)))
avisos = Image.new('RGB', (112, 24), FUNDO)
texto(avisos, 0, 0, '   DIGITAL    ', (120, 255, 120))
texto(avisos, 0, 8, '  ANALOGICO   ', (120, 255, 120))
texto(avisos, 0, 16, ' SEM CONTROLE ', (255, 120, 120))
for i, nome in enumerate(('AV_DIG', 'AV_ANA', 'AV_NAO')):
    D.add(nome, pixels(avisos, 0, i * 8, 112, 8, bgr15, '<H'))
D.add('PAD', b'\xff' * 0x44)            # dois buffers de 0x22 bytes
D.add('VARS', b'\0' * 32)
regs = b''
for (j, nome), (x, y, w, h, img) in cx.items():
    n = D.add(f'N_{j}_{nome}', pixels(base, x, y, w, h, bgr15, '<H'))
    p = D.add(f'P_{j}_{nome}', pixels(img, x, y, w, h, bgr15, '<H'))
    regs += struct.pack('<6I', D['VARS'] + j * 4, 1 << BOTOES.index(nome), n, p, x | (y << 16), w | (h << 16))
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)
# bases dos analógicos (sem a capa) para redesenhar antes da capa
ANALOG = {}
for j in range(2):
    for nome in ('L3', 'R3'):
        x, y, w, h, _ = cx[(j, nome)]
        ANALOG[(j, nome)] = (x, y, w, h)

asm = []
e = asm.append
e('.set noat')
e('.text')
e('inicio:')
e('  li $sp, 0x801FFF00')
e('  li $s7, 0x1F801810')       # GP0; GP1 = 4($s7)
for cmd in (0x00000000, 0x03000000, 0x08000001, 0x06C60260, 0x07040010, 0x05000000):
    e(f'  li $t0, {cmd:#x}')
    e('  sw $t0, 4($s7)')
for cmd in (0xE1000400, 0xE3000000, 0xE4000000 | (239 << 10) | 319, 0xE5000000, 0xE6000000):
    e('  bal pronto')
    e(f'  li $t0, {cmd:#x}')
    e('  sw $t0, 0($s7)')
e(f'  li $a0, {D["FB"]:#x}')
e('  move $a1, $zero')
e(f'  li $a2, {LARG | (ALT << 16):#x}')
e('  bal envia')
# controles pela BIOS: InitPad(buf1, 0x22, buf2, 0x22), StartPad, ChangeClearPad(1), ExitCriticalSection
e(f'  li $a0, {D["PAD"]:#x}')
e('  li $a1, 0x22')
e(f'  li $a2, {D["PAD"] + 0x22:#x}')
e('  li $a3, 0x22')
e('  li $t1, 0x12')
e('  li $t2, 0xB0')
e('  jalr $t2')
e('  li $t1, 0x13')
e('  li $t2, 0xB0')
e('  jalr $t2')
e('  li $a0, 1')
e('  li $t1, 0x5B')
e('  li $t2, 0xB0')
e('  jalr $t2')
e('  li $a0, 2')
e('  syscall')

e('laco:')
for j in range(2):
    ox, oy = POS[j]
    pad = D['PAD'] + j * 0x22
    var = D['VARS'] + j * 4
    if SIO:
        e(f'  li $a0, {j}')
        e(f'  li $a1, {pad:#x}')
        e('  bal lepad')
    e(f'  li $s0, {pad:#x}')
    e(f'  li $s1, {var:#x}')
    e('  lbu $t0, 0($s0)')            # 0 = respondeu
    e('  lbu $t1, 1($s0)')            # 0x41 digital, 0x73 analógico
    e('  move $t2, $zero')
    e(f'  li $a0, {D["AV_NAO"]:#x}')
    e(f'  bnez $t0, st{j}')
    e('  lbu $t2, 2($s0)')
    e('  lbu $t3, 3($s0)')
    e('  sll $t3, $t3, 8')
    e('  or $t2, $t2, $t3')
    e('  nor $t2, $t2, $zero')
    e('  andi $t2, $t2, 0xFFFF')
    e(f'  li $a0, {D["AV_DIG"]:#x}')
    e('  li $t3, 0x73')
    e(f'  bne $t1, $t3, st{j}')
    e(f'  li $a0, {D["AV_ANA"]:#x}')
    e(f'st{j}:')
    e('  sw $t2, 0($s1)')
    # analógicos: 128 (centro) se não for analógico
    e('  li $t4, 0x80808080')
    e(f'  bne $t1, $t3, an{j}')
    e(f'  bnez $t0, an{j}')
    e('  lbu $t4, 4($s0)')            # RX
    e('  lbu $t5, 5($s0)')
    e('  sll $t5, $t5, 8')
    e('  or $t4, $t4, $t5')
    e('  lbu $t5, 6($s0)')
    e('  sll $t5, $t5, 16')
    e('  or $t4, $t4, $t5')
    e('  lbu $t5, 7($s0)')
    e('  sll $t5, $t5, 24')
    e('  or $t4, $t4, $t5')
    e(f'an{j}:')
    e('  sw $t4, 8($s1)')             # VARS+8+4j: RX RY LX LY
    e(f'  li $a1, {(ox + 22) | ((oy + 112) << 16):#x}')
    e(f'  li $a2, {112 | (8 << 16):#x}')
    e('  bal envia')

e(f'  li $s0, {D["REGS"]:#x}')
e(f'  li $s1, {FIM_REGS:#x}')
e('bt: lw $t0, 0($s0)')
e('  lw $t0, 0($t0)')
e('  lw $t1, 4($s0)')
e('  and $t0, $t0, $t1')
e('  lw $a0, 8($s0)')
e('  beqz $t0, bt2')
e('  lw $a0, 12($s0)')
e('bt2: lw $a1, 16($s0)')
e('  lw $a2, 20($s0)')
e('  bal envia')
e('  addiu $s0, $s0, 24')
e('  bne $s0, $s1, bt')

for j in range(2):
    ox, oy = POS[j]
    var = D['VARS'] + j * 4
    # bits 15..0
    e(f'  li $t0, {var:#x}')
    e('  lw $s2, 0($t0)')
    e('  sll $s2, $s2, 16')
    e('  li $s3, 16')
    e(f'  li $s4, {(ox + 14) | ((oy + 134) << 16):#x}')
    e(f'bits{j}: srl $t0, $s2, 31')
    e('  sll $t0, $t0, 7')
    e(f'  li $a0, {D["GLIFOS"]:#x}')
    e('  addu $a0, $a0, $t0')
    e('  move $a1, $s4')
    e(f'  li $a2, {8 | (8 << 16):#x}')
    e('  bal envia')
    e('  sll $s2, $s2, 1')
    e('  addiu $s4, $s4, 8')
    e('  addiu $s3, $s3, -1')
    e(f'  bnez $s3, bits{j}')
    # capas dos analógicos: (valor-128)/16 a partir do centro da base
    for nome, (dx_byte, dy_byte) in (('L3', (2, 3)), ('R3', (0, 1))):
        x, y, w, h = ANALOG[(j, nome)]
        e(f'  li $t0, {var + 8:#x}')
        e(f'  lbu $t1, {dx_byte}($t0)')
        e(f'  lbu $t2, {dy_byte}($t0)')
        e('  addiu $t1, $t1, -128')
        e('  addiu $t2, $t2, -128')
        e('  sra $t1, $t1, 4')
        e('  sra $t2, $t2, 4')
        e(f'  addiu $t1, $t1, {x + w // 2 - 3}')
        e(f'  addiu $t2, $t2, {y + h // 2 - 3}')
        e('  sll $t2, $t2, 16')
        e('  or $s5, $t1, $t2')
        e('  bal pronto')
        r, g, b = (225, 225, 235)
        e(f'  li $t0, {0x60000000 | (b << 16) | (g << 8) | r:#x}')
        e('  sw $t0, 0($s7)')
        e('  sw $s5, 0($s7)')
        e(f'  li $t0, {6 | (6 << 16):#x}')
        e('  sw $t0, 0($s7)')
    # números: LX LY em (ox+14), RX RY em (ox+94); 3 dígitos cada
    for k, (byte, nx) in enumerate(((2, ox + 14), (3, ox + 46), (0, ox + 94), (1, ox + 126))):
        rot = f'n{j}{k}'
        e(f'  li $t0, {var + 8:#x}')
        e(f'  lbu $s6, {byte}($t0)')
        e(f'  li $s4, {nx | ((oy + 160) << 16):#x}')
        for passo, div in enumerate((100, 10)):
            e('  move $t0, $zero')
            e(f'{rot}d{passo}: sltiu $t1, $s6, {div}')
            e(f'  bnez $t1, {rot}e{passo}')
            e(f'  addiu $s6, $s6, -{div}')
            e('  addiu $t0, $t0, 1')
            e(f'  b {rot}d{passo}')
            e(f'{rot}e{passo}:')
            e('  bal glifo')
        e('  move $t0, $s6')
        e('  bal glifo')
e('  b laco')

# lepad: lê o controle da porta $a0 (0/1) pela SIO0 para o buffer $a1:
# status (0 = respondeu, FF = nada), id, botões (2 bytes, 0 = apertado), RX RY LX LY
e('lepad:')
e('  move $v1, $ra')
e('  li $t0, 0x1F801040')
e('  li $t1, 0x40')
e('  sh $t1, 0xA($t0)')           # reinicia a SIO
e('  li $t1, 0x0D')
e('  sh $t1, 8($t0)')
e('  li $t1, 0x88')
e('  sh $t1, 0xE($t0)')
e('  sll $t2, $a0, 13')
e('  ori $t2, $t2, 0x1003')
e('  sh $t2, 0xA($t0)')
e('  bal espera')
e('  li $t5, 0xFF')
e('  sb $t5, 0($a1)')
e('  li $a2, 0x01')
e('  bal troca')
e('  li $a2, 0x42')
e('  bal troca')
e('  sb $v0, 1($a1)')
e('  li $t5, 0xFF')
e('  beq $v0, $t5, lp_fim')
e('  sb $zero, 0($a1)')
e('  move $a2, $zero')
e('  bal troca')
e('  li $t6, 2')
e('lp_b: move $a2, $zero')
e('  bal troca')
e('  addu $t7, $a1, $t6')
e('  sb $v0, 0($t7)')
e('  addiu $t6, $t6, 1')
e('  sltiu $t7, $t6, 8')
e('  bnez $t7, lp_b')
e('lp_fim:')
e('  sh $zero, 0xA($t0)')
e('  bal espera')
e('  move $ra, $v1')
e('  jr $ra')
# troca: manda $a2, devolve o byte recebido em $v0 (FF se não vier nada)
e('troca:')
e('  move $t9, $ra')
e('  li $t3, 20000')
e('tr1: lhu $t1, 4($t0)')
e('  andi $t1, $t1, 1')
e('  bnez $t1, tr1b')
e('  addiu $t3, $t3, -1')
e('  bnez $t3, tr1')
e('tr1b:')
e('  sb $a2, 0($t0)')
e('  li $t3, 20000')
e('  li $v0, 0xFF')
e('tr2: lhu $t1, 4($t0)')
e('  andi $t1, $t1, 2')
e('  bnez $t1, tr3')
e('  addiu $t3, $t3, -1')
e('  bnez $t3, tr2')
e('  b tr4')
e('tr3: lbu $v0, 0($t0)')
e('  lhu $t1, 0xA($t0)')
e('  ori $t1, $t1, 0x10')            # confirma (ACK) para o próximo byte
e('  sh $t1, 0xA($t0)')
e('tr4: bal espera')
e('  move $ra, $t9')
e('  jr $ra')
# espera: uma pausa curta entre os bytes
e('espera:')
e('  li $t8, 1000')
e('es1: addiu $t8, $t8, -1')
e('  bnez $t8, es1')
e('  jr $ra')
# glifo: $t0 = índice, $s4 = x|y<<16 (avança 8 px)
e('glifo:')
e('  move $s3, $ra')
e('  sll $t0, $t0, 7')
e(f'  li $a0, {D["GLIFOS"]:#x}')
e('  addu $a0, $a0, $t0')
e('  move $a1, $s4')
e(f'  li $a2, {8 | (8 << 16):#x}')
e('  bal envia')
e('  addiu $s4, $s4, 8')
e('  jr $s3')
# pronto: espera a GPU aceitar um comando (GPUSTAT bit 26)
e('pronto:')
e('  lw $t9, 4($s7)')
e('  li $t8, 0x04000000')
e('  and $t9, $t9, $t8')
e('  beqz $t9, pronto')
e('  jr $ra')
# envia: $a0 origem, $a1 = x | y<<16, $a2 = l | a<<16 (CPU -> VRAM)
e('envia:')
e('  move $v1, $ra')
e('  bal pronto')
e('  move $ra, $v1')
e('  li $t0, 0xA0000000')
e('  sw $t0, 0($s7)')
e('  sw $a1, 0($s7)')
e('  sw $a2, 0($s7)')
e('  andi $t1, $a2, 0xFFFF')
e('  srl $t2, $a2, 16')
e('  multu $t1, $t2')
e('  mflo $t1')
e('  addiu $t1, $t1, 1')
e('  srl $t1, $t1, 1')
e('en1: lw $t2, 0($a0)')
e('  sw $t2, 0($s7)')
e('  addiu $a0, $a0, 4')
e('  addiu $t1, $t1, -1')
e('  bnez $t1, en1')
e('  jr $ra')

# o R3000 tem atraso de carga: a instrução logo depois de um lw/lb/lh ainda vê o valor antigo
# do registrador, e o montador do clang não põe o nop sozinho
def com_atraso(linhas):
    out = []
    for l in linhas:
        out.append(l)
        instr = l.split(':')[-1].split()
        if instr and instr[0] in ('lw', 'lb', 'lbu', 'lh', 'lhu'):
            out.append('  nop')
    return out


codigo = montar('\n'.join(com_atraso(asm)) + '\n', ['--target=mipsel-unknown-elf', '-march=mips1', '-mabi=32',
                                         '-mno-abicalls', '-fno-pic'])
CARGA = 0x80010000
assert CARGA + len(codigo) <= D.base, len(codigo)
corpo = codigo.ljust(D.base - CARGA, b'\0') + bytes(D.b)
while len(corpo) % 2048:
    corpo += b'\0'
cab = bytearray(2048)
cab[0:8] = b'PS-X EXE'
struct.pack_into('<IIII', cab, 0x10, CARGA, 0, CARGA, len(corpo))
struct.pack_into('<II', cab, 0x30, 0x801FFF00, 0)
regiao = b'Sony Computer Entertainment Inc. for North America area'
cab[0x4C:0x4C + len(regiao)] = regiao
saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle PS1.exe'
open(saida, 'wb').write(cab + corpo)
print(f'{saida}: código {len(codigo)} bytes, total {len(cab) + len(corpo)} bytes, {len(cx)} botões')
