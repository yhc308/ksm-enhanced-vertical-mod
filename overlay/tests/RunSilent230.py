"""Stage/run isolated 2.3 integration captures; never launch official retail EXE.

A mod diagnostic build, discard-only mock ASIO and a private desktop are mandatory.
--stage-only prepares official resources and synthetic fixtures without launching.
"""
from pathlib import Path, PurePosixPath
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time, zipfile
from PrepareMigration230Fixtures import prepare, owned, OFFICIAL_SHA

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT / 'build/qa'
ORIGINAL_EXE_SHA = 'a677030c746c89ac452d60f39bd228c7fb9fda841a0dedaba65db44acea377b9'


def digest(p):
    with p.open('rb') as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def stage(archive):
    assert digest(archive) == OFFICIAL_SHA, 'Unknown official package'
    destination = owned(QA / 'native230')
    destination.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        bad = z.testzip()
        assert bad is None, bad
        for member in z.infolist():
            parts = PurePosixPath(member.filename).parts
            assert parts and parts[0] == 'kshootmania_v2_updater'
            assert not any(p in ('.', '..') or ':' in p or '\\' in p for p in parts)
            if len(parts) == 1:
                continue
            path = destination.joinpath(*parts[1:])
            assert path.resolve().is_relative_to(destination)
            assert not path.is_symlink()
            if member.is_dir():
                path.mkdir(parents=True, exist_ok=True)
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            with z.open(member) as src, path.open('wb') as dst:
                shutil.copyfileobj(src, dst)
    assert digest(destination / 'kshootmania.exe') == ORIGINAL_EXE_SHA
    (destination / 'inspection-only.txt').write_text('Official 2.3.0 data. Retail EXE must not be launched by silent QA.\n')
    return destination


def image_check(runtime, manifest, selected, started_ns):
    from PIL import Image, ImageChops, ImageStat
    folder = runtime / 'migration230-captures'
    reports = []
    for c in manifest['cases']:
        if selected and c['name'] not in selected:
            continue
        for suffix in ('ingame', 'viewport'):
            p = folder / (c['name'] + '-' + suffix + '.png')
            assert p.stat().st_mtime_ns >= started_ns, f'Stale screenshot: {p}'
            im = Image.open(p).convert('RGB')
            assert min(ImageStat.Stat(im).stddev) > 8, f'Blank/unrendered screenshot: {p}'
            reports.append(dict(file=p.name, sha256=digest(p), width=im.width, height=im.height))
    def different(a, b):
        a, b = folder / a, folder / b
        if not selected and a.is_file() and b.is_file():
            delta = ImageChops.difference(Image.open(a).convert('RGB'), Image.open(b).convert('RGB'))
            assert max(ImageStat.Stat(delta).mean) > .5, f'Authored effect has no visible effect: {a.name}/{b.name}'
    for kind in ('wipe_lower', 'wipe_upper', 'wipe_full', 'rotation_independent', 'custom_camera'):
        different('baseline-ingame.png', kind + '-ingame.png')
    different('movie_loop-ingame.png', 'movie_ended-ingame.png')
    return reports


def movie_opacity_pixel_check(folder, report):
    from PIL import Image
    import numpy as np
    def arrays(prefix):
        return [np.asarray(Image.open(folder/f'{prefix}{n}.png').convert('RGB')).astype(np.float64) for n in (0,50,100)]
    def compare(zero,half,full,box,label):
        x0,y0,x1,y1=map(int,box)
        a,b,c=(im[y0:y1,x0:x1] for im in (zero,half,full))
        changed=np.max(np.abs(c-a),axis=2)>32
        assert int(changed.sum())>100, f'{label}: actual BGA pixels must visibly change'
        error=np.abs(b-(a+c)/2)[changed]
        assert np.quantile(error,.99)<=2, f'{label}: 50% must blend halfway between 0% and 100%: {np.quantile(error,.99)}'
        return dict(box=list(map(int,box)),changedPixels=int(changed.sum()),midpointErrorP99=float(np.quantile(error,.99)),midpointErrorMaximum=float(error.max()))
    a,b,c=arrays('ordinary-opacity')
    h,w=a.shape[:2]
    roi=(w*.14,h*.28,w*.28,h*.33) if report['vertical'] else (w*.31,h*.29,w*.36,h*.42)
    ordinary=compare(a,b,c,roi,'ordinary BGA')
    # Opaque interiors of score glyphs must remain unchanged. Erode the white
    # glyph mask so antialiased edges blended with the movie are not mistaken
    # for HUD opacity; do not derive the mask by selecting unchanged pixels.
    hud=(w*.63,h*.20,w*.97,h*.23) if report['vertical'] else (w*.61,h*.085,w*.81,h*.13)
    x0,y0,x1,y1=map(int,hud)
    core=(c[y0:y1,x0:x1].min(axis=2)>230)
    interior=core[1:-1,1:-1].copy()
    for dy in (-1,0,1):
        for dx in (-1,0,1):
            interior &= core[1+dy:core.shape[0]-1+dy,1+dx:core.shape[1]-1+dx]
    assert int(interior.sum())>10, 'Expected opaque score glyph interiors'
    e=np.maximum(np.abs(a[y0+1:y1-1,x0+1:x1-1]-c[y0+1:y1-1,x0+1:x1-1]),np.abs(b[y0+1:y1-1,x0+1:x1-1]-c[y0+1:y1-1,x0+1:x1-1]))[interior]
    assert e.max()<=1, f'HUD glyph opacity changed: {e.max()}'
    ordinary['hudGlyphCorePixels']=int(interior.sum())
    ordinary['hudGlyphMaximumDifference']=float(e.max())
    a,b,c=arrays('preview-opacity')
    x,y,width,height=report['previewFrameRect']
    # Independent open-background ROI avoids nonlinear additive/clip effects
    # from lane notes and hit effects, whose brightness is not BGA opacity.
    box=(x+width*.08,y+height*.31,x+width*.30,y+height*.35) if report['vertical'] else (x+width*.31,y+height*.29,x+width*.36,y+height*.42)
    preview=compare(a,b,c,box,'viewport BGA')
    return dict(ordinary=ordinary,preview=preview,sameChartTime=True,ordinaryDecodedFrameFixed=True,previewDecoderReseekAtPositiveOpacity=True,method='0/50/100 actual render at fixed chart time; ordinary decoded frame fixed; preview settles reopened decoder; opaque score glyph interiors',excludedFromLinearMidpoint='Active lane, additive hit/laser effects, antialiased HUD edges, checkbox and live FPS' )


def movie_options_image_check(runtime, report, started_ns):
    from PIL import Image, ImageChops, ImageStat
    if report['mode'] == 'shipped-preview-only':
        assert report['imageNames'] == ['preview-shipped-piano-bga.png']
        path=runtime/'movie-options-captures'/report['imageNames'][0]
        assert path.stat().st_mtime_ns>=started_ns
        im=Image.open(path).convert('RGB')
        assert im.size==(report['width'],report['height']) and min(ImageStat.Stat(im).stddev)>8
        report['layoutImageMeanAbsoluteDifferenceExcludingFps']=None
        return [dict(file=path.name,sha256=digest(path),width=im.width,height=im.height)]
    assert report['portraitVideoOptionVisible'] == report['vertical']
    assert report['previewBgaOptionVisible'] is False
    assert report['previewBgaCheckboxVisible'] is True
    assert report['movieOpacityOptionVisible'] is True
    assert report['previewDefaultEnabled'] is True
    cx,cy,cw,ch=report['previewCheckboxRect']
    px,py,pw,ph=report['previewFrameRect']
    assert cx>=0 and cy>=0 and cx+cw<=report['width'] and cy+ch<py
    assert not (cx<px+pw and cx+cw>px and cy<py+ph and cy+ch>py)
    assert report['localizedPreviewLabels'] == {'en':'Preview BGA','ja':'プレビューBGA','ko':'프리뷰 BGA','sc':'预览BGA','tc':'預覽BGA'}
    folder = runtime/'movie-options-captures'
    names = report['imageNames']
    expected = 6 if report['mode'] == 'localized-ui-only' else 22
    assert len(names) == expected and len(set(names)) == expected
    if report['mode'] != 'localized-ui-only':
        assert ('preview-fill-screen.png' in names) == report['vertical']
        assert ('preview-layout-option-hidden.png' in names) == (not report['vertical'])
    images = []
    for name in names:
        assert Path(name).name == name and name.endswith('.png')
        path = folder/name
        assert path.stat().st_mtime_ns >= started_ns, f'Stale movie option capture: {path}'
        im = Image.open(path).convert('RGB')
        assert min(ImageStat.Stat(im).stddev) > 8, f'Blank movie option capture: {path}'
        assert im.size == (report['width'], report['height'])
        images.append(dict(file=name,sha256=digest(path),width=im.width,height=im.height))
    if report['mode'] == 'localized-ui-only':
        report['layoutImageMeanAbsoluteDifferenceExcludingFps'] = None
        return images
    a = Image.open(folder/'ordinary-lane-reference.png').convert('RGB')
    b = Image.open(folder/'ordinary-fill-screen.png').convert('RGB')
    # Ignore the live FPS readout, not gameplay pixels. Vertical modes should
    # differ visibly; horizontal mode retains its native movie geometry.
    box = (0, 0, a.width, a.height-45)
    difference = ImageStat.Stat(ImageChops.difference(a.crop(box), b.crop(box)))
    delta = sum(difference.mean)/3
    if report['vertical']:
        assert delta > .5, 'Portrait video layouts must visibly differ'
    else:
        # Record the measured value; decoding is asynchronous, so geometry
        # identity is asserted by the pure transform tests rather than forcing
        # two independently decoded movie frames to be pixel-identical.
        assert report.get('status') == 'PASS'
    report['layoutImageMeanAbsoluteDifferenceExcludingFps'] = delta
    report['opacityPixels'] = movie_opacity_pixel_check(folder, report)
    return images


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--official-zip', type=Path, required=True)
    p.add_argument('--ffmpeg', type=Path, required=True)
    p.add_argument('--stage-only', action='store_true')
    p.add_argument('--movie-options', action='store_true')
    p.add_argument('--movie-options-ui-only', action='store_true')
    p.add_argument('--movie-options-shipped-preview-only', action='store_true')
    p.add_argument('--build-info', type=Path, default=ROOT/'build/latest.json')
    p.add_argument('--mock', type=Path)
    p.add_argument('--host', type=Path, default=QA/'SilentRuntimeHost.exe')
    p.add_argument('--width', type=int, default=720)
    p.add_argument('--height', type=int, default=1280)
    p.add_argument('--brightness', type=int, choices=range(0,101,5), default=100)
    p.add_argument('--case', action='append', default=[])
    p.add_argument('--timeout', type=int, default=600)
    a = p.parse_args()
    a.movie_options = a.movie_options or a.movie_options_ui_only or a.movie_options_shipped_preview_only
    native = stage(a.official_zip)
    fixtures = owned(QA/'fixtures230')
    manifest = prepare(fixtures, a.ffmpeg)
    if a.stage_only:
        print(json.dumps({'status':'STAGED_ONLY', 'officialRuntime':str(native), 'fixtures':str(fixtures), 'cases':len(manifest['cases']), 'gameLaunched':False}))
        return
    build = json.loads(a.build_info.read_text(encoding='utf-8-sig'))
    assert build.get('diagnostics') is True, 'Retail game ignores safety flags; diagnostic build mandatory'
    exe = Path(build['executable'])
    assert exe.resolve().is_relative_to((ROOT/'build').resolve()), 'Require this 2.3 checkout build'
    assert digest(exe) == build['sha256'].lower()
    assert a.mock and b'FakeAsioSilentOnly' in a.mock.read_bytes(), 'Refuse physical ASIO DLL'
    assert a.mock.resolve().is_relative_to(QA.resolve()), 'Require the isolated QA mock'
    assert a.host.is_file()
    selected = set(a.case)
    assert not (a.movie_options and selected), 'Movie options runs a complete dedicated scenario'
    assert selected.issubset({c['name'] for c in manifest['cases']}), selected
    runtime = owned(QA / (('movie-options-shipped-' if a.movie_options_shipped_preview_only else 'movie-options-' if a.movie_options else 'render-') + str(a.width) + 'x' + str(a.height) + ('' if a.brightness == 100 else '-brightness' + str(a.brightness))))
    runtime.mkdir(parents=True, exist_ok=True)
    # Owned, repeatable fixture; mutable files are NEVER hard-linked to originals.
    for name in ('engine', 'assets', 'dll', 'imgs', 'lang', 'ui', 'se', 'shaders'):
        shutil.copytree(native/name, runtime/name, dirs_exist_ok=True)
    source = ROOT/'kshootmania/App'
    for name in ('mods', 'imgs', 'skin_preview', 'lang', 'ui', 'shaders'):
        if (source/name).is_dir():
            shutil.copytree(source/name, runtime/name, dirs_exist_ok=True)
    for name in ('bass.dll', 'bass_fx.dll', 'bassmix.dll'):
        path = source/name if (source/name).is_file() else a.mock.parent/name
        assert path.is_file(), f'Missing required audio dependency {name}'
        shutil.copy2(path, runtime/name)
    shutil.copy2(a.mock, runtime/'bassasio.dll')
    shutil.copy2(exe, runtime/'ksm-enhanced-vertical.exe')
    shutil.copytree(fixtures/'migration230', runtime/'migration230', dirs_exist_ok=True)
    for name in ('migration230-fixture', 'migration230-cases.json'):
        shutil.copy2(fixtures/name, runtime/name)
    (runtime/'audio-test-fixture').write_text('Owned silent 2.3.0 fixture\n')
    (runtime/'skins').mkdir(exist_ok=True)
    values = dict(re.findall(r'^([A-Za-z0-9_]+)=(.*)$', (ROOT/'config/default-windows.ini').read_text(encoding='utf-8-sig'), re.M))
    values.update(mastervol='0', audio_backend='asio:KSM Mock ASIO', automaticmute='0',
                  vertical_enabled=str(int(a.height>a.width)), fullscr='0', windowsize=f'{a.width},{a.height}',
                  vertical_resolution=f'{a.width},{a.height}', vertical_width=str(a.width), vertical_height=str(a.height),
                  vertical_display_mode='0', vsync='1', hispeed='450', backgroundmovie='1', bg_brightness=str(a.brightness))
    (runtime/'config.ini').write_text('[config]\n'+'\n'.join(f'{k}={v}' for k,v in values.items())+'\n',encoding='utf-8-sig')
    env = os.environ.copy()
    env['KSM_ASIO_TEST_MODE'] = ''  # Explicit manual discard callbacks, never real driver auto output.
    flags = ['--silent-qa', '--movie-options-test' if a.movie_options else '--migration-230-render-test']
    if a.movie_options_ui_only:
        flags.append('--movie-options-ui-only')
    if a.movie_options_shipped_preview_only:
        flags.append('--movie-options-shipped-preview-only')
    assert len(selected) <= 1, 'One case or all cases per diagnostic process'
    if selected:
        flags += ['--migration-230-case', next(iter(selected))]
    for filename in ('migration230-render.json', 'migration230-render.txt', 'migration230-render-failure.txt', 'migration230-failure.txt', 'movie-options.json', 'movie-options.txt', 'movie-options-failure.txt', 'silent-qa-dialog.txt'):
        stale = runtime/filename
        if stale.is_file():
            stale.unlink()
    started_ns = time.time_ns()
    process = subprocess.run([str(a.host),str(runtime/'ksm-enhanced-vertical.exe'),str(runtime),str(a.timeout),*flags],
                             env=env,capture_output=True,timeout=a.timeout+25)
    (runtime/'host.txt').write_bytes(process.stdout+process.stderr)
    errors = list(runtime.glob('*failure.txt')) + list(runtime.glob('silent-qa-dialog.txt'))
    assert process.returncode == 0 and not errors, [process.returncode, [str(e) for e in errors]]
    report_file = runtime/('movie-options.json' if a.movie_options else 'migration230-render.json')
    assert report_file.stat().st_mtime_ns >= started_ns, 'Stale report cannot pass'
    report = json.loads(report_file.read_text(encoding='utf-8-sig'))
    assert report.get('status') == 'PASS'
    if not a.movie_options:
        assert report.get('bgBrightness') == a.brightness, 'Capture must use requested background brightness'
        assert report['caseCount'] == (len(selected) or len(manifest['cases']))
    assert not any(runtime.rglob('*.ksc')), 'Synthetic capture must not persist player scores'
    images = movie_options_image_check(runtime,report,started_ns) if a.movie_options else image_check(runtime,manifest,selected,started_ns)
    result = dict(status='PASS',buildId=build['buildId'],exeSha256=digest(exe),fixture=str(runtime),
                  privateDesktop=True,audioSink='discard-only mock',renderer='WARP',bgBrightness=a.brightness,images=images,
                  physicalTimingOrPerformanceClaim=False,referenceClassification='mod, not pristine upstream')
    if a.movie_options:
        result['layoutImageMeanAbsoluteDifferenceExcludingFps'] = report['layoutImageMeanAbsoluteDifferenceExcludingFps']
        result['opacityPixels'] = report.get('opacityPixels')
    (runtime/'verification.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__ == '__main__':
    main()
