"""The underground river, in native shots. No transitions or overlays.

Each tuple specifies a camera, scene time, shot duration in seconds, and
optional renderer settings. Keep the moving shots inside the authored route.
"""
FILM = (
    ('passage', 8, 9, ''),
    ('spring', 23, 6, ''),
    ('foxfire', 29, 4, ''),
    ('grotto', 33, 5, ''),
    ('spar', 39, 5, ''),
    ('passage', 88, 8, ''),
    ('forest', 28, 5, ''),
    ('cleavage', 34, 4, ''),
    ('drift', 14, 8, ''),
    ('soundings', 24, 5, ''),
    ('drift', 91, 7, ''),
    ('race', 39, 9, ''),
    ('plunge', 24, 6, ''),
    ('passage', 179, 8, ''),
    ('vault', 34, 4, ''),
    ('rift', 43, 5, ''),
    ('overlook', 48, 5, ''),
    ('tide', 145, 10, ''),
)

# A set of 24 prints with one exposure per camera. Choices are specified in
# scene seconds so the same view is available in the CLI and the application.
# Position on the path matters even when the geometry is stationary.
# Name, camera, time, output width, optional native settings.
GALLERY = (
    ('01-the-confluence', 'confluence', 26, 3840, ''),
    ('02-between-the-islands', 'narrows', 63, 3200, ''),
    ('03-first-drops', 'spring', 26, 3200, ''),
    ('04-rimstone-pool', 'grotto', 36, 3200, ''),
    ('05-foxfire', 'foxfire', 54, 3200, '--exposure 3.41 --contrast 1.41'),
    ('06-chlorite-crown', 'spar', 41, 3200, ''),
    ('07-selenite-forest', 'forest', 29, 3840, ''),
    ('08-cleavage', 'cleavage', 36, 3200, ''),
    ('09-slow-crossing', 'tide', 117, 3200, ''),
    ('10-under-the-mirror', 'submerged', 52, 3840, ''),
    ('11-flooded-arch', 'soundings', 27, 3200, ''),
    ('12-below-the-waterline', 'drift', 94, 3200, ''),
    ('13-the-eastern-weir', 'tributary', 74, 3200, ''),
    ('14-cathedral-falls', 'veil', 21, 3840, ''),
    ('15-under-the-cataract', 'plunge', 27, 3200, ''),
    ('16-shore-to-falls', 'passage', 225, 3840, '--exposure 3.37 --contrast 1.46'),
    ('17-the-headwaters', 'headwaters', 33, 3200, ''),
    ('18-above-the-rapids', 'race', 86, 3200, '--exposure 3.06 --contrast 1.46'),
    ('19-the-high-vault', 'cathedral', 8, 3200, ''),
    ('20-hanging-gardens', 'vault', 36, 3200, ''),
    ('21-the-great-rift', 'rift', 46, 3840, ''),
    ('22-the-last-descent', 'outfall', 125, 3200, ''),
    ('23-rim-of-the-caldera', 'overlook', 49, 3840, ''),
    ('24-still-waters', 'wallpaper', 84, 2560, '--palette silver --glyph-width 8 --glyph-height 15'),
)

SIZES = {'1080': (1920, 1080), '1440': (2560, 1440), '2160': (3840, 2160), 'ultrawide': (3440, 1440)}


def label(size):
    return 'selenite-' + size + ('' if size == 'ultrawide' else 'p')


def still_paths():
    return {'gallery/crystal-cavern/' + item[0] + '.png' for item in GALLERY} | {
        'wallpaper/crystal-cavern/' + label(size) + '.png' for size in SIZES}


def print_settings(camera, instant, width, height):
    return ['--scene', 'crystal-cavern', '--preset', camera, '--time', instant,
            '--width', width, '--height', height, '--quality', 'ultra', '--no-loop',
            '--spp', 18, '--mist-steps', 24, '--interfaces', 8, '--full-lod']


def recipe(item):
    _, camera, instant, width, extra = item
    args = print_settings(camera, instant, width, width*9//16)
    if '--glyph-width' not in extra:
        args.extend(['--glyph-width', 5, '--glyph-height', 9])
    return [*args, *extra.split()]


def wallpaper(size):
    return print_settings('confluence', 26, *SIZES[size])


def crossing(size):
    width, height = SIZES[size]
    return ['--scene', 'crystal-cavern', '--preset', 'tide', '--quality', 'fine',
            '--width', width, '--height', height, '--duration', 190, '--loop',
            '--loop-history', 24, '--fps', 24, '--crf', 14]
