"""Partes comuns dos geradores de ROM de teste de controle."""
import gzip
import os
import struct
import subprocess
import tempfile

from PIL import Image

FUNDO = (16, 24, 56)
BRANCO = (255, 255, 255)
APERTADO = (64, 255, 64)
AMARELO = (230, 190, 20)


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
SETAS = {'^': '↑', 'v': '↓', '<': '←', '>': '→'}


def texto(img, x, y, s, cor=BRANCO):
    px = img.load()
    for i, c in enumerate(s):
        g = FONTE[SETAS.get(c, c)]
        for yy in range(8):
            for xx in range(8):
                if (g[yy] >> (7 - xx)) & 1:
                    px[x + i * 8 + xx, y + yy] = cor


def caixas(tela, nomes, regiao):
    """Para cada botão, a caixa (x, y, l, a) onde a tela com ele apertado difere da normal,
    procurando só dentro de regiao (x0, y0, x1, y1). Confere que as caixas não se sobrepõem."""
    base = tela().load()
    out = {}
    for nome in nomes:
        img = tela(nome)
        p = img.load()
        x0, y0, x1, y1 = regiao
        xs = [x for y in range(y0, y1) for x in range(x0, x1) if p[x, y] != base[x, y]]
        ys = [y for y in range(y0, y1) for x in range(x0, x1) if p[x, y] != base[x, y]]
        assert xs, f'{nome} não muda nada na tela'
        out[nome] = (min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1, img)
    lista = list(out.items())
    for i, (n1, c1) in enumerate(lista):
        for n2, c2 in lista[i + 1:]:
            sobre = not (c1[0] + c1[2] <= c2[0] or c2[0] + c2[2] <= c1[0] or
                         c1[1] + c1[3] <= c2[1] or c2[1] + c2[3] <= c1[1])
            assert not sobre, f'caixas de {n1} e {n2} se sobrepõem'
    return out


def pixels(img, x0, y0, w, h, conv, fmt):
    px = img.load()
    return b''.join(struct.pack(fmt, conv(px[x, y])) for y in range(y0, y0 + h) for x in range(x0, x0 + w))


def montar(fonte, alvo):
    """Monta com o clang (sem ligador) e devolve o .text; não pode sobrar relocação nele."""
    with tempfile.TemporaryDirectory() as d:
        s, o = os.path.join(d, 'p.s'), os.path.join(d, 'p.o')
        open(s, 'w').write(fonte)
        subprocess.run(['clang', *alvo, '-c', s, '-o', o], check=True)
        elf = open(o, 'rb').read()
    end = '<' if elf[5] == 1 else '>'
    shoff, = struct.unpack_from(end + 'I', elf, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from(end + 'HHH', elf, 0x2E)
    secs = [struct.unpack_from(end + 'IIIIIIIIII', elf, shoff + i * shentsize) for i in range(shnum)]
    strtab = secs[shstrndx]
    nome = lambda s: elf[strtab[4] + s[0]:elf.index(b'\0', strtab[4] + s[0])].decode()
    texto_ = None
    for s in secs:
        assert nome(s) not in ('.rel.text', '.rela.text'), 'sobrou relocação no código'
        if nome(s) == '.text':
            texto_ = elf[s[4]:s[4] + s[5]]
    return texto_


class Dados:
    """Bloco de dados num endereço fixo; add() devolve o endereço."""
    def __init__(self, base):
        self.base = base
        self.b = bytearray()
        self.simb = {}

    def add(self, nome, b, alinhar=4):
        while len(self.b) % alinhar:
            self.b.append(0)
        self.simb[nome] = self.base + len(self.b)
        self.b.extend(b)
        return self.simb[nome]

    def __getitem__(self, nome):
        return self.simb[nome]
