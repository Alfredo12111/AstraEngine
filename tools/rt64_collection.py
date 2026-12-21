"""Photographic settings for the RT-64 collection. Inputs to Astra only."""
# Name, scene camera, live second, width in pixels, exposure, weather overrides.
# The smaller grid in the contact print leaves the type especially legible.
GALLERY = (
    ('01-winter-watch', 'winter', 36, 5120, 2.15, '--snow .78 --fog 1.37 --sky-scale .764'),
    ('02-access-road', 'road', 79, 3200, 1.92, '--fog 1.27 --wind .69'),
    ('03-gatehouse', 'checkpoint', 25, 3200, 2.18, '--sky-scale .81'),
    ('04-field-van', 'motorpool', 12, 3200, 2.23, '--sky-scale .82 --snow .49'),
    ('05-night-shift', 'laboratory', 49, 3200, 2.27, '--sky-scale .84 --snow .81'),
    ('06-reflector', 'aperture', 73, 3840, 1.89, '--snow .41 --fog 1.15'),
    ('07-secondary', 'receiver', 31, 3200, 2.02, '--snow .37 --sky-scale .8'),
    ('08-elevation-drive', 'trunnion', 12, 3200, 2.41, '--snow .41 --sky-scale .92 --contrast 1.29'),
    ('09-the-other-side', 'trellis', 10, 3840, 2.23, '--sky-scale .88 --contrast 1.34'),
    ('10-the-call', 'motherland', 68, 3840, 2.09, '--sky-scale .788 --snow .71 --fog 1.43'),
    ('11-stone-and-wind', 'portrait', 25, 3200, 2.42, '--sky-scale .88 --contrast 1.26 --snow .46 --eye 108,69.4,-166.6 --target 97.3,67.52,-187.5 --fov 22.4'),
    ('12-the-reserve', 'reserve', 32, 3200, 1.98, '--fog 1.37 --snow .71'),
    ('13-sealed', 'closure', 11, 3200, 2.18, '--sky-scale .8'),
    ('14-curtain', 'duga', 77, 3840, 2.05, '--fog 1.17 --sky-scale .79'),
    ('15-footings', 'footings', 73, 3200, 2.21, '--snow .72 --sky-scale .8'),
    ('16-wire-baskets', 'cages', 54, 3200, 2.06, '--snow .41 --sky-scale .77'),
    ('17-high-passage', 'passing', 36, 3840, 1.89, '--fog 1.17 --snow .48'),
    ('18-over-the-clouds', 'turboprop', 6, 3200, 1.93, '--snow .25 --fog .91 --cloud-base 296'),
    ('19-last-light', 'boiler', 84, 3200, 1.81, '--snow 1.1 --fog 1.59 --daylight .74'),
    ('20-contact-print', 'winter', 2, 2560, 1.94, '--snow .68 --fog 1.28'),
    ('21-contra-rotation', 'turboprop', 53.35, 3200, 2.49, '--snow .29 --fog .97 --cloud-base 296 --daylight .96 --fov 32.1 --contrast 1.42 --sky-scale .81'),
    ('22-the-windbreak', 'winter', 31, 3200, 2.47, '--eye -30,3.8,61 --target -48,7.35,48 --fog 1.49 --fov 53 --sky-scale .85 --snow .71 --contrast 1.26'),
    ('23-the-last-watch', 'perimeter', 39.1, 3840, 2.51, '--fog 1.37 --eye 74.75,1.56,-49 --target 79.8,7.88,-63 --fov 57 --snow .48 --sky-scale .81 --contrast 1.28'),
    ('24-beyond-the-basin', 'assembly', 92, 3840, 2.36, '--fog 1.47 --snow .53 --contrast 1.34 --fov 70 --sky-scale .83'),
)

SIZES = {'1080': (1920, 1080), '1440': (2560, 1440), '2160': (3840, 2160), 'ultrawide': (3440, 1440)}

def label(size):
    return 'rt64-' + str(size) + ('' if size == 'ultrawide' else 'p')

def still_paths():
    """Names of all reproducible RT-64 PNGs, relative to the project root."""
    return {'gallery/rt64/'+item[0]+'.png' for item in GALLERY} | {
        'wallpaper/rt64/'+label(size)+'.png' for size in SIZES}

def recipe(item):
    name, camera, clock, width, exposure, extra = item
    pitch = (8, 15) if name == '20-contact-print' else (5, 9)
    return ['--scene','rt64','--preset',camera,'--time',clock,'--width',width,'--height',width*9//16,
            '--glyph-width',pitch[0],'--glyph-height',pitch[1],'--exposure',exposure,
            '--quality','ultra','--spp',36 if width==5120 else 24,'--bounces',6,'--air-steps',24,
            '--full-lod',*extra.split()]

def inspect_ink(grid):
    """Check the uncompressed image data before any video conversion."""
    if grid['background']!='000000':
        raise ValueError('Non-black canvas')
    colors=grid['rgb']
    if len(colors)!=grid['rows'] or len(grid['text'])!=grid['rows']:
        raise ValueError('Incomplete grid')
    accents=0
    for text,ink in zip(grid['text'],colors):
        if len(ink)!=6*grid['columns'] or len(text)!=grid['columns']:
            raise ValueError('Incomplete grid line')
        row=bytes.fromhex(ink)
        for r,g,b in zip(row[0::3],row[1::3],row[2::3]):
            if r==g==b:
                continue
            if not (r>g>=b and g<r*.23 and b<r*.20):
                raise ValueError(f'Unexpected ink {r}, {g}, {b}')
            accents+=1
    if accents>max(12,grid['columns']*grid['rows']*.006):
        raise ValueError('Excessive colored area')
    return accents

# View, start in simulation seconds, shot duration and in-engine overrides.
# The field camera watches the real crossing. The two airframe studies
# use the moving reference frame, showing the articulated propeller hubs.
FILM = (
    ('approach', 6, 8, '--fog 1.41 --snow .76'),
    ('checkpoint', 16, 4, '--sky-scale .84 --snow .81'),
    ('motorpool', 16, 4, '--sky-scale .84 --snow .49 --exposure 2.26'),
    ('rounds', 9, 6, '--sky-scale .88 --snow .81 --contrast 1.42 --exposure 2.34'),
    ('trunnion', 64, 4, '--sky-scale .91 --exposure 2.37 --contrast 1.32 --snow .34'),
    ('assembly', 53, 8, '--sky-scale .9 --contrast 1.3 --snow .45 --exposure 2.36 --fov 58'),
    ('receiver', 23, 4, '--sky-scale .78 --snow .38 --exposure 1.97'),
    ('aperture', 69, 5, '--snow .37 --exposure 1.97'),
    ('barrow', 15, 7, '--snow .72 --fog 1.49 --contrast 1.42'),
    ('portrait', 21, 4, '--sky-scale .88 --contrast 1.26 --snow .46 --exposure 2.42 --eye 108,69.4,-166.6 --target 97.3,67.52,-187.5 --fov 22.4'),
    ('reserve', 19, 5, '--snow .71 --exposure 1.94'),
    ('closure', 27, 4, '--sky-scale .81 --snow .88'),
    ('drift', 25, 7, '--snow .69 --fog 1.2 --sky-scale .78'),
    ('duga', 87, 5, '--fog 1.17 --sky-scale .78'),
    ('formation', 7, 4, '--fog .99 --daylight .87 --cloud-base 287'),
    ('turboprop', 51.5, 7, '--snow .29 --fog .97 --cloud-base 296 --daylight .96 --fov 36 --exposure 2.49 --contrast 1.42 --sky-scale .81'),
    ('winter', 31, 11, '--snow .78'),
    ('trellis', 62, 6, '--sky-scale .88 --snow .86 --fog 1.41 --contrast 1.35'),
)
