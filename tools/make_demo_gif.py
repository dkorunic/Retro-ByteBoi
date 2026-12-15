"""Turns a recording's frames into a GIF (tools/demo's for demo.gif, duke3d/tools/pc's record step for
duke3d/demo.gif): 320x240 as on the ByteBoi, 20 FPS, each frame with the game's palette of the moment (it changes
for damage and pickup flashes)."""
import sys
from PIL import Image

frames_path, out_path = sys.argv[1:3]
W, H = 320, 240
FRAME = W * H + 768
data = open(frames_path, 'rb').read()
assert data and len(data) % FRAME == 0, 'bad demo output'

frames = []
for i in range(0, len(data), FRAME):
    img = Image.frombytes('P', (W, H), data[i:i + W * H])
    img.putpalette(data[i + W * H:i + FRAME])
    frames.append(img)

frames[0].save(out_path, save_all=True, append_images=frames[1:], duration=50, loop=0, optimize=False)
print(f'{out_path}: {len(frames)} frames')
