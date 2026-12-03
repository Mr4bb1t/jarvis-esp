#!/usr/bin/env python3
"""Gera src/splash_image.h a partir da arte da pasta.

Tema claro/minimalista: fundo branco e traco preto.
"""

from __future__ import annotations

import sys
from pathlib import Path

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent.parent
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "167940258.jpeg"
OUT = ROOT / "src" / "splash_image.h"

W, H = 240, 320


def load_art() -> Image.Image:
    art = Image.open(SRC).convert("RGB")
    gray = ImageOps.grayscale(art)

    # Recorta o conteudo (o fundo original e preto).
    mask = gray.point(lambda p: 255 if p > 12 else 0)
    bbox = mask.getbbox()
    if bbox:
        gray = gray.crop(bbox)

    # A arte original e branca sobre preto; inverte para preto sobre branco.
    art = ImageOps.invert(gray)
    art = ImageOps.autocontrast(art, cutoff=1)

    max_w, max_h = W - 8, H - 40
    scale = min(max_w / art.width, max_h / art.height)
    return art.resize(
        (max(1, int(art.width * scale)), max(1, int(art.height * scale))),
        Image.LANCZOS,
    )


def build() -> Image.Image:
    canvas = Image.new("RGB", (W, H), (255, 255, 255))
    art = load_art().convert("RGB")
    canvas.paste(art, ((W - art.width) // 2, (H - art.height) // 2))
    return canvas


def to_header(img: Image.Image) -> str:
    data = img.get_flattened_data() if hasattr(img, "get_flattened_data") else img.getdata()
    values = []
    for r, g, b in data:
        values.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))

    lines = []
    for i in range(0, len(values), 12):
        chunk = ", ".join(f"0x{v:04X}" for v in values[i : i + 12])
        lines.append("    " + chunk + ",")

    return f"""// Gerado automaticamente por tools/make_splash.py
// Nao edite manualmente. Substitua a arte e rode o script novamente.
#pragma once

#include <lvgl.h>

#define SPLASH_IMG_WIDTH  {W}
#define SPLASH_IMG_HEIGHT {H}

static const uint16_t splash_map[] = {{
{chr(10).join(lines)}
}};

static const lv_img_dsc_t splash_img = {{
    {{LV_IMG_CF_TRUE_COLOR, 0, 0, SPLASH_IMG_WIDTH, SPLASH_IMG_HEIGHT}},
    sizeof(splash_map),
    (const uint8_t *)splash_map,
}};
"""


def main() -> None:
    if not SRC.exists():
        raise SystemExit(f"Arte nao encontrada: {SRC}")
    img = build()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(ROOT / "splash_preview.png")
    OUT.write_text(to_header(img), encoding="utf-8")
    print(f"Gerado: {OUT} ({OUT.stat().st_size / 1024:.0f} KB)")
    print(f"Preview: {ROOT / 'splash_preview.png'}")


if __name__ == "__main__":
    main()
