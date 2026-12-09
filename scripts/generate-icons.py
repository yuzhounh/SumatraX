#!/usr/bin/env python3
"""Normalize SumatraX icon frames: trim to alpha bbox, scale uniformly, center.

Design masters live next to the outputs as <name>-source.ico, snapshotted once
from the current .ico. The app icon is a horizontal open book: its width (long
edge) fills ~98.5% of the square canvas with the aspect ratio preserved; it is
never stretched to a square. Doc icons follow the same long-edge rule.

Sources: src/gfx/SumatraPDF-smaller.ico, src/gfx/{cbx,chm,djvu,epub,img,mobi,pdf}-32bit.ico
Run:     python scripts/generate-icons.py
"""

import sys
from pathlib import Path

from PIL import Image, ImageChops

GFX = Path(__file__).resolve().parent.parent / "src" / "gfx"
APP = "SumatraPDF-smaller.ico"
DOCS = ["cbx", "chm", "djvu", "epub", "img", "mobi", "pdf"]
FRAMES = [16, 32, 48, 64, 256]  # 64 is a jump-list size, keep it
MASTER = 256
FILL = 0.985          # long edge of the art vs. canvas edge
MIN_FILL_48 = 0.98    # 48px frame must still read as ~252/256: 47px is the floor
SOLID = 128           # alpha at or above this counts as drawn art
SMOOTH = Image.Resampling.LANCZOS


def source(ico: Path) -> Path:
    """Return the design master, snapshotting the current .ico once."""
    src = ico.with_name(ico.stem + "-source.ico")
    if not src.exists():
        src.write_bytes(ico.read_bytes())
        print(f"  snapshot {src.name}")
    return src


def load_master(src: Path) -> Image.Image:
    """256px master frame, else the largest frame the master has."""
    ico = Image.open(src)
    sizes = ico.info.get("sizes", [ico.size])
    exact = [s for s in sizes if (s[0], s[1]) == (MASTER, MASTER)]
    ico.size = (exact or [max(sizes, key=lambda s: s[0] * s[1])])[0][:2]
    if ico.size[0] != MASTER:
        print(f"  {src.name}: no {MASTER}px frame, deriving from {ico.size[0]}px")
    return ico.convert("RGBA")


def solid_bbox(img: Image.Image):
    """BBox of pixels with alpha >= SOLID (Pillow has no alpha-only getbbox)."""
    mask = img.getchannel("A").point(lambda a: 255 if a >= SOLID else 0)
    return ImageChops.multiply(mask, Image.new("L", img.size, 255)).getbbox()


def normalize(master: Image.Image, canvas: int) -> Image.Image:
    """Trim, scale uniformly so the long edge fills FILL of the canvas, center."""
    bbox = solid_bbox(master)
    if not bbox:
        raise SystemExit("empty alpha bbox: icon has no visible pixels")
    art = master.crop(bbox)
    w, h = art.size
    target_long = min(canvas, round(canvas * FILL))
    scale = target_long / max(w, h)
    art = art.resize((max(1, round(w * scale)), max(1, round(h * scale))), SMOOTH)
    out = Image.new("RGBA", (canvas, canvas), (0, 0, 0, 0))
    out.paste(art, ((canvas - art.width) // 2, (canvas - art.height) // 2))
    return out


def save_ico(frames, dst: Path) -> None:
    """Largest frame is the base; siblings arrive via append_images (PIL 9.1+).

    PIL stores the 256 frame as PNG; as DIB it alone would be ~256 KB per icon.
    """
    base = max(frames, key=lambda f: f.width)
    base.save(dst, format="ICO", sizes=[(f.width, f.height) for f in frames],
              append_images=[f for f in frames if f is not base])


def report(dst: Path, name: str) -> None:
    """Re-read the exported file: art bbox and center per frame."""
    ico = Image.open(dst)
    for size in sorted(ico.info.get("sizes", [ico.size]), key=lambda s: s[0]):
        canvas = size[0]
        ico.size = size[:2]
        bbox = solid_bbox(ico.convert("RGBA"))
        if not bbox:
            print(f"  {name:18} {canvas:3} EMPTY")
            continue
        w, h = bbox[2] - bbox[0], bbox[3] - bbox[1]
        cx, cy = (bbox[0] + bbox[2]) / 2, (bbox[1] + bbox[3]) / 2
        print(f"  {name:18} {canvas:3} bbox={bbox} art={w}x{h} center=({cx:.1f}, {cy:.1f})")
        if canvas == 48 and w < MIN_FILL_48 * canvas:
            print(f"  WARN {name}: 48px width {w} below {MIN_FILL_48 * canvas:.0f}")


def build(ico: Path) -> None:
    src = source(ico)  # snapshots the current .ico on first run
    print(f"  {ico.name} (master {src.name})", flush=True)
    master = load_master(src)
    save_ico([normalize(master, s) for s in FRAMES], ico)
    report(ico, ico.stem)


def main() -> int:
    print(f"app icon: src/gfx/{APP}")
    build(GFX / APP)
    for stem in DOCS:
        print(f"doc icon: src/gfx/{stem}-32bit.ico")
        build(GFX / f"{stem}-32bit.ico")
    return 0


if __name__ == "__main__":
    sys.exit(main())
