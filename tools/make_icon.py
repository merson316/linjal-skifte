"""Draws src/win/app.ico: three stacked waves in a rounded square."""
import math

from PIL import Image, ImageDraw

S = 1024
icon = Image.new("RGBA", (S, S))
draw = ImageDraw.Draw(icon)
draw.rectangle((0, 0, S, S), fill="#14233f")
for i, color in enumerate(("#2f6fb0", "#35b6b4", "#f3e3b3")):
    level = S * (0.36 + i * 0.22)
    line = [(x, level + math.sin(x / S * math.tau * 1.1 + i * 1.9) * S * 0.085) for x in range(0, S + 1, 4)]
    draw.polygon(line + [(S, S), (0, S)], fill=color)
mask = Image.new("L", (S, S))
ImageDraw.Draw(mask).rounded_rectangle((32, 32, S - 32, S - 32), 210, fill=255)
icon.putalpha(mask)
icon.save("src/win/app.ico", sizes=[(n, n) for n in (16, 20, 24, 32, 40, 48, 64, 256)])
