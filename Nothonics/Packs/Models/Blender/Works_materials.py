"""Three materials for the works and the buildings: Works_Water (clear, with light on its ground), Works_Pane (old glass with a warm light behind it) and Works_PaneDay (the same glass from inside, by day). bl.sh Works_materials.py"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
N = 512; r = np.random.RandomState(4); fx, fy = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N); F = np.hypot(fx, fy)
def cloud(size, wide=.5, stretch=1.):
    """Noise without seams whose spots are about 1 / size of the picture wide, from -1 to 1."""
    f = np.hypot(fx * stretch, fy); a = np.real(np.fft.ifft2(np.fft.fft2(r.normal(size=(N, N))) * np.exp(-((np.log(np.maximum(f, .3) / size)) / wide) ** 2))); a -= a.mean(); return np.clip(a / a.std() / 2.2, -1, 1)
def save(folder, name, a):
    a = np.clip(a, 0, 1); a = np.dstack([a, np.ones((N, N))])[::-1]; i = bpy.data.images.new(name, N, N); i.colorspace_settings.name = 'sRGB' if name == 'Color' else 'Non-Color'; i.pixels.foreach_set(a.astype(np.float32).ravel()); s = bpy.context.scene.render.image_settings; s.file_format = 'JPEG'; s.quality = 88; i.filepath_raw = os.path.join(folder, name + '.jpg'); i.file_format = 'JPEG'; i.save(); bpy.data.images.remove(i)
def write(name, color, height, rough, strength, info):
    d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength; gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength; n = np.dstack([-gx, gy, np.ones((N, N))]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    save(d, 'Color', color); save(d, 'Normal', n * .5 + .5); save(d, 'ORM', np.dstack([np.ones((N, N)), np.full((N, N), rough) if np.isscalar(rough) else rough, np.zeros((N, N))])); json.dump(info, open(os.path.join(d, 'material.json'), 'w'), indent=1); print('##', name)
mix = lambda a, b, t: np.array(a) * (1 - t[..., None]) + np.array(b) * t[..., None]
a, b = cloud(5, .35), cloud(7, .35); net = np.maximum(np.exp(-(a * 5.5) ** 2), .8 * np.exp(-(b * 6.) ** 2)); deep = cloud(2, .5) * .5 + .5; c = mix((.13, .36, .40), (.24, .52, .53), deep); c = mix(c, (.72, .88, .84), net * (.25 + .4 * deep)); write('Works_Water', c, cloud(4, .5) + .35 * cloud(11, .4), .07, 7., {'meters': 1.2, 'normalScale': .6})
a = cloud(3, .6); s = cloud(9, .5, 4.); g = np.clip(a * .5 + .5 + s * .2, 0, 1); write('Works_Pane', mix((.50, .39, .22), (.86, .72, .46), g), cloud(4, .5) + .3 * s, .16, 5., {'meters': .8, 'emissive': [.16, .105, .045], 'normalScale': .5})
a = cloud(2, .6); s = cloud(9, .5, 4.); g = np.clip(a * .5 + .5 + s * .2, 0, 1); write('Works_PaneDay', mix((.55, .66, .74), (.86, .92, .95), g), cloud(4, .5) + .3 * s, .16, 5., {'meters': .8, 'emissive': [.42, .47, .5], 'normalScale': .5})
