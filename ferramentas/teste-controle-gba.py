#!/usr/bin/env python3
"""
Gera uma ROM de Game Boy Advance para testar o controle: desenho do GBA com os botões acendendo
e os 10 bits de KEYINPUT. Código ARM montado pelo clang (sem ligador; dados em endereço fixo).
Modo 3 (bitmap 240x160, 16 bits): a imagem é copiada para a VRAM e os botões são redesenhados
a cada quadro. O cabeçalho não leva o logotipo da Nintendo (o mGBA sem BIOS não confere).
Uso: teste-controle-gba.py [saída.gba]
"""
import struct
import sys

from PIL import Image, ImageDraw

from comum import APERTADO, BRANCO, FUNDO, Dados, caixas, montar, pixels, texto

LARG, ALT = 240, 160
CORPO, CONTORNO = (95, 75, 175), (50, 40, 100)
ESCURO, CINZA = (50, 50, 62), (185, 185, 195)

BOTOES = ['A', 'B', 'SELECT', 'START', 'DIR', 'ESQ', 'CIMA', 'BAIXO', 'R', 'L']   # bits 0..9


def tela(apertado=None):
    cor = lambda nome, normal: APERTADO if apertado == nome else normal
    img = Image.new('RGB', (LARG, ALT), FUNDO)
    d = ImageDraw.Draw(img)
    texto(img, 32, 2, 'TESTE DE CONTROLE  GBA')
    d.rounded_rectangle((16, 12, 72, 30), 7, fill=cor('L', CINZA))
    d.rounded_rectangle((168, 12, 224, 30), 7, fill=cor('R', CINZA))
    d.rounded_rectangle((12, 22, 228, 112), 30, fill=CORPO, outline=CONTORNO)
    d.rounded_rectangle((70, 28, 170, 96), 6, fill=(40, 40, 52))
    d.rectangle((80, 36, 160, 88), fill=(120, 140, 110))
    texto(img, 108, 58, 'GBA', (40, 50, 40))
    # direcional (centro 44,58)
    d.rectangle((40, 54, 48, 62), fill=ESCURO)
    d.rectangle((40, 43, 48, 53), fill=cor('CIMA', ESCURO))
    d.rectangle((40, 63, 48, 73), fill=cor('BAIXO', ESCURO))
    d.rectangle((29, 54, 39, 62), fill=cor('ESQ', ESCURO))
    d.rectangle((49, 54, 59, 62), fill=cor('DIR', ESCURO))
    # Start e Select embaixo do direcional
    d.rounded_rectangle((30, 84, 46, 89), 2, fill=cor('START', ESCURO))
    d.rounded_rectangle((30, 96, 46, 101), 2, fill=cor('SELECT', ESCURO))
    texto(img, 50, 82, 'START', (215, 215, 230))
    texto(img, 50, 94, 'SELECT', (215, 215, 230))
    # B e A
    d.ellipse((176, 62, 194, 80), fill=cor('B', CINZA))
    d.ellipse((198, 44, 216, 62), fill=cor('A', CINZA))
    texto(img, 182, 67, 'B', ESCURO)
    texto(img, 204, 49, 'A', ESCURO)
    texto(img, 192, 13, 'R', ESCURO)
    texto(img, 40, 13, 'L', ESCURO)
    # legenda dos bits (9 a 0), 16 px por bit
    for i, c in enumerate(['L', 'R', 'v', '^', '<', '>', 'ST', 'SE', 'B', 'A']):
        texto(img, 40 + i * 16 + (4 if len(c) == 1 else 0), 124, c)
    texto(img, 0, 136, 'BITS')
    return img


def bgr555(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


base = tela()
cx = caixas(tela, BOTOES, (0, 12, LARG, 114))
D = Dados(0x08010000)
D.add('FB', pixels(base, 0, 0, LARG, ALT, bgr555, '<H'))
glifos = Image.new('RGB', (16, 8), FUNDO)
texto(glifos, 0, 0, '01')
D.add('GLIFOS', pixels(glifos, 0, 0, 8, 8, bgr555, '<H') + pixels(glifos, 8, 0, 8, 8, bgr555, '<H'))
regs = b''
for bit, nome in enumerate(BOTOES):
    x, y, w, h, img = cx[nome]
    n = D.add('N_' + nome, pixels(base, x, y, w, h, bgr555, '<H'))
    p = D.add('P_' + nome, pixels(img, x, y, w, h, bgr555, '<H'))
    regs += struct.pack('<6I', 1 << bit, n, p, 0x06000000 + (y * LARG + x) * 2, w, h)
D.add('REGS', regs)
FIM_REGS = D['REGS'] + len(regs)
BITS_DST = 0x06000000 + (136 * LARG + 40 + 4) * 2

asm = f'''
.arm
.text
inicio:
  ldr r0, =0x04000000
  ldr r1, =0x0403
  strh r1, [r0]
  ldr r0, ={D['FB']:#x}
  ldr r1, =0x06000000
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
  cmp r1, #160
  bhs v1
v2:
  ldrh r1, [r0]
  cmp r1, #160
  blo v2
  ldr r0, =0x04000130
  ldrh r4, [r0]
  mvn r4, r4
  ldr r1, =0x3FF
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
  mov r7, r4, lsl #22
  mov r8, #10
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
codigo = montar(asm, ['--target=arm-none-eabi', '-march=armv4t', '-marm'])
assert 0xC0 + len(codigo) <= 0x10000, len(codigo)

rom = bytearray(0x10000)
struct.pack_into('<I', rom, 0, 0xEA000000 | ((0xC0 - 8) // 4))   # b inicio
rom[0xA0:0xAC] = b'TESTE CTRL  '
rom[0xAC:0xB0] = b'TCTL'
rom[0xB0:0xB2] = b'00'
rom[0xB2] = 0x96
rom[0xBD] = (-(sum(rom[0xA0:0xBD]) + 0x19)) & 0xFF
rom[0xC0:0xC0 + len(codigo)] = codigo
rom += D.b
while len(rom) % 0x1000:
    rom.append(0)

saida = sys.argv[1] if len(sys.argv) > 1 else 'Teste de Controle GBA.gba'
open(saida, 'wb').write(rom)
print(f'{saida}: código {len(codigo)} bytes, ROM {len(rom)} bytes')
