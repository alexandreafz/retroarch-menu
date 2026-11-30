#!/usr/bin/env python3
"""Gera src/traducao_en.inc a partir de i18n/en.tsv e confere se falta alguma tradução.

Cada linha do .tsv: texto em português <TAB> texto em inglês, os dois escritos como
no código C++ (\\n, \\t e \\" ficam como estão). Linhas vazias e com # são ignoradas.
Os textos do código são os de T("…") e N_("…") (literais seguidos são juntados).
"""
import pathlib
import re
import sys

raiz = pathlib.Path(__file__).resolve().parent.parent
pares = {}
for n, l in enumerate((raiz / "i18n" / "en.tsv").read_text(encoding="utf-8").splitlines(), 1):
    if not l.strip() or l.startswith("#"):
        continue
    pt, en = l.split("\t")
    pares[pt] = en

LIT = r'"(?:[^"\\]|\\.)*"'
usados = set()
for f in sorted((raiz / "src").glob("*.cpp")):
    codigo = f.read_text(encoding="utf-8")
    for m in re.finditer(r'\b(?:T|N_)\(\s*((?:' + LIT + r'\s*)+)', codigo):
        usados.add("".join(x[1:-1] for x in re.findall(LIT, m.group(1))))

faltam = sorted(usados - pares.keys())
sobram = sorted(pares.keys() - usados)
for t in faltam:
    print("FALTA:", t, file=sys.stderr)
for t in sobram:
    print("SOBRA:", t, file=sys.stderr)

linhas = [f'    {{"{pt}", "{en}"}},' for pt, en in sorted(pares.items())]
(raiz / "src" / "traducao_en.inc").write_text(
    "// gerado por tools/gerar_traducao.py a partir de i18n/en.tsv - não editar\n"
    "const Par PARES[] = {\n" + "\n".join(linhas) + "\n};\n", encoding="utf-8")
print(f"{len(linhas)} traduções; {len(usados)} textos no código; faltam {len(faltam)}")
sys.exit(1 if faltam else 0)
