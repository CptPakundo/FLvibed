"""caption_clip.py <out.mp4> <seg folder> <caption> [<seg folder> <caption> ...]

A phone-playable clip of frame folders (f0000.png ... each, e.g. stepped `shot`s of flbench world), each segment's caption burnt in
a band at the top: the first line big, '|' starts a smaller second line; a caption that begins with OLD gets a red band, any other a
green one (OLD beside NEW). All segments in one 30 fps H.264 clip (ffmpeg on PATH; Pillow)."""
import glob, os, shutil, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

if len(sys.argv) < 4 or len(sys.argv) % 2:
    sys.exit(__doc__)
out, args = sys.argv[1], sys.argv[2:]
tmp = out + '_frames'
shutil.rmtree(tmp, ignore_errors=True)
os.makedirs(tmp)
big = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 44)
small = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 32)
n = 0
for seg, cap in zip(args[0::2], args[1::2]):
    lines = cap.split('|')
    for f in sorted(glob.glob(os.path.join(seg, 'f*.png'))):
        im = Image.open(f).convert('RGB')
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, im.width, 64 + 44 * (len(lines) - 1)], fill=(190, 35, 35) if cap.startswith('OLD') else (30, 120, 50))
        for i, l in enumerate(lines):
            d.text((20, 8 + 46 * i), l, font=big if i == 0 else small, fill=(255, 255, 255))
        im.save(os.path.join(tmp, 'g%05d.png' % n))
        n += 1
if not n:
    sys.exit('no frames (f*.png) in the folders given')
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', '30', '-i', os.path.join(tmp, 'g%05d.png'), '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '20', out], check=True)
shutil.rmtree(tmp, ignore_errors=True)
print(out, n, 'frames')
