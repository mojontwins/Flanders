import sys
from PIL import Image
im = Image.open('preview/world.png')
out = []
for nm in sys.argv[1:]:
    C, R = int(nm[1]), int(nm[2])
    out.append(im.crop((C * 260, R * 180, C * 260 + 256, R * 180 + 176)).resize((512, 352), 0))
W = Image.new('RGB', (512 * min(len(out), 2), 352 * ((len(out) + 1) // 2)))
for i, o in enumerate(out):
    W.paste(o, ((i % 2) * 512, (i // 2) * 352))
W.save('/tmp/view.png')
