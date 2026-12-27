"""Deterministic CC0 sprite adaptation and SNES palette/plane packing.

Licensed source pixels are cropped, scaled, recolored and assembled here;
small targeting, fracture and particle overlays are project-authored.
No original cartridge artwork is used by this graphics path. Source records:
assets/cc0/manifest.json. Gameplay cells and OBJ frames remain 16x16.
"""
from pathlib import Path
import json
from collections import Counter
from PIL import Image, ImageOps, ImageChops, ImageDraw

NEAREST = Image.Resampling.NEAREST
ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'assets/cc0'
OUT = ROOT / 'assets/snes'
ORE_IDS = list(range(4, 16)) + list(range(21, 27))
REGION_GROUPS = (0, 7, 6, 3)
ORE_FIRST = 144
# Preserve the established SNES sprite colors when a small overlay changes.
# Shared palette fitted to the original 25-frame machine/effects sheet.
OBJECT_PALETTE = [(0,0,0), (240,224,152), (224,184,128), (160,224,224),
                  (112,176,208), (200,120,64), (224,88,56), (152,112,104),
                  (80,120,144), (144,56,24), (112,64,88), (96,40,16),
                  (72,24,0), (48,48,72), (40,24,16), (40,8,0)]


def blank(size=(16, 16)):
    return Image.new('RGBA', size)


def fit(image, size):
    box = image.getbbox()
    return image.crop(box).resize(size, NEAREST) if box else blank(size)


def over(base, image, xy=(0, 0)):
    base.alpha_composite(image, xy)
    return base


def tint(image, rgb):
    """Preserve source shading and transparency while changing material hue."""
    result = image.copy()
    pixels = []
    for r, g, b, a in image.getdata():
        light = (max(r, g, b) / 255) ** .8
        pixels.append((*[min(255, round(v * light)) for v in rgb], a))
    result.putdata(pixels)
    return result


def make_art():
    cave = Image.open(SOURCE/'cave-tiles.png').convert('RGBA')
    icons = Image.open(SOURCE/'minery-icons.png').convert('RGBA')

    def c(x, y):
        return cave.crop((x*16, y*16, x*16+16, y*16+16))

    def icon(x, y, size=(16, 16)):
        return fit(icons.crop((x*32, y*32, x*32+32, y*32+32)), size)

    def industrial(n, size=(16, 16)):
        return Image.open(SOURCE/'kenney-industrial'/('tile_%04d.png' % n)).convert('RGBA').resize(size, NEAREST)

    def mineral(name, size=(13, 13)):
        return fit(Image.open(SOURCE/'acdrnx-mining'/name).convert('RGBA'), size)

    tiles = [blank() for _ in range(256)]
    groups = [0]*256
    dirt = over(Image.new('RGBA', (16, 16), (56, 35, 42, 255)), c(1, 2))
    tiles[2] = dirt
    tiles[3] = over(Image.new('RGBA', (16, 16), (28, 36, 51, 255)), tint(c(4, 2), (162, 181, 190)))
    tiles[16] = Image.new('RGBA', (16, 16), (83, 141, 169, 255))
    tiles[17] = over(dirt.copy(), c(1, 0).crop((0, 7, 16, 13)))
    tiles[18] = blank()
    tiles[20] = over(dirt.copy(), mineral('rock.png', (16, 16)))
    tiles[254] = tiles[3].copy()

    # Four depth regions, two silhouettes per material. Native world IDs keep
    # the drawing path cheap and allow both regions to coexist at a boundary.
    region_art = [(c(1, 2), (184,126,100), (50,32,35), 0),
                  (c(1, 5), (116,164,216), (23,36,56), 7),
                  (c(4, 3), (128,188,144), (25,44,34), 6),
                  (c(1, 7), (206,116,102), (55,28,30), 3)]
    for region,(texture,color,back,group) in enumerate(region_art):
        for variant in range(2):
            for hard in range(2):
                surface = texture.copy()
                if hard:surface=c(1, 5).rotate(90)
                if variant:surface=ImageOps.mirror(ImageChops.offset(surface, 0, 3))
                tile=128+region*4+variant*2+hard
                tiles[tile]=over(Image.new('RGBA',(16,16),(*back,255)),tint(surface,color))
                groups[tile]=group
        # A free-standing silhouette (transparent corners), using only the
        # local rock shades. Falling rocks keep one gameplay ID across seams.
        tiles[228+region]=tint(mineral('rock.png',(16,16)),color)
        groups[228+region]=group

    # Distinct source silhouettes as well as colors distinguish ore tiers.
    ore_art = [
        (4, 'r-gold.png', (234, 147, 94)),
        (5, 'r-iron.png', (210, 219, 207)),
        (6, 'r-diamond_green.png', None),
        (7, 'r-platin.png', (156, 173, 192)),
        (8, 'r-lazurite.png', None),
        (9, 'r-silver.png', None),
        (10, 'r-ruby.png', None),
        (11, 'r-gold.png', None),
        (12, 'r-platin.png', None),
        (13, 'r-emerald_blue.png', (96, 153, 255)),
        (14, 'r-diamond_pink.png', None),
        (15, 'r-diamond_blue.png', None),
        (21, 'r-emerald_red.png', None),
        (22, 'r-patrickium.png', (209, 117, 250)),
        (23, 'r-emerald_blue.png', None),
        (24, 'r-uranium.png', None),
        (25, 'r-diamond_pink.png', (223, 185, 250)),
        (26, 'r-emerald_yellow.png', (255, 110, 71)),
    ]
    ore_overlays = []
    for index, (tile, name, color) in enumerate(ore_art):
        image = mineral(name)
        if color: image = tint(image, color)
        overlay = over(blank(), image, (1, 1))
        ore_overlays.append(overlay)
        for region, group in enumerate(REGION_GROUPS):
            art_id = ORE_FIRST + region*18 + index
            tiles[art_id] = over(tiles[128+region*4].copy(), overlay)
            groups[art_id] = group
        # Original ore IDs remain the gameplay/inventory IDs; their default
        # art is the upper-region version. Rendering selects by world row.
        tiles[tile] = tiles[ORE_FIRST+index].copy()
        groups[tile] = REGION_GROUPS[0]

    # Industrial barriers, props and a two-by-two surface supply depot.
    for tile, source in ((27, 62), (28, 63), (29, 25), (32, 42), (45, 85), (46, 58), (47, 100)):
        tiles[tile] = industrial(source)
        groups[tile] = 4
    tiles[48] = over(blank(), icon(2, 3, (7, 15)), (4, 1))
    tiles[49] = over(blank(), icon(2, 4, (10, 16)), (3, 0))
    tiles[57] = icon(4, 4)
    groups[48] = groups[49] = groups[57] = 4
    # BG1 decorations replace the sky tile: transparent structural frames
    # expose the black backdrop. Start with an opaque wall, then assemble a
    # continuous flat roof and facade before splitting into four metatiles.
    wall = industrial(0, (18, 18)).crop((0, 6, 18, 18))
    shop = wall.resize((32, 32), NEAREST)
    beam = fit(industrial(109, (18, 18)), (32, 4))
    post = fit(industrial(58, (18, 18)), (3, 25))
    over(shop, post, (0, 4))
    over(shop, post, (29, 4))
    over(shop, industrial(60, (13, 13)), (4, 10))
    over(shop, fit(industrial(27, (18, 18)), (9, 23)), (19, 6))
    over(shop, beam)
    over(shop, beam.resize((32, 3), NEAREST), (0, 29))
    for tile, x, y in ((64, 0, 0), (65, 16, 0), (80, 0, 16), (81, 16, 16)):
        tiles[tile] = shop.crop((x, y, x+16, y+16));groups[tile] = 4
    portal = industrial(27)
    over(portal, industrial(61, (8, 12)), (4, 2))
    for tile in (112, 113, 114):
        tiles[tile] = portal.copy();groups[tile] = 4
    # A single luminous mineral core, not a stack of cab/panel components.
    core = over(blank(),tint(mineral('r-diamond_blue.png',(14,14)),(184,248,255)),(1,1))
    tiles[30] = core;groups[30] = 4
    tiles[234]=tiles[48].copy();groups[234]=4
    # Assemble one continuous basalt plinth before splitting it into tiles.
    # Its solid silhouette agrees with the six mineable world cells.
    plinth=blank((48,32))
    for yy in range(2):
        for xx in range(3):over(plinth,tiles[143],(xx*16,yy*16))
    draw=ImageDraw.Draw(plinth)
    draw.rectangle((0,0,47,3),fill=(184,96,88,255))
    draw.line((0,4,47,4),fill=(55,28,30,255),width=2)
    draw.line((0,30,47,30),fill=(55,28,30,255),width=2)
    for yy in range(2):
        for xx in range(3):
            n=235+yy*3+xx;tiles[n]=plinth.crop((xx*16,yy*16,xx*16+16,yy*16+16));groups[n]=3

    # A small tracked vehicle assembled from Kenney's cab, panel and conveyor
    # components, plus the drill nose from acdrnx's CC0 item sprite.
    track = blank((54, 18))
    for i, n in enumerate((100, 101, 102)):over(track, industrial(n, (18, 18)), (i*18, 0))
    track = fit(track, (13, 5))
    drill = Image.open(SOURCE/'acdrnx-mining/item_drill.png').convert('RGBA')
    drill = drill.crop(drill.getbbox())
    nose = ImageOps.mirror(drill.crop((0, 0, drill.width//2, drill.height)))
    objects = []
    for n in range(13):
        upgraded = n >= 7
        frame = blank()
        over(frame, industrial(60 if not upgraded else 61, (8, 9)), (2, 2))
        over(frame, industrial(20 if not upgraded else 70, (8, 6)), (3, 7))
        over(frame, industrial(64 if not upgraded else 65, (3, 3)), (5, 0))
        tread = ImageChops.offset(track, 1 if n in (1, 8) else 0, 0)
        over(frame, tread, (1, 11))
        if n in (5, 11):
            over(frame, fit(nose.rotate(90, expand=True), (5, 7)), (10, 0))
        elif n in (6, 12):
            over(frame, fit(nose.rotate(-90, expand=True), (5, 7)), (10, 9))
        else:
            over(frame, fit(nose, (6, 7)), (10, 5 if n in (4, 10) else 6))
        if n in (3, 9):
            # Source torch flame serves as the small jump-thruster exhaust.
            over(frame, icon(2, 3, (3, 5)).crop((0, 0, 3, 3)), (2, 13))
        objects.append(frame)
    objects.extend([icon(4, 4), mineral('rock.png', (16, 16))])
    # Keep the existing code-native targeting brackets, under the repo license.
    reticle = blank();p=reticle.load()
    for y in range(16):
        for x in range(16):
            if ((x in (1,14) and (y<5 or y>10)) or (y in (1,14) and (x<5 or x>10))):p[x,y]=(29,43,83,255)
            if ((x in (0,15) and (y<5 or y>10)) or (y in (0,15) and (x<5 or x>10))):p[x,y]=(255,236,39,255)
    objects.append(reticle)
    # Frames 16..18: widening fractures with a pale edge and dark center.
    branches=[[(7,1),(6,5),(9,8),(7,12),(8,15)],
              [(1,6),(5,7),(9,8),(13,5)],
              [(9,8),(12,11),(15,12)]]
    for stage in range(3):
        frame=blank();draw=ImageDraw.Draw(frame)
        for branch in branches[:stage+1]:
            draw.line([(x+1,y) for x,y in branch],fill=(224,208,160,255),width=2)
            draw.line(branch,fill=(24,24,32,255),width=1)
        objects.append(frame)
    # Frames 19..20: small fragments expanding away from the impact.
    for spread in (3,6):
        frame=blank();draw=ImageDraw.Draw(frame)
        for x,y in ((8-spread,7-spread),(8+spread,6-spread),(7-spread,8+spread),(8+spread,8+spread)):
            draw.rectangle((x,y,x+1,y+1),fill=(224,208,160,255))
        objects.append(frame)
    # Frame 21: short red corner brackets; leave the rock and drill visible.
    frame=blank();p=frame.load()
    for y in range(16):
        for x in range(16):
            if ((x in (1,14) and (y<4 or y>11)) or (y in (1,14) and (x<4 or x>11))):p[x,y]=(29,43,83,255)
            if ((x in (0,15) and (y<4 or y>11)) or (y in (0,15) and (x<4 or x>11))):p[x,y]=(255,96,72,255)
    objects.append(frame)
    # Frame 22: the recovered core; 23..24: soft, non-flashing sparks.
    objects.append(core.copy())
    for size in (2,4):
        frame=blank();draw=ImageDraw.Draw(frame)
        draw.line((8-size,8,8+size,8),fill=(96,208,200,255))
        draw.line((8,8-size,8,8+size),fill=(248,232,176,255));objects.append(frame)
    # Title-screen drill rig, assembled at presentation size from the same
    # CC0 components as the player, without enlarging the gameplay sprite.
    rig=Image.new('RGBA',(64,48),(8,8,16,255))
    over(rig,industrial(60,(32,32)),(6,0))
    over(rig,industrial(20,(32,20)),(9,19))
    over(rig,industrial(64,(9,9)),(15,0))
    over(rig,fit(nose,(24,27)),(40,12))
    for i,n in enumerate((100,101,102)):
        over(rig,industrial(n,(18,16)),(2+i*18,32))
    for y in range(3):
        for x in range(4):
            tile=216+y*4+x
            tiles[tile]=rig.crop((x*16,y*16,x*16+16,y*16+16));groups[tile]=4
    return tiles, groups, objects, ore_overlays


def palette_pack(images, count=15):
    # Reserve color zero for transparency. Quantize opaque colors only, with
    # no dithering so native 16x16 edges and small mineral facets stay crisp.
    pixels = [rgb[:3] for im in images for rgb in im.getdata() if rgb[3] >= 128]
    # Repeated stone backgrounds must not crowd small, saturated ore facets
    # out of the palette. Cap repeated-color weight before median-cut.
    pixels=[color for color,count in Counter(pixels).items() for _ in range(min(count,12))]
    sample = Image.new('RGB', (max(1, len(pixels)), 1))
    if pixels:sample.putdata(pixels)
    reduced = sample.quantize(colors=count, method=Image.Quantize.MEDIANCUT)
    palette = reduced.getpalette()[:count*3]
    palette += palette[-3:] * ((count*3-len(palette))//3)
    colors = [(0,0,0)] + [tuple((v//8)*8 for v in palette[i:i+3]) for i in range(0,count*3,3)]
    return colors, palette_pixels(images, colors)


def palette_pixels(images, colors):
    count = len(colors)-1
    reference = Image.new('P', (1,1))
    # Pad with the last valid color, not black, to avoid allocating index 16+.
    reference.putpalette([v for c in colors[1:] for v in c] + list(colors[-1])*(256-count))
    result=[]
    for im in images:
        ids=list(im.convert('RGB').quantize(palette=reference,dither=Image.Dither.NONE).getdata())
        ids=[(min(i,count-1)+1) if rgba[3]>=128 else 0 for i,rgba in zip(ids,im.getdata())]
        result.append(ids)
    return result


def export_graphics(planar):
    OUT.mkdir(parents=True,exist_ok=True)
    tiles, groups, objects, ore_overlays = make_art()
    colors=[(0,0,0)]*256; tile_pixels=[None]*256
    # Four rock shades vary by biome; eleven mineral shades stay identical
    # across all four palettes. Composite indices after quantization so an
    # ore's exposed backing exactly matches the neighboring regional rock.
    mineral_colors, mineral_pixels = palette_pack(ore_overlays, 11)
    for group in (0,2,3,4,6,7):
        ids=[i for i,g in enumerate(groups) if g==group]
        if group in REGION_GROUPS:
            region = REGION_GROUPS.index(group)
            rock_ids = list(range(128+region*4,132+region*4))
            rock_colors, rock_pixels = palette_pack([tiles[i] for i in rock_ids], 4)
            palette = rock_colors + mineral_colors[1:]
            packed = palette_pixels([tiles[i] for i in ids], palette)
        else:
            palette, packed=palette_pack([tiles[i] for i in ids])
        colors[group*16:group*16+16]=palette
        for i,p in zip(ids,packed):tile_pixels[i]=p
        if group in REGION_GROUPS:
            for i,p in zip(rock_ids,rock_pixels):tile_pixels[i]=p
            tile_pixels[228+region]=palette_pixels([tiles[228+region]],rock_colors)[0]
            if region==3:
                for n in range(235,241):tile_pixels[n]=palette_pixels([tiles[n]],rock_colors)[0]
            for index,ore in enumerate(mineral_pixels):
                pixels = [mineral+4 if mineral else rock for mineral,rock in zip(ore,rock_pixels[0])]
                tile_pixels[ORE_FIRST+region*18+index] = pixels
                if region==0:tile_pixels[ORE_IDS[index]]=pixels
    obj_palette=OBJECT_PALETTE;obj_pixels=palette_pixels(objects,obj_palette)
    colors[128:144]=obj_palette
    gfx=bytearray(128);indices=[];cache={bytes(256):0}
    for n,p in enumerate(tile_pixels):
        key=bytes(p)
        if key not in cache:
            cache[key]=len(gfx)//32
            for yy,xx in ((0,0),(0,8),(8,0),(8,8)):
                gfx+=planar([p[(yy+y)*16+xx+x] for y in range(8) for x in range(8)])
        indices.append(cache[key]|(groups[n]<<10))
    # BG2 starts at byte $4000, so the background atlas must stay below that.
    assert len(gfx)<=0x4000
    assert len(obj_pixels)<=32
    obj=bytearray(4096)
    for n,p in enumerate(obj_pixels):
        base=(n//8)*32+(n%8)*2
        for q,off in enumerate((0,1,16,17)):
            yy,xx=(q//2)*8,(q%2)*8
            obj[(base+off)*32:(base+off+1)*32]=planar([p[(yy+y)*16+xx+x] for y in range(8) for x in range(8)])
    preview=blank((256,256));raw=blank((256,256))
    for n,p in enumerate(tile_pixels):
        im=blank();im.putdata([(*colors[groups[n]*16+i],255 if i else 0) for i in p])
        preview.paste(im,((n%16)*16,(n//16)*16));raw.paste(tiles[n],((n%16)*16,(n//16)*16))
    preview.save(OUT/'terrain.png');raw.save(OUT/'terrain-source.png')
    sheet=blank((len(obj_pixels)*16,16))
    for n,p in enumerate(obj_pixels):
        im=blank();im.putdata([(*obj_palette[i],255 if i else 0) for i in p]);sheet.paste(im,(n*16,0))
    sheet.save(OUT/'machine.png')
    (OUT/'manifest.json').write_text(json.dumps(dict(tile_size=16,object_frames=len(objects),groups=groups,
        sources='../cc0/manifest.json',background_bytes=len(gfx),palette_banks=[0,2,3,4,6,7],
        regions=['warm upper rock','blue shale','green crystal rock','red basalt'],
        region_tile_ids=list(range(128,144)),
        boulder_tile_ids=list(range(228,232)),
        feedback_frames=dict(cracks=[16,17,18],debris=[19,20],blocked=21,core=22,sparks=[23,24]),
        regional_ore_tile_ids=list(range(ORE_FIRST,ORE_FIRST+72)),
        ore_palette='Four biome rock shades and eleven shared mineral shades; backgrounds match regional dirt pixel-for-pixel.',
        adaptation='Cropped, nearest-neighbor scaled, recolored, assembled and quantized from CC0 source art.'),indent=2)+'\n')
    return gfx, indices, obj, colors
