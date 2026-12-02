"""Create authored KSM 2.3 fixtures only inside this checkout's build/qa tree.

All music is zero PCM; the generated movie contains no audio stream. These are
synthetic coverage charts, not player records or input-latency measurements.
"""
from pathlib import Path
import argparse, hashlib, json, subprocess, wave

ROOT = Path(__file__).resolve().parents[1]
OFFICIAL_SHA = '1c771e490c5ea8022b15426d5426f030390d6e1a63ca40e41a3c214dce526cfb'


def owned(path):
    path = path.resolve()
    if not path.is_relative_to((ROOT / 'build').resolve()):
        raise ValueError('Fixture output must be inside this checkout/build')
    return path


def prepare(destination, ffmpeg):
    destination = owned(destination)
    destination.mkdir(parents=True, exist_ok=True)
    (destination / 'migration230-fixture').write_text('Owned synthetic 2.3.0 fixture; no user data.\n')
    media = destination / 'migration230'
    media.mkdir(exist_ok=True)
    with wave.open(str(media / 'silent.wav'), 'wb') as audio:
        audio.setnchannels(2)
        audio.setsampwidth(2)
        audio.setframerate(44100)
        audio.writeframes(b'\0' * (44100 * 4 * 16))
    # No audio source, no audio stream, no audio device initialization.
    subprocess.run([str(ffmpeg), '-hide_banner', '-loglevel', 'error', '-y',
                    '-f', 'lavfi', '-i', 'testsrc2=size=320x240:rate=12:duration=2',
                    '-an', '-c:v', 'libx264', '-pix_fmt', 'yuv420p',
                    '-movflags', '+faststart', str(media / 'pattern.mp4')], check=True)
    from PIL import Image, ImageDraw
    jacket = Image.new('RGB', (128, 128), (20, 40, 75))
    draw = ImageDraw.Draw(jacket)
    draw.rectangle((8, 8, 119, 119), outline=(60, 220, 255), width=3)
    draw.text((18, 48), 'KSM 2.3 QA', fill=(255, 255, 255))
    jacket.save(media/'fixture-jacket.png')
    cases = [
        ('baseline', {}, [], {}, 3.0),
        ('wipe_lower', {}, ['highway_wipe=50'], {'highwayWipe': 50}, 3.0),
        ('wipe_upper', {}, ['highway_wipe=-50'], {'highwayWipe': -50}, 3.0),
        ('wipe_full', {}, ['highway_wipe=100'], {'highwayWipe': 100}, 3.0),
        ('rotation_independent', {}, ['rotation_deg_highway=18', 'rotation_deg_jdgline=-12', 'rotation_deg_layer=25'],
         {'rotationDegHighway': 18, 'rotationDegJdgline': -12, 'rotationDegLayer': 25}, 3.0),
        ('custom_camera', {}, [], {'rotationDegHighway': 20, 'rotationDegJdgline': -10, 'rotationDegLayer': 30, 'highwayWipe': 30}, 3.0),
        ('movie_behind', {'v': '../pattern.mp4', 'v_loop': '1', 'v_placement': 'behind_layer'}, [], {}, 3.0),
        ('movie_front', {'v': '../pattern.mp4', 'v_loop': '1', 'v_placement': 'in_front_of_layer'}, [], {}, 3.0),
        ('movie_additive', {'v': '../pattern.mp4', 'v_loop': '1', 'v_placement': 'in_front_of_layer', 'v_blend_mode': 'additive', 'v_opacity': '50'}, [], {}, 3.0),
        ('movie_transformed', {'v': '../pattern.mp4', 'v_loop': '1', 'v_placement': 'in_front_of_layer', 'v_scale': '65', 'vx': '10', 'vy': '-10', 'v_rotation': '3'}, ['rotation_deg=15', 'rotation_deg_layer=35'], {'rotationDeg':15, 'rotationDegLayer':35}, 3.0),
        ('movie_loop', {'v': '../pattern.mp4', 'v_loop': '1', 'v_placement': 'in_front_of_layer'}, [], {}, 5.0),
        ('movie_ended', {'v': '../pattern.mp4', 'v_loop': '0', 'v_placement': 'in_front_of_layer'}, [], {}, 5.0),
        ('movie_offset_fullscreen', {'v': '../pattern.mp4', 'vo': '-1250', 'v_loop': '1', 'v_placement': 'in_front_of_layer'}, [], {}, 3.0),
        ('movie_offset_panel', {'v': '../pattern.mp4', 'vo': '-1250', 'v_loop': '1'}, [], {}, 3.0),
    ]
    manifest = {'schema':1, 'upstream':'2.3.0', 'source':'synthetic authored KSH',
                'physicalTimingOrPerformanceClaim':False, 'cases':[]}
    for name, extra, options, expected, capture in cases:
        expected = {key: expected.get(key, 0.0) for key in ('rotationDeg', 'rotationDegHighway', 'rotationDegJdgline', 'rotationDegLayer', 'highwayWipe')}
        folder = media / name
        folder.mkdir(exist_ok=True)
        header = dict(title='KSM 2.3 ' + name, artist='Synthetic visual QA', effected='No player data',
                      difficulty='extended', level='10', t='120', m='../silent.wav', jacket='../fixture-jacket.png', o='0',
                      bg='desert', layer='arrow', ver='171')
        header.update(extra)
        lines = [f'{key}={value}' for key, value in header.items()] + ['--']
        for measure in range(6):
            if measure == 0:
                lines += options
            if name == 'custom_camera' and measure == 1:
                lines.append('cam_play=Orbit;192;1')
            for row in range(32):
                bt = ['0'] * 4
                if row % 4 == 0:
                    bt[(row // 4) % 4] = '1'
                if row < 8:
                    bt[2] = '2'
                fx = '10' if row < 12 else ('02' if row == 16 else '00')
                laser = ('0o' if row == 0 else 'o0' if row == 1 else '::' if row < 24 else '--')
                lines.append(''.join(bt) + '|' + fx + '|' + laser)
            lines.append('--')
        if name == 'custom_camera':
            lines.append('#define_cam Orbit rotation_deg_highway=0:0,192:40;rotation_deg_jdgline=0:0,192:-20;rotation_deg_layer=0:0,192:60;highway_wipe=0:0,192:60;slam_shake=0;flip_by_direction=0')
        chart = folder / 'chart.ksh'
        chart.write_text('\n'.join(lines) + '\n', encoding='utf-8-sig')
        manifest['cases'].append(dict(name=name, chart=chart.relative_to(destination).as_posix(), captureSeconds=capture,
                                      expected=expected, movie=bool(extra.get('v')), header=extra,
                                      globalOffsetMs=125 if name.startswith('movie_offset_') else 0,
                                      expectedMovieStartSec=1.125 if name.startswith('movie_offset_') else 0.0,
                                      sha256=hashlib.sha256(chart.read_bytes()).hexdigest()))
    manifest['assets'] = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (media/'silent.wav',media/'pattern.mp4',media/'fixture-jacket.png')}
    (destination / 'migration230-cases.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    return manifest


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('destination', type=Path)
    p.add_argument('--ffmpeg', type=Path, required=True)
    a = p.parse_args()
    print(json.dumps(prepare(a.destination, a.ffmpeg), indent=2))
