"""Сборка готовых PPM в GIF. Вся геометрия и отрисовка находятся в C++."""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent
FRAME_MS = 50
for folder in ("1_wire", "2_solid", "3_phong", "4_torus"):
    paths = sorted((ROOT / "frames" / folder).glob("frame_*.ppm"))
    if not paths:
        raise SystemExit("Run lab2.exe from the Lab2 folder first.")
    frames = []
    for path in paths:
        with Image.open(path) as source:
            frames.append(source.quantize(colors=256, dither=Image.Dither.NONE))
    frames[0].save(ROOT / (folder + ".gif"), save_all=True, append_images=frames[1:],
                   duration=FRAME_MS, loop=0, optimize=False, disposal=2)
    print(folder, len(frames))
