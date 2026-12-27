#!/usr/bin/env python3
"""Compare two folders of reference-scene captures (#88).

    python3 tools/reference-scenes/compare.py BASE NEW OUT [--threshold 16] [--labels DX9 SDL3]

BASE and NEW are folders of PNG files written by the client's capture mode, one per scene, named
after it (docs/reference-scenes.md). For every scene in either folder, OUT gets:

  <scene>.png    BASE, NEW and their difference side by side
  index.html     every scene's images and scores, worst first
  index.md       the same scores as a Markdown table

The difference image shows each pixel's largest channel difference, amplified (--gain) so that
small differences can be seen: black is equal, red to yellow to white is more and more different.

The scores, per scene:
  mean    the mean absolute difference over all pixels and the three channels, 0 to 255
  over    the percentage of pixels whose largest channel difference is above --threshold
  max     the largest channel difference anywhere

They are a guide for the maintainer's sign-off, not a pass or fail: some of every scene moves
between two captures (docs/reference-scenes.md, "What isn't deterministic").

Needs Pillow (pip install Pillow).
"""

import argparse
import html
import os
import sys

try:
    from PIL import Image, ImageChops, ImageDraw, ImageStat
except ImportError:
    sys.exit("compare.py needs Pillow: pip install Pillow")


def load(path):
    return Image.open(path).convert("RGB")


def largest_channel_difference(a, b):
    """Each pixel's largest absolute channel difference, as an "L" image."""
    r, g, b2 = ImageChops.difference(a, b).split()
    return ImageChops.lighter(ImageChops.lighter(r, g), b2)


def heat(diff, gain):
    """The difference amplified and coloured: black, red, yellow, white."""
    amplified = diff.point(lambda v: min(255, v * gain))
    red = amplified.point(lambda v: min(255, v * 3))
    green = amplified.point(lambda v: max(0, min(255, v * 3 - 255)))
    blue = amplified.point(lambda v: max(0, min(255, v * 3 - 510)))
    return Image.merge("RGB", (red, green, blue))


def scores(a, b, threshold):
    diff_rgb = ImageChops.difference(a, b)
    mean = sum(ImageStat.Stat(diff_rgb).mean) / 3
    diff = largest_channel_difference(a, b)
    histogram = diff.histogram()
    pixels = a.width * a.height
    over = sum(histogram[threshold + 1:]) * 100.0 / pixels
    largest = max((v for v, n in enumerate(histogram) if n), default=0)
    return mean, over, largest, diff


def side_by_side(images, labels):
    width = sum(i.width for i in images)
    height = max(i.height for i in images)
    bar = 20
    out = Image.new("RGB", (width, height + bar), (32, 32, 32))
    draw = ImageDraw.Draw(out)
    x = 0
    for image, label in zip(images, labels):
        out.paste(image, (x, bar))
        draw.text((x + 6, 4), label, fill=(255, 255, 255))
        x += image.width
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("base", help="folder of the reference captures (e.g. DirectX 9)")
    parser.add_argument("new", help="folder of the captures to compare with them")
    parser.add_argument("out", help="folder for the side-by-side images and the index")
    parser.add_argument("--threshold", type=int, default=16,
                        help="a pixel counts as different above this channel difference (default 16)")
    parser.add_argument("--gain", type=int, default=4,
                        help="how much the difference image amplifies differences (default 4)")
    parser.add_argument("--labels", nargs=2, default=None, metavar=("BASE", "NEW"),
                        help="names for the two folders (default: their names)")
    args = parser.parse_args()

    labels = args.labels or [os.path.basename(os.path.normpath(p)) for p in (args.base, args.new)]
    os.makedirs(args.out, exist_ok=True)

    def scenes(folder):
        return {os.path.splitext(f)[0] for f in os.listdir(folder) if f.lower().endswith(".png")}

    base_scenes = scenes(args.base)
    new_scenes = scenes(args.new)
    rows = []

    for scene in sorted(base_scenes | new_scenes):
        if scene not in base_scenes or scene not in new_scenes:
            rows.append({"scene": scene, "missing": labels[0] if scene not in base_scenes else labels[1]})
            continue

        a = load(os.path.join(args.base, scene + ".png"))
        b = load(os.path.join(args.new, scene + ".png"))
        note = ""
        if a.size != b.size:
            note = "sizes differ (%dx%d, %dx%d); %s scaled to compare" % (a.width, a.height, b.width,
                                                                          b.height, labels[1])
            b = b.resize(a.size, Image.BILINEAR)

        mean, over, largest, diff = scores(a, b, args.threshold)
        image = side_by_side([a, b, heat(diff, args.gain)],
                             [labels[0], labels[1], "difference x%d" % args.gain])
        image.save(os.path.join(args.out, scene + ".png"))
        rows.append({"scene": scene, "mean": mean, "over": over, "max": largest, "note": note})

    compared = [r for r in rows if "missing" not in r]
    compared.sort(key=lambda r: (r["over"], r["mean"]), reverse=True)
    missing = [r for r in rows if "missing" in r]

    title = "Reference scenes: %s and %s" % (labels[0], labels[1])
    caption = ("mean: mean absolute difference (0-255); over: pixels with a channel difference above "
               "%d; max: largest channel difference" % args.threshold)

    with open(os.path.join(args.out, "index.md"), "w", encoding="utf-8") as md:
        md.write("# %s\n\n%s.\n\n" % (title, caption))
        md.write("| Scene | Mean | Over %d | Max | Note |\n|---|---:|---:|---:|---|\n" % args.threshold)
        for r in compared:
            md.write("| [%s](%s.png) | %.2f | %.2f%% | %d | %s |\n" % (r["scene"], r["scene"], r["mean"],
                                                                     r["over"], r["max"], r["note"]))
        for r in missing:
            md.write("| %s | | | | not in %s |\n" % (r["scene"], r["missing"]))

    with open(os.path.join(args.out, "index.html"), "w", encoding="utf-8") as page:
        page.write("<!DOCTYPE html>\n<html><head><meta charset='utf-8'><title>%s</title>\n"
                   "<style>body{font-family:sans-serif;background:#181818;color:#ddd;margin:2em}"
                   "table{border-collapse:collapse}td,th{padding:4px 10px;border-bottom:1px solid #444}"
                   "td.n{text-align:right}img{max-width:100%%;display:block;margin:0.5em 0 2em}"
                   "a{color:#8cf}</style></head><body>\n" % html.escape(title))
        page.write("<h1>%s</h1>\n<p>%s.</p>\n<table><tr><th>Scene</th><th>Mean</th><th>Over %d</th>"
                   "<th>Max</th><th>Note</th></tr>\n" % (html.escape(title), html.escape(caption),
                                                         args.threshold))
        for r in compared:
            page.write("<tr><td><a href='#%s'>%s</a></td><td class=n>%.2f</td><td class=n>%.2f%%</td>"
                       "<td class=n>%d</td><td>%s</td></tr>\n"
                       % (html.escape(r["scene"]), html.escape(r["scene"]), r["mean"], r["over"],
                          r["max"], html.escape(r["note"])))
        for r in missing:
            page.write("<tr><td>%s</td><td></td><td></td><td></td><td>not in %s</td></tr>\n"
                       % (html.escape(r["scene"]), html.escape(r["missing"])))
        page.write("</table>\n")
        for r in compared:
            page.write("<h2 id='%s'>%s</h2>\n<p>mean %.2f, over %.2f%%, max %d</p>\n<img src='%s.png'>\n"
                       % (html.escape(r["scene"]), html.escape(r["scene"]), r["mean"], r["over"],
                          r["max"], html.escape(r["scene"])))
        page.write("</body></html>\n")

    width = max([len(r["scene"]) for r in rows] + [5])
    print("%-*s %8s %9s %5s" % (width, "scene", "mean", "over", "max"))
    for r in compared:
        print("%-*s %8.2f %8.2f%% %5d %s" % (width, r["scene"], r["mean"], r["over"], r["max"], r["note"]))
    for r in missing:
        print("%-*s not in %s" % (width, r["scene"], r["missing"]))
    print("\n%s" % os.path.join(args.out, "index.html"))


if __name__ == "__main__":
    main()
