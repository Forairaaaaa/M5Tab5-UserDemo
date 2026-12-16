"""Integrate one rounded corner of the Tab5X card shadow into an RGB565 blend table."""
import math
from pathlib import Path
import sys

RADIUS = 24
REACH = 44
SIGMA = 18.0


def cdf(x):
    return 0.5 * math.erfc(-x / (math.sqrt(2) * SIGMA))


def corner(x, y):
    # Infinite quadrant minus the part missing from its rounded corner.
    value = cdf(x) * cdf(y)
    for row in range(RADIUS):
        inset = RADIUS - math.sqrt(RADIUS**2 - (RADIUS - row - 0.5) ** 2)
        value -= (cdf(x) - cdf(x - inset)) * (cdf(y - row) - cdf(y - row - 1))
    return round(max(0, value) * 255)


if __name__ == "__main__":
    with Path(sys.argv[1]).open("w", encoding="ascii") as out:
        out.write(f"constexpr int reach = {REACH}, radius = {RADIUS};\n")
        end = RADIUS + REACH
        out.write(f"constexpr uint8_t coverage[][{end + REACH + 1}] = {{\n")
        for y in range(-REACH, end + 1):
            row = [corner(x + 0.5, y + 0.5) for x in range(-REACH, end + 1)]
            out.write("    {" + ", ".join(map(str, row)) + "},\n")
        out.write("};\n")
