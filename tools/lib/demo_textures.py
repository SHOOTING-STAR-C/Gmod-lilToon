"""Generate the independent surface examples as mipmapped VTF 7.2."""

import math
import struct

from PIL import Image


def write_demo(directory):
    directory.mkdir(parents=True, exist_ok=True)
    size = 128
    for name in ("cap", "mask", "surface", "weave", "orbit", "shade", "bands", "flow"):
        pixels = []
        for y in range(size):
            for x in range(size):
                u, v = (x + 0.5) / size, (y + 0.5) / size
                if name == "cap":
                    highlight = math.exp(-(((u - 0.34) / 0.26) ** 2) - ((v - 0.28) / 0.10) ** 2)
                    rgb = [round(highlight * c) for c in (222, 198, 160)]
                elif name == "bands":
                    rgb = [
                        round(210 + 44 * math.cos(math.tau * (v + u * freq))) for freq in (1, 2, 3)
                    ]
                elif name == "flow":
                    angle = 0.52 * math.sin(math.tau * v)
                    rgb = [round(127.5 * (1 + c)) for c in (math.cos(angle), math.sin(angle), 0)]
                elif name == "shade":
                    rgb = [round(80 + 52 * math.sin(math.tau * u)), 94, 142]
                elif name == "surface":
                    t = 0.5 + 0.5 * math.cos(math.tau * (u + v))
                    rgb = [round(46 + 128 * t), round(83 + 115 * t), 219]
                elif name == "orbit":
                    dx, dy = abs(u - 0.5), abs(v - 0.5)
                    ring = abs(math.hypot(dx, dy) - 0.34)
                    star = (math.sqrt(dx) + math.sqrt(dy)) ** 2
                    intensity = max(1 - ring * 90, 1 - max(0, star - 0.19) * 18)
                    rgb = [round(255 * max(0, intensity))] * 3
                elif name == "weave":
                    nx = 0.35 * math.sin(math.tau * 8 * u)
                    ny = 0.35 * math.sin(math.tau * 8 * v)
                    nz = math.sqrt(1 - nx * nx - ny * ny)
                    rgb = [round(127.5 * (c + 1)) for c in (nx, ny, nz)]
                else:
                    rgb = [255 if x < size // 2 else 0] * 3
                pixels.append((*rgb, 255))
        image = Image.new("RGBA", (size, size))
        image.putdata(pixels)
        mips = [image.tobytes()]
        while image.width > 1:
            image = image.resize((image.width // 2, image.height // 2), Image.Resampling.BOX)
            mips.append(image.tobytes())
        header = bytearray(80)
        struct.pack_into(
            "<4sIIIHHIHH",
            header,
            0,
            b"VTF\0",
            7,
            2,
            80,
            size,
            size,
            0x0C if name == "cap" else 0,
            1,
            0,
        )
        struct.pack_into("<fIBiBBH", header, 48, 1.0, 0, len(mips), -1, 0, 0, 1)
        (directory / (name + ".vtf")).write_bytes(header + b"".join(reversed(mips)))
