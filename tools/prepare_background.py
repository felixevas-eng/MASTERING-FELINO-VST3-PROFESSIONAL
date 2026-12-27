"""Genera Resources/background.png a partir de la imagen de referencia:
borra lo que se mueve (arcos, marcas de perilla, botón Pop iluminado)."""
from PIL import Image, ImageDraw, ImageFont, ImageChops
src = Image.open('Resources/reference.png').convert('RGB')
out = src.copy()
knobs = [161, 410, 649, 893, 1142, 1389]
def mask(size, c, r0, r1):
    m = Image.new('L', size, 0); d = ImageDraw.Draw(m)
    d.ellipse([c[0]-r1, c[1]-r1, c[0]+r1, c[1]+r1], fill=255)
    if r0: d.ellipse([c[0]-r0, c[1]-r0, c[0]+r0, c[1]+r0], fill=0)
    return m
cap = src.crop((161-66, 570-66, 161+66, 570+66))
for x in knobs:
    # pista apagada: espejo de la mitad derecha sobre la izquierda
    right = src.crop((x, 470, x+101, 670)).transpose(Image.FLIP_LEFT_RIGHT)
    ring = mask((101, 200), (101, 100), 68, 100)
    out.paste(right, (x-101, 470), ring)
    out.paste(cap, (x-66, 570-66), mask((132, 132), (66, 66), 0, 64))
# botón Pop apagado, usando Rock como plantilla
b = src.crop((1012, 775, 1152, 842))
d = ImageDraw.Draw(b)
for y in range(12, 55):
    d.line([(32, y), (108, y)], fill=b.getpixel((20, y)))
f = ImageFont.truetype('Resources/RobotoCondensed-Bold.ttf', 30)
d.text((68, 34), 'Pop', font=f, fill=(225, 228, 232), anchor='mm')
out.paste(b, (865, 775))
for y in range(108, 163):
    out.paste(src.crop((1182, y, 1183, y+1)).resize((306, 1)), (882, y))
out.save('Resources/background.png')
