"""
Converte uma imagem (PNG, JPG...) em um arquivo .h que vai dentro do firmware.

Uso:
    py tools/converter_logo.py imagens/obdsp2.png     -> src/padrao/obdsp2.h (array "obdsp2")

- A imagem e redimensionada para caber em MAX x MAX pixels (padrao 180),
  mantendo a proporcao, e centralizada num quadrado preto de MAX x MAX.
  Assim todas as logos ficam do mesmo tamanho na abertura.
- Partes transparentes viram preto (o fundo da tela).
- Gera <pasta>/<nome>.h com o array em RGB565 (16 bits por pixel, formato da tela).

Precisa do Pillow:  py -m pip install --user pillow
"""
import argparse
import re
from pathlib import Path

from PIL import Image

RAIZ = Path(__file__).resolve().parent.parent


def para_rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("imagem", help="arquivo de imagem de entrada")
    p.add_argument("--nome", default="obdsp2", help="nome do array e do arquivo .h (padrao: obdsp2)")
    p.add_argument("--max", type=int, default=180, help="lado do quadrado em pixels (padrao 180, max 240)")
    p.add_argument("--pasta", default="src/padrao", help="pasta de saida (padrao: src/padrao)")
    args = p.parse_args()

    if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", args.nome):
        raise SystemExit("--nome precisa ser um nome valido de C (letras, numeros e _)")
    if not 16 <= args.max <= 240:
        raise SystemExit("--max precisa estar entre 16 e 240")

    img = Image.open(args.imagem).convert("RGBA")
    img.thumbnail((args.max, args.max), Image.LANCZOS)

    quadro = Image.new("RGBA", (args.max, args.max), (0, 0, 0, 255))
    quadro.alpha_composite(img, ((args.max - img.width) // 2, (args.max - img.height) // 2))
    img = quadro.convert("RGB")
    w, h = img.size

    pixels = [para_rgb565(*img.getpixel((x, y))) for y in range(h) for x in range(w)]

    linhas = []
    for i in range(0, len(pixels), 12):
        linhas.append("  " + ", ".join(f"0x{v:04X}" for v in pixels[i:i + 12]) + ",")

    n = args.nome
    pasta = RAIZ / args.pasta
    pasta.mkdir(parents=True, exist_ok=True)
    saida = pasta / f"{n}.h"
    conteudo = (
        "// Gerado por tools/converter_logo.py - nao edite a mao.\n"
        f"// Origem: {Path(args.imagem).name}  ({w}x{h}, {w * h * 2} bytes)\n"
        "#pragma once\n"
        "#include <Arduino.h>\n\n"
        f"const uint16_t {n.upper()}_W = {w};\n"
        f"const uint16_t {n.upper()}_H = {h};\n\n"
        f"const uint16_t {n}[] PROGMEM = {{\n"
        + "\n".join(linhas)
        + "\n};\n"
    )
    saida.write_text(conteudo, encoding="utf-8")
    print(f"OK: {saida}  ({w}x{h}, {w * h * 2 / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
