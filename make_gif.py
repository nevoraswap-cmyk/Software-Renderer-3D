"""Сборка двух анимаций из кадров, созданных на C++."""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent
FRAME_MS = 50
FRAME_COUNT = 72

for name in ("1_wire", "2_solid"):
    frames = []
    for number in range(FRAME_COUNT):
        path = ROOT / "frames" / name / f"frame_{number:04d}.ppm"
        if not path.is_file():
            raise SystemExit(f"Missing frame {number} in {name}. Run lab2.exe first.")
        with Image.open(path) as source:
            frames.append(source.quantize(colors=256, dither=Image.Dither.NONE))
    frames[0].save(ROOT / f"{name}.gif", save_all=True, append_images=frames[1:],
                   duration=FRAME_MS, loop=0, optimize=False, disposal=2)
    print(f"Saved {name}.gif ({len(frames)} frames)")
