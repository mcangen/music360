# PPM (P6) a PNG sin dependencias: la imagen del devkit no trae ImageMagick ni Pillow.
import struct, sys, zlib

data = open(sys.argv[1], 'rb').read()
_, w, h, depth = data.split(maxsplit=4)[:4]
w, h = int(w), int(h)
px = data[-w * h * 3:]  # split() rompe los pixeles que parecen espacios
raw = b''.join(b'\0' + px[y * w * 3:(y + 1) * w * 3] for y in range(h))
chunk = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
with open(sys.argv[2], 'wb') as out:
    out.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
              + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
