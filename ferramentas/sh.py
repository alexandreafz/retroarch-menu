"""Mini-montador de SuperH (SH-2/SH-4), só as instruções que os testes de controle usam.

Uso: a = Sh(origem); a.mov_i(5, 'r1'); a.rot('laco'); a.bf('laco')...
Constantes de 32 bits: a.li(valor, 'rN') guarda o valor na próxima reserva de constantes
(a.reserva(), que tem de vir depois de um desvio incondicional e até 1020 bytes adiante).
"""
import struct


def r(nome):
    assert nome[0] == 'r'
    n = int(nome[1:])
    assert 0 <= n <= 15
    return n


class Sh:
    def __init__(self, org, big=False):
        self.org, self.b, self.rots, self.pend = org, bytearray(), {}, []
        self.consts = []            # (posição da instrução, valor) ainda sem reserva
        self.fmt = '>H' if big else '<H'
        self.fmt32 = '>I' if big else '<I'

    @property
    def pc(self):
        return self.org + len(self.b)

    def w(self, v):
        self.b += struct.pack(self.fmt, v & 0xFFFF)

    def rot(self, nome):
        assert nome not in self.rots, nome
        self.rots[nome] = self.pc

    # --- dados e constantes
    def li(self, valor, rn):
        if isinstance(valor, int) and -128 <= valor <= 127:
            self.w(0xE000 | (r(rn) << 8) | (valor & 0xFF))
            return
        self.consts.append((len(self.b), valor))
        self.w(0xD000 | (r(rn) << 8))           # mov.l @(disp,PC),Rn; disp acertado na reserva

    def reserva(self):
        if not self.consts:
            return
        while len(self.b) % 4:
            self.w(0x0009)
        for pos, valor in self.consts:
            alvo = len(self.b)
            pc = (self.org + pos + 4) & ~3
            disp = (self.org + alvo - pc) // 4
            assert 0 <= disp <= 255, f'constante longe demais ({disp})'
            v, = struct.unpack_from(self.fmt, self.b, pos)
            struct.pack_into(self.fmt, self.b, pos, v | disp)
            if isinstance(valor, str):
                self.pend.append((len(self.b), valor, 'abs32'))
                self.b += b'\0\0\0\0'
            else:
                self.b += struct.pack(self.fmt32, valor & 0xFFFFFFFF)
        self.consts = []

    # --- instruções
    def mov_i(self, imm, rn): self.w(0xE000 | (r(rn) << 8) | (imm & 0xFF))
    def mov(self, rm, rn): self.w(0x6003 | (r(rn) << 8) | (r(rm) << 4))
    def movl_ld(self, rm, rn): self.w(0x6002 | (r(rn) << 8) | (r(rm) << 4))      # mov.l @Rm,Rn
    def movw_ld(self, rm, rn): self.w(0x6001 | (r(rn) << 8) | (r(rm) << 4))
    def movb_ld(self, rm, rn): self.w(0x6000 | (r(rn) << 8) | (r(rm) << 4))
    def movl_ldp(self, rm, rn): self.w(0x6006 | (r(rn) << 8) | (r(rm) << 4))     # mov.l @Rm+,Rn
    def movw_ldp(self, rm, rn): self.w(0x6005 | (r(rn) << 8) | (r(rm) << 4))
    def movl_st(self, rm, rn): self.w(0x2002 | (r(rn) << 8) | (r(rm) << 4))      # mov.l Rm,@Rn
    def movw_st(self, rm, rn): self.w(0x2001 | (r(rn) << 8) | (r(rm) << 4))
    def movb_st(self, rm, rn): self.w(0x2000 | (r(rn) << 8) | (r(rm) << 4))

    def movl_ldd(self, disp, rm, rn):                                              # mov.l @(disp,Rm),Rn
        assert disp % 4 == 0 and 0 <= disp <= 60
        self.w(0x5000 | (r(rn) << 8) | (r(rm) << 4) | (disp // 4))

    def movl_std(self, rm, disp, rn):                                              # mov.l Rm,@(disp,Rn)
        assert disp % 4 == 0 and 0 <= disp <= 60
        self.w(0x1000 | (r(rn) << 8) | (r(rm) << 4) | (disp // 4))

    def add(self, rm, rn): self.w(0x300C | (r(rn) << 8) | (r(rm) << 4))
    def add_i(self, imm, rn):
        assert -128 <= imm <= 127
        self.w(0x7000 | (r(rn) << 8) | (imm & 0xFF))
    def sub(self, rm, rn): self.w(0x3008 | (r(rn) << 8) | (r(rm) << 4))
    def and_(self, rm, rn): self.w(0x2009 | (r(rn) << 8) | (r(rm) << 4))
    def or_(self, rm, rn): self.w(0x200B | (r(rn) << 8) | (r(rm) << 4))
    def not_(self, rm, rn): self.w(0x6007 | (r(rn) << 8) | (r(rm) << 4))
    def tst(self, rm, rn): self.w(0x2008 | (r(rn) << 8) | (r(rm) << 4))
    def tst_i(self, imm): self.w(0xC800 | (imm & 0xFF))                           # tst #imm,R0
    def cmp_eq(self, rm, rn): self.w(0x3000 | (r(rn) << 8) | (r(rm) << 4))
    def cmp_hs(self, rm, rn): self.w(0x3002 | (r(rn) << 8) | (r(rm) << 4))        # Rn >= Rm (sem sinal)
    def cmp_hi(self, rm, rn): self.w(0x3006 | (r(rn) << 8) | (r(rm) << 4))        # Rn > Rm (sem sinal)
    def cmp_eq_i(self, imm): self.w(0x8800 | (imm & 0xFF))                        # cmp/eq #imm,R0
    def dt(self, rn): self.w(0x4010 | (r(rn) << 8))
    def extu_b(self, rm, rn): self.w(0x600C | (r(rn) << 8) | (r(rm) << 4))
    def extu_w(self, rm, rn): self.w(0x600D | (r(rn) << 8) | (r(rm) << 4))
    def mul_l(self, rm, rn): self.w(0x0007 | (r(rn) << 8) | (r(rm) << 4))
    def sts_macl(self, rn): self.w(0x001A | (r(rn) << 8))
    def sts_pr(self, rn): self.w(0x002A | (r(rn) << 8))
    def lds_pr(self, rm): self.w(0x402A | (r(rm) << 8))
    def shll(self, rn): self.w(0x4000 | (r(rn) << 8))
    def shlr(self, rn): self.w(0x4001 | (r(rn) << 8))
    def shll2(self, rn): self.w(0x4008 | (r(rn) << 8))
    def shlr2(self, rn): self.w(0x4009 | (r(rn) << 8))
    def shll8(self, rn): self.w(0x4018 | (r(rn) << 8))
    def shlr8(self, rn): self.w(0x4019 | (r(rn) << 8))
    def shll16(self, rn): self.w(0x4028 | (r(rn) << 8))
    def shlr16(self, rn): self.w(0x4029 | (r(rn) << 8))
    def shar(self, rn): self.w(0x4021 | (r(rn) << 8))
    def jsr(self, rm): self.w(0x400B | (r(rm) << 8))
    def jmp(self, rm): self.w(0x402B | (r(rm) << 8))
    def rts(self): self.w(0x000B)
    def nop(self): self.w(0x0009)

    def _desvio8(self, op, alvo):
        self.pend.append((len(self.b), alvo, 'd8'))
        self.w(op)

    def bt(self, alvo): self._desvio8(0x8900, alvo)
    def bf(self, alvo): self._desvio8(0x8B00, alvo)

    def bra(self, alvo):          # tem atraso: a próxima instrução sempre executa
        self.pend.append((len(self.b), alvo, 'd12'))
        self.w(0xA000)

    def bsr(self, alvo):
        self.pend.append((len(self.b), alvo, 'd12'))
        self.w(0xB000)

    def resolver(self):
        assert not self.consts, 'constantes sem reserva'
        for pos, alvo, tipo in self.pend:
            end = self.rots[alvo]
            if tipo == 'abs32':
                struct.pack_into(self.fmt32, self.b, pos, end)
                continue
            d = (end - (self.org + pos + 4)) // 2
            v, = struct.unpack_from(self.fmt, self.b, pos)
            if tipo == 'd8':
                assert -128 <= d <= 127, f'{alvo}: desvio curto longe demais'
                v |= d & 0xFF
            else:
                assert -2048 <= d <= 2047, f'{alvo}: desvio longe demais'
                v |= d & 0xFFF
            struct.pack_into(self.fmt, self.b, pos, v)
