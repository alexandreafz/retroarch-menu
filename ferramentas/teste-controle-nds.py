#!/usr/bin/env python3
"""
Gera uma ROM de Nintendo DS para testar o controle: desenho do DS com os botões acendendo,
os 12 bits (KEYINPUT + X/Y) e se a tela de baixo está sendo tocada.
ARM9: desenha na tela de cima (modo "VRAM display", banco A). ARM7: copia REG_KEYXY (X, Y e toque,
que só o ARM7 lê) para a RAM principal. Código ARM montado pelo clang, sem ligador.
O cabeçalho não leva o logotipo da Nintendo (o melonDS com boot direto não confere).
Uso: teste-controle-nds.py [saída.nds]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, montar, pixels, texto

LARG, ALT = 256, 192
CORPO, CONTORNO = (200, 200, 210), (90, 90, 100)
ESCURO, CINZA = (60, 60, 70), (150, 150, 160)
COMPART = 0x02FFFC00          # onde o ARM7 deixa o REG_KEYXY

# bits da palavra montada pelo ARM9: KEYINPUT (0-9), X (10), Y (11), toque (12)
BOTOES = ['A', 'B', 'SELECT', 'START', 'DIR', 'ESQ', 'CIMA', 'BAIXO', 'R', 'L', 'X', 'Y', 'TOQUE']


def tela(apertado=None):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 44, 2, 'TESTE DE CONTROLE  DS')
    d.rounded_rectangle((20, 12, 70, 30), 6, fill=cor('L', CINZA))
    d.rounded_rectangle((186, 12, 236, 30), 6, fill=cor('R', CINZA))
    d.rounded_rectangle((12, 24, 244, 128), 14, fill=CORPO, outline=CONTORNO)
    # tela de baixo (toque)
    d.rectangle((84, 30, 172, 116), fill=cor('TOQUE', (40, 40, 52)))
    texto(img, 104, 62, 'TOQUE', (200, 200, 210))
    texto(img, 104, 74, ' AQUI', (200, 200, 210))
    # direcional (centro 44,62)
    d.rectangle((40, 58, 48, 66), fill=ESCURO)
    d.rectangle((40, 47, 48, 57), fill=cor('CIMA', ESCURO))
    d.rectangle((40, 67, 48, 77), fill=cor('BAIXO', ESCURO))
    d.rectangle((29, 58, 39, 66), fill=cor('ESQ', ESCURO))
    d.rectangle((49, 58, 59, 66), fill=cor('DIR', ESCURO))
    # Start e Select
    d.ellipse((190, 98, 197, 105), fill=cor('START', ESCURO))
    d.ellipse((190, 110, 197, 117), fill=cor('SELECT', ESCURO))
    texto(img, 200, 98, 'ST', ESCURO)
    texto(img, 200, 110, 'SE', ESCURO)
    # A B X Y (centro 212,62)
    for nome, (x, y) in {'X': (212, 46), 'A': (228, 62), 'B': (212, 78), 'Y': (196, 62)}.items():
        d.ellipse((x - 7, y - 7, x + 7, y + 7), fill=cor(nome, ESCURO))
        texto(img, x - 3, y - 4, nome, BRANCO)
    texto(img, 42, 14, 'L', ESCURO)
    texto(img, 208, 14, 'R', ESCURO)
    # legenda dos bits (12 a 0), 16 px por bit
    for i, c in enumerate(['TQ', 'Y', 'X', 'L', 'R', 'v', '^', '<', '>', 'ST', 'SE', 'B', 'A']):
        texto(img, 40 + i * 16 + (4 if len(c) == 1 else 0), 150, c)
    texto(img, 0, 164, 'BITS')
    return img


def bgr555(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) | 0x8000


base = tela()
cx = caixas(tela, BOTOES, (0, 12, LARG, 130))
D = Dados(0x02010000)
D.add('FB', pixels(base, 0, 0, LARG, ALT, bgr555, '<H'))
glifos = Image.new('RGB', (16, 8), FUNDO)
texto(glifos, 0, 0, '01')
D.add('GLIFOS', pixels(glifos, 0, 0, 8, 8, bgr555, '<H') + pixels(glifos, 8, 0, 8, 8, bgr555, '<H'))
regs = b''
for bit, nome in enumerate(BOTOES):
    x, y, w, h, img = cx[nome]
    n = D.add('N_' + nome, pixels(base, x, y, w, h, bgr555, '<H'))
    p = D.add('P_' + nome, pixels(img, x, y, w, h, bgr555, '<H'))
    regs += struct.pack('<6I', 1 << bit, n, p, 0x06800000 + (y * LARG + x) * 2, w, h)
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)
BITS_DST = 0x06800000 + (164 * LARG + 40 + 4) * 2

arm9 = f'''
.arm
.text
inicio:
  ldr r0, =0x04000304
  ldr r1, =0x8003
  strh r1, [r0]
  ldr r0, =0x04000240
  mov r1, #0x80
  strb r1, [r0]
  ldr r0, =0x04000000
  ldr r1, =0x00020000
  str r1, [r0]
  ldr r0, ={D['FB']:#x}
  ldr r1, =0x06800000
  ldr r2, ={LARG * ALT // 2}
copia:
  ldr r3, [r0], #4
  str r3, [r1], #4
  subs r2, r2, #1
  bne copia
laco:
  ldr r0, =0x04000006
v1:
  ldrh r1, [r0]
  cmp r1, #192
  bhs v1
v2:
  ldrh r1, [r0]
  cmp r1, #192
  blo v2
  ldr r0, =0x04000130
  ldrh r4, [r0]
  ldr r0, ={COMPART:#x}
  ldrh r1, [r0]
  and r2, r1, #3
  orr r4, r4, r2, lsl #10
  and r2, r1, #0x40
  orr r4, r4, r2, lsl #6
  mvn r4, r4
  ldr r1, =0x1FFF
  and r4, r4, r1
  ldr r5, ={D['REGS']:#x}
  ldr r6, ={FIM_REGS:#x}
botao:
  ldr r1, [r5]
  tst r4, r1
  ldreq r0, [r5, #4]
  ldrne r0, [r5, #8]
  ldr r1, [r5, #12]
  ldr r2, [r5, #16]
  ldr r3, [r5, #20]
  mov lr, pc
  b blit
  add r5, r5, #24
  cmp r5, r6
  bne botao
  mov r7, r4, lsl #19
  mov r8, #13
  ldr r9, ={BITS_DST:#x}
bits:
  ldr r0, ={D['GLIFOS']:#x}
  tst r7, #0x80000000
  addne r0, r0, #128
  mov r1, r9
  mov r2, #8
  mov r3, #8
  mov lr, pc
  b blit
  mov r7, r7, lsl #1
  add r9, r9, #32
  subs r8, r8, #1
  bne bits
  b laco
blit:
  ldr r12, ={LARG * 2}
  sub r12, r12, r2, lsl #1
b1:
  mov r11, r2
b2:
  ldrh r10, [r0], #2
  strh r10, [r1], #2
  subs r11, r11, #1
  bne b2
  add r1, r1, r12
  subs r3, r3, #1
  bne b1
  bx lr
.ltorg
'''
arm7 = f'''
.arm
.text
  ldr r0, =0x04000136
  ldr r1, ={COMPART:#x}
l7:
  ldrh r2, [r0]
  strh r2, [r1]
  b l7
.ltorg
'''
c9 = montar(arm9, ['--target=arm-none-eabi', '-march=armv5te', '-marm'])
c7 = montar(arm7, ['--target=arm-none-eabi', '-march=armv4t', '-marm'])
assert len(c9) <= D.base - 0x02000000
bin9 = c9.ljust(D.base - 0x02000000, b'\0') + bytes(D.b)
while len(bin9) % 0x200:
    bin9 += b'\0'
bin7 = c7.ljust(0x200, b'\0')

OFS9 = 0x200                     # depois do cabeçalho (como os homebrew); entre 0x4000 e 0x8000 seria a 'secure area'
OFS7 = OFS9 + len(bin9)
cab = bytearray(0x200)
cab[0x00:0x0C] = b'TESTE CTRL  '
cab[0x0C:0x10] = b'####'           # código de homebrew
cab[0x10:0x12] = b'00'
cab[0x14] = 0x07                   # 16 MB… só a capacidade declarada
struct.pack_into('<IIII', cab, 0x20, OFS9, 0x02000000, 0x02000000, len(bin9))
struct.pack_into('<IIII', cab, 0x30, OFS7, 0x037F8000, 0x037F8000, len(bin7))
struct.pack_into('<II', cab, 0x60, 0x00586000, 0x001808F8)
struct.pack_into('<H', cab, 0x70, 0x051E)
struct.pack_into('<II', cab, 0x80, OFS7 + len(bin7), 0x200)


def crc16(b):
    c = 0xFFFF
    for x in b:
        c ^= x
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


struct.pack_into('<H', cab, 0x15E, crc16(cab[:0x15E]))
rom = bytes(cab) + bin9 + bin7
saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle DS.nds'
open(saida, 'wb').write(rom)
print(f'{saida}: ARM9 {len(c9)} bytes de código, ROM {len(rom)} bytes')
