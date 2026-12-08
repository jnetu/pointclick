#!/usr/bin/env python3
"""Gera a arte sintetica dos playgrounds (assets/sprites/playground/*.png e
assets/sprites/cenario/stage_*.png).

Os PNGs sao quadrados coloridos, faixas e marcas, so para exercitar clips, spritesheets, `flip_x`,
`set_animation`, camadas, paralaxe e `baseline` sem depender de arte de verdade. Nada aqui usa
bibliotecas externas e a saida e deterministica: o PNG usa blocos deflate sem compressao (nenhuma
versao do zlib muda os bytes), entao rodar o script duas vezes, em qualquer maquina, grava arquivos
identicos.

A arte da sala `stage` e PNG indexado (paleta + tRNS, 4 bits por pixel) e pequeno: um pixel do
PNG vale SCALE unidades da sala, e a sala desenha cada camada no tamanho de `size` (vizinho mais
proximo, `image.pixelated = 1`). Assim os blocos sem compressao cabem em dezenas de KB.

    python3 scripts/make_playground_art.py          grava os arquivos
    python3 scripts/make_playground_art.py --check  confere que os arquivos do disco sao os que o
                                                    script geraria (sai com 1 se algum difere)

O --check roda no ctest (pointclick_playground_art) quando ha um Python 3.
"""

import struct
import sys
import zlib
from pathlib import Path

SPRITES = Path(__file__).resolve().parent.parent / "assets" / "sprites"

Color = tuple[int, int, int, int]

CLEAR: Color = (0, 0, 0, 0)
WOOD: Color = (150, 95, 45, 255)
FRAME: Color = (90, 55, 25, 255)
HINGE: Color = (40, 60, 200, 255)      # post on the hinge side: the asymmetry flip_x mirrors
HANDLE: Color = (250, 225, 60, 255)
DOORWAY: Color = (25, 25, 40, 255)
GOLD: Color = (200, 170, 50, 255)
ORANGE: Color = (250, 120, 40, 255)
LIGHT: Color = (255, 240, 120, 255)
BORDER: Color = (60, 45, 10, 255)


class Canvas:
    def __init__(self, width: int, height: int, fill: Color = CLEAR) -> None:
        self.width = width
        self.height = height
        self.pixels = [fill] * (width * height)

    def rect(self, x: int, y: int, w: int, h: int, color: Color) -> None:
        for row in range(max(y, 0), min(y + h, self.height)):
            for column in range(max(x, 0), min(x + w, self.width)):
                self.pixels[row * self.width + column] = color


def chunk(kind: bytes, data: bytes) -> bytes:
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)


def stored_zlib(raw: bytes) -> bytes:
    """A zlib stream of stored (uncompressed) blocks: identical bytes on every zlib."""
    out = bytearray(b"\x78\x01")
    position = 0
    while True:
        block = raw[position:position + 65535]
        position += len(block)
        last = position >= len(raw)
        out += struct.pack("<BHH", 1 if last else 0, len(block), len(block) ^ 0xFFFF)
        out += block
        if last:
            break
    out += struct.pack(">I", zlib.adler32(raw) & 0xFFFFFFFF)
    return bytes(out)


def encode(canvas: Canvas) -> bytes:
    raw = bytearray()
    for row in range(canvas.height):
        raw.append(0)  # filter: none
        for column in range(canvas.width):
            raw += bytes(canvas.pixels[row * canvas.width + column])
    header = struct.pack(">IIBBBBB", canvas.width, canvas.height, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", stored_zlib(bytes(raw))) + chunk(b"IEND", b""))


def encode_indexed(canvas: Canvas) -> bytes:
    """Palette PNG (color type 3): 4 bits a pixel up to 16 colors, 8 up to 256, tRNS for alpha.

    The palette is sorted (see-through entries first, so tRNS stays short), never in drawing
    order. SDL_LoadPNG (SDL 3.4) keeps the transparent index transparent on every renderer:
    testIndexedStageArt in tests/SpriteTests.cpp.
    """
    palette = sorted(set(canvas.pixels), key=lambda color: (color[3] == 255, color))
    if len(palette) > 256:
        raise ValueError(f"{len(palette)} colors do not fit a palette: use encode()")
    depth = 4 if len(palette) <= 16 else 8
    per_byte = 8 // depth
    index = {color: position for position, color in enumerate(palette)}
    raw = bytearray()
    for row in range(canvas.height):
        raw.append(0)  # filter: none
        line = [index[color] for color in canvas.pixels[row * canvas.width:(row + 1) * canvas.width]]
        line += [0] * (-len(line) % per_byte)  # the last byte of a row is padded with zero bits
        for start in range(0, len(line), per_byte):
            value = 0
            for entry in line[start:start + per_byte]:
                value = (value << depth) | entry
            raw.append(value)
    header = struct.pack(">IIBBBBB", canvas.width, canvas.height, depth, 3, 0, 0, 0)
    alphas = bytes(color[3] for color in palette if color[3] != 255)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"PLTE", b"".join(bytes(color[:3]) for color in palette))
            + (chunk(b"tRNS", alphas) if alphas else b"")
            + chunk(b"IDAT", stored_zlib(bytes(raw))) + chunk(b"IEND", b""))


def door_frame(canvas: Canvas, x: int, leaf_width: int) -> None:
    """One 32x64 frame at column x: the doorway, the hinge post and a leaf that swings away."""
    canvas.rect(x, 0, 32, 64, DOORWAY)
    canvas.rect(x, 0, leaf_width, 64, FRAME)
    canvas.rect(x + 2, 2, max(leaf_width - 4, 0), 60, WOOD)
    canvas.rect(x, 0, 6, 64, HINGE)  # the post stays put; flip_x moves it to the other side
    if leaf_width >= 24:
        canvas.rect(x + leaf_width - 8, 30, 4, 6, HANDLE)


def door_closed() -> Canvas:
    canvas = Canvas(32, 64)
    door_frame(canvas, 0, 32)
    return canvas


def door_open() -> Canvas:
    canvas = Canvas(128, 64)
    for index, leaf_width in enumerate((32, 22, 14, 8)):  # the last frame leaves the right open
        door_frame(canvas, index * 32, leaf_width)
    return canvas


def knocker_idle() -> Canvas:
    canvas = Canvas(16, 16)
    canvas.rect(0, 0, 16, 16, BORDER)
    canvas.rect(2, 2, 12, 12, GOLD)
    return canvas


def knocker_pulse() -> Canvas:
    canvas = Canvas(48, 16)
    for index, color in enumerate((GOLD, ORANGE, LIGHT)):
        canvas.rect(index * 16, 0, 16, 16, BORDER)
        canvas.rect(index * 16 + 2, 2, 12, 12, color)
    return canvas


# The `stage` room (M2-30): four layers and a pillar. Everything below is written in room units
# (the pillar: units of its bounds) and lands on the PNG grid of SCALE units per pixel.
SCALE = 4
HORIZON = 280      # top of the floor in `ground`; hills and sky show above it
MARK_SPACING = 128  # one mark per 128 units on sky, hills and ground
MARK_WIDTH = 8
# Mark k (at x = 128k) is 8 * (k + 1) units long. Periodic marks alone would not do: the camera
# moves 1280 at most, so sky (0.2), hills (0.5) and ground (1) shift by 256, 640 and 1280, all
# multiples of 128, and the first and the last frame would look the same. The length says which
# mark is where.
MARK_STEP = 8

SKY_BANDS = ((214, 92, 70, 255), (228, 120, 78, 255), (238, 148, 88, 255),
             (244, 174, 102, 255), (248, 194, 132, 255), (250, 216, 160, 255))  # top to bottom
SKY_MARK: Color = (120, 36, 44, 255)
HILL: Color = (104, 122, 70, 255)
HILL_SHADE: Color = (84, 100, 58, 255)
HILL_MARK: Color = (186, 200, 120, 255)
FLOOR_BANDS = ((280, (140, 104, 66, 255)), (360, (160, 120, 78, 255)), (480, (180, 138, 90, 255)))
FLOOR_MARK: Color = (64, 40, 24, 255)
BRICK: Color = (166, 92, 66, 255)
MORTAR: Color = (204, 182, 150, 255)
WINDOW_FRAME: Color = (92, 58, 36, 255)
GLASS: Color = (156, 206, 196, 255)
FENCE_POST: Color = (110, 74, 46, 255)
FENCE_RAIL: Color = (136, 94, 58, 255)
LEAF: Color = (58, 128, 60, 255)
LEAF_LIGHT: Color = (96, 164, 80, 255)
LEAF_DARK: Color = (38, 92, 46, 255)
STONE: Color = (222, 214, 196, 255)
STONE_SHADE: Color = (184, 174, 156, 255)
STONE_DARK: Color = (140, 132, 118, 255)

WINDOW = (400, 60, 160, 120)    # painted on `ground` under the `window` hotspot
FENCE = (1500, 300, 64, 200)    # painted on `ground` under the solid `invisible_wall` hotspot
BUSHES = (224, 992, 1760)       # left edge of each 192-wide bush of `foliage`, y 544 to 720

# Colors the stage art never uses, so a frame can tell each layer from the missing-art
# checkerboard (SpriteLibrary::drawMissing), from the debug drawing (the list in
# testGameFrameHasNoDebugDrawing, tests/SpriteTests.cpp) and from the player (player_*.png).
RESERVED = {
    (145, 0, 190), (10, 7, 17),
    (130, 42, 39), (237, 224, 157), (246, 206, 124), (9, 12, 19), (198, 215, 231),
    (160, 175, 190), (96, 220, 230), (90, 130, 140), (255, 231, 116), (214, 120, 255),
    (255, 150, 90),
    (0, 0, 0), (12, 54, 87), (61, 127, 178), (134, 171, 200), (190, 213, 231), (255, 255, 255),
}


class ScaledCanvas(Canvas):
    """A Canvas addressed in drawn units: one PNG pixel for every SCALE units."""

    def __init__(self, width: int, height: int) -> None:
        super().__init__(width // SCALE, height // SCALE)

    def area(self, x: int, y: int, w: int, h: int, color: Color) -> None:
        if any(value % SCALE for value in (x, y, w, h)):
            raise ValueError(f"area {x},{y},{w},{h} is off the {SCALE}-unit grid")
        self.rect(x // SCALE, y // SCALE, w // SCALE, h // SCALE, color)


def ruler(canvas: ScaledCanvas, base_y: int, downward: bool, color: Color) -> None:
    """Marks at x = 128k, MARK_WIDTH wide and 8 * (k + 1) long, from base_y."""
    width = canvas.width * SCALE
    for k in range((width - MARK_WIDTH) // MARK_SPACING + 1):
        length = MARK_STEP * (k + 1)
        canvas.area(MARK_SPACING * k, base_y if downward else base_y - length, MARK_WIDTH, length,
                    color)


def stage_sky() -> ScaledCanvas:
    """1600x720, opaque: 40-unit bands down to the valleys of the hills (the last one fills the
    rest) and marks hanging from the top edge."""
    canvas = ScaledCanvas(1600, 720)
    for index, color in enumerate(SKY_BANDS):
        canvas.area(0, index * 40, 1600, 720 - index * 40, color)
    ruler(canvas, 0, True, SKY_MARK)
    return canvas


def stage_hills() -> ScaledCanvas:
    """1920x720: clear above rolling tops (y 160 to 232), marks rising from the horizon."""
    canvas = ScaledCanvas(1920, 720)
    for x in range(0, 1920, SCALE):
        top = 160 + abs(x % 480 - 240) * 72 // 240 // SCALE * SCALE
        canvas.area(x, top, SCALE, 720 - top, HILL)
    canvas.area(0, HORIZON - 40, 1920, 720 - (HORIZON - 40), HILL_SHADE)
    ruler(canvas, HORIZON, False, HILL_MARK)
    return canvas


def stage_ground() -> ScaledCanvas:
    """2560x720: clear above the horizon but for a brick wall with the window; floor, fence and
    marks rising from the bottom edge."""
    canvas = ScaledCanvas(2560, 720)
    for index, (top, color) in enumerate(FLOOR_BANDS):
        bottom = FLOOR_BANDS[index + 1][0] if index + 1 < len(FLOOR_BANDS) else 720
        canvas.area(0, top, 2560, bottom - top, color)
    canvas.area(360, 40, 240, HORIZON - 40, BRICK)
    for course, y in enumerate(range(40, HORIZON, 24)):
        canvas.area(360, y + 20, 240, 4, MORTAR)
        for x in range(360 + 24 * (course % 2), 600, 48):
            canvas.area(x, y, 4, 20, MORTAR)
    x, y, w, h = WINDOW
    canvas.area(x, y, w, h, WINDOW_FRAME)
    canvas.area(x + 8, y + 8, w - 16, h - 16, GLASS)
    canvas.area(x + w // 2 - 4, y + 8, 8, h - 16, WINDOW_FRAME)
    canvas.area(x + 8, y + h // 2 - 4, w - 16, 8, WINDOW_FRAME)
    x, y, w, h = FENCE
    for rail_y in range(y + 20, y + h, 64):
        canvas.area(x + 12, rail_y, w - 24, 12, FENCE_RAIL)
    canvas.area(x, y, 12, h, FENCE_POST)
    canvas.area(x + w - 12, y, 12, h, FENCE_POST)
    ruler(canvas, 720, False, FLOOR_MARK)
    return canvas


def stage_foliage() -> ScaledCanvas:
    """2560x720, clear but for three bushes standing on the bottom edge."""
    canvas = ScaledCanvas(2560, 720)
    for left in BUSHES:
        for x in range(left, left + 192, SCALE):
            slope = max(0, abs(x + SCALE // 2 - (left + 96)) - 48) // SCALE * SCALE
            top = 544 + slope
            canvas.area(x, top, SCALE, 720 - top, LEAF)
            canvas.area(x, top, SCALE, 8, LEAF_LIGHT)
        canvas.area(left, 688, 192, 32, LEAF_DARK)
    return canvas


def stage_pillar() -> ScaledCanvas:
    """96x300 (the pillar's bounds): capital, a fluted shaft clear on both sides and a base that
    ends at baseline 296; the last 4 units stay clear."""
    canvas = ScaledCanvas(96, 300)
    canvas.area(0, 0, 96, 24, STONE)
    canvas.area(0, 20, 96, 4, STONE_SHADE)
    canvas.area(16, 24, 64, 248, STONE)
    for x in (28, 44, 60):
        canvas.area(x, 24, 4, 248, STONE_DARK)
    canvas.area(72, 24, 8, 248, STONE_SHADE)
    canvas.area(0, 272, 96, 24, STONE)
    canvas.area(0, 272, 96, 4, STONE_SHADE)
    return canvas


PLAYGROUND = {
    "playground/door_closed.png": door_closed,
    "playground/door_open.png": door_open,
    "playground/knocker_idle.png": knocker_idle,
    "playground/knocker_pulse.png": knocker_pulse,
}

STAGE = {
    "cenario/stage_sky.png": stage_sky,
    "cenario/stage_hills.png": stage_hills,
    "cenario/stage_ground.png": stage_ground,
    "cenario/stage_foliage.png": stage_foliage,
    "cenario/stage_pillar.png": stage_pillar,
}


def stage_color_problems(canvases: dict[str, Canvas]) -> list[str]:
    """Each opaque color belongs to one file and is not RESERVED."""
    owners: dict[tuple[int, ...], str] = {}
    problems = []
    for name, canvas in canvases.items():
        for color in sorted({pixel[:3] for pixel in canvas.pixels if pixel[3]}):
            if color in RESERVED:
                problems.append(f"{name}: cor reservada {color}")
            elif owners.setdefault(color, name) != name:
                problems.append(f"{name}: cor {color} repetida de {owners[color]}")
    return problems


def main(arguments: list[str]) -> int:
    check = arguments == ["--check"]
    if arguments and not check:
        print(__doc__)
        return 2
    stage = {name: make() for name, make in STAGE.items()}
    problems = stage_color_problems(stage)
    if problems:
        print("cores da arte do stage: " + "; ".join(problems))
        return 1
    files = {name: encode(make()) for name, make in PLAYGROUND.items()}
    files.update({name: encode_indexed(canvas) for name, canvas in stage.items()})
    differing = []
    for name, data in files.items():
        path = SPRITES / name
        if check:
            if not path.is_file() or path.read_bytes() != data:
                differing.append(name)
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            print(f"assets/sprites/{name}: {len(data)} bytes")
    if differing:
        print("arte dos playgrounds fora do script: " + ", ".join(differing)
              + " (rode scripts/make_playground_art.py)")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
