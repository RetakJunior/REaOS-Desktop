from PIL import Image,ImageFont,ImageDraw
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',15)
with open('out/font.bin','wb') as f:
    for c in ''.join(map(chr,range(128)))+'çğıöşüÇĞİÖŞÜ':
        im=Image.new('1',(16,20))
        ImageDraw.Draw(im).text((0,0),c,fill=1,font=font)
        f.write(im.tobytes())
