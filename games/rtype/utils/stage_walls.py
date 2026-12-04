#!/usr/bin/env python3
"""Builds the walls of a stage map: the rectangles the ships cannot cross.

The map (assets/sprites/stages/*.png) is cut in cells of CELL x CELL pixels (half
the 8 x 8 tiles of the arcade); a cell is solid when at least FILL of its pixels are
opaque, so the little stars drawn in the space do not count. The solid cells are
merged into rectangles, in map pixels, written to a JSON file read by
games/rtype/scripts/stage_system.py:

    {"stage": "rtype-stage1", "cell": 8, "rects": [[x, y, w, h], ...]}

Only the opaque pixels make walls. A map whose background is drawn (not
transparent) lists the colors of that background, which count as transparent:
utils/stage_walls.json gives them for each map, and --all builds every map of it. It can also
list "clear" areas ([x, y, w, h] in map pixels) that are never walls: drawn obstacles the ships
must be able to fly through (in the arcade game they are shot down).

    python3 games/rtype/utils/stage_walls.py --all                          # every map of utils/stage_walls.json
    python3 games/rtype/utils/stage_walls.py MAP OUT --background 65,74,82  # one map
    python3 games/rtype/utils/stage_walls.py MAP OUT --preview preview.png  # the walls drawn over the map

Needs Pillow (pip install pillow).
"""
import argparse
import json
import os

from PIL import Image, ImageDraw

# 4 x 4 map pixels (12 x 12 on screen): a wall goes at most 2 map pixels past its drawing, so a ship
# does not crash into empty space next to it.
CELL = 4
FILL = 0.5
MIN_CELLS = 16   # a smaller group of solid cells (one 8 x 8 tile) is a detail of the background, not a wall
CONFIG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stage_walls.json")


def solid_cells(image, cell, fill, background=()):
    """Rows of booleans: the solid cells of the map. The colors of background are not solid."""
    background = {tuple(color) for color in background}
    width, height = image.size
    columns, rows = width // cell, height // cell
    rgba = image.load()
    grid = []
    for row in range(rows):
        line = []
        for column in range(columns):
            opaque = 0
            for y in range(row * cell, (row + 1) * cell):
                for x in range(column * cell, (column + 1) * cell):
                    r, g, b, a = rgba[x, y]
                    opaque += a > 0 and (r, g, b) not in background
            line.append(opaque >= fill * cell * cell)
        grid.append(line)
    return grid


def drop_specks(grid, min_cells):
    """Clears the groups of touching solid cells smaller than min_cells."""
    rows, columns = len(grid), len(grid[0]) if grid else 0
    seen = [[False] * columns for _ in range(rows)]
    for row in range(rows):
        for column in range(columns):
            if not grid[row][column] or seen[row][column]:
                continue
            group, todo = [], [(row, column)]
            seen[row][column] = True
            while todo:
                r, c = todo.pop()
                group.append((r, c))
                for nr, nc in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
                    if 0 <= nr < rows and 0 <= nc < columns and grid[nr][nc] and not seen[nr][nc]:
                        seen[nr][nc] = True
                        todo.append((nr, nc))
            if len(group) < min_cells:
                for r, c in group:
                    grid[r][c] = False
    return grid


def merge(grid, cell):
    """Rectangles covering the solid cells: runs of each row, stacked when the same run repeats below."""
    open_rects = {}   # (start, end) of a run -> [x, y, w, h] still growing down
    rects = []
    for row, line in enumerate(grid):
        runs = []
        column = 0
        while column < len(line):
            if not line[column]:
                column += 1
                continue
            start = column
            while column < len(line) and line[column]:
                column += 1
            runs.append((start, column))
        grown = {}
        for run in runs:
            if run in open_rects:
                rect = open_rects.pop(run)
                rect[3] += cell
            else:
                rect = [run[0] * cell, row * cell, (run[1] - run[0]) * cell, cell]
            grown[run] = rect
        rects.extend(open_rects.values())   # the runs that stopped
        open_rects = grown
    rects.extend(open_rects.values())
    return sorted(rects)


def clear_areas(grid, cell, areas):
    """Clears the cells that touch one of the areas [x, y, w, h] (map pixels)."""
    for x, y, w, h in areas:
        for row in range(max(0, y // cell), min(len(grid), (y + h + cell - 1) // cell)):
            for column in range(max(0, x // cell), min(len(grid[row]), (x + w + cell - 1) // cell)):
                grid[row][column] = False
    return grid


def build(map_path, out_path, cell=CELL, fill=FILL, background=(), preview=None, min_cells=MIN_CELLS, clear=()):
    image = Image.open(map_path).convert("RGBA")
    grid = clear_areas(solid_cells(image, cell, fill, background), cell, clear)
    rects = merge(drop_specks(grid, min_cells), cell)
    name = os.path.splitext(os.path.basename(map_path))[0]
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    with open(out_path, "w") as out:
        out.write('{"stage": "%s", "cell": %d, "rects": [\n' % (name, cell))
        out.write(",\n".join("  [%d, %d, %d, %d]" % tuple(rect) for rect in rects))
        out.write("\n]}\n")
    print(f"{out_path}: {len(rects)} walls")
    if preview:
        drawn = image.copy()
        draw = ImageDraw.Draw(drawn)
        for x, y, w, h in rects:
            draw.rectangle([x, y, x + w - 1, y + h - 1], outline=(255, 0, 255, 255))
        drawn.save(preview)


def color(text):
    return tuple(int(part) for part in text.split(","))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("map", nargs="?", help="stage map, a PNG with a transparent background")
    parser.add_argument("out", nargs="?", help="JSON file to write")
    parser.add_argument("--all", action="store_true", help="every map of utils/stage_walls.json (its paths are relative to games/rtype)")
    parser.add_argument("--cell", type=int, default=CELL, help="cell size in pixels (default %(default)s)")
    parser.add_argument("--fill", type=float, default=FILL, help="part of opaque pixels for a solid cell (default %(default)s)")
    parser.add_argument("--background", type=color, action="append", default=[], metavar="R,G,B",
                        help="a color of a drawn background, not solid (repeatable)")
    parser.add_argument("--min-cells", type=int, default=MIN_CELLS,
                        help="smallest group of solid cells kept as a wall (default %(default)s)")
    parser.add_argument("--preview", help="PNG of the map with the walls drawn over it")
    args = parser.parse_args()

    if args.all:
        os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # the paths of the config are in games/rtype
        with open(CONFIG) as config_file:
            config = json.load(config_file)
        for name, entry in config["maps"].items():
            build(entry["map"], entry["out"], entry.get("cell", CELL), entry.get("fill", FILL), entry.get("background", []),
                  min_cells=entry.get("min_cells", MIN_CELLS), clear=entry.get("clear", []))
        return
    if not args.map or not args.out:
        parser.error("give MAP and OUT, or --all")
    build(args.map, args.out, args.cell, args.fill, args.background, args.preview, args.min_cells)


if __name__ == "__main__":
    main()
