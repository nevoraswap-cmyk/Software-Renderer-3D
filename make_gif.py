"""Сборка одного оборота куба из готовых кадров."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parent
frames = []
for number in range(72):
    path = root / "frames" / "2_solid" / f"frame_{number:04d}.ppm"
    if not path.is_file():
        raise SystemExit(f"Missing frame {number}. Run lab2.exe first.")
    with Image.open(path) as source:
        frames.append(source.quantize(colors=256, dither=Image.Dither.NONE))

frames[0].save(root / "2_solid.gif", save_all=True, append_images=frames[1:],
               duration=50, loop=0, optimize=False, disposal=2)
print("Saved 2_solid.gif (72 frames)")
