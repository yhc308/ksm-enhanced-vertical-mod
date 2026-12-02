"""Real 2.3.0 installer transactions, without launching the game or audio."""
from pathlib import Path
import argparse, hashlib, importlib.util, json, shutil, subprocess, sys, uuid

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--setup', type=Path, required=True)
p.add_argument('--original23', type=Path, required=True)
p.add_argument('--original22', type=Path, required=True)
p.add_argument('--build-information', type=Path, required=True)
p.add_argument('--previous22-setup', type=Path, required=True)
p.add_argument('--official-updater', type=Path, required=True)
p.add_argument('--original21', type=Path, required=True)
a = p.parse_args()
sys.path.insert(0, str(ROOT / 'installer'))
spec = importlib.util.spec_from_file_location('package230', ROOT / 'installer/BuildPackage.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)
work = ROOT / 'build/installer230-tests' / uuid.uuid4().hex
work.mkdir(parents=True)
checks = []
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()

def check(value, message):
    assert value, message
    checks.append(message)

def fixture(name, original=None):
    original = original or a.original23
    app = work / name
    app.mkdir()
    for n in ('kshootmania.exe', 'bass.dll', 'bass_fx.dll'):
        shutil.copy2(original / n, app / n)
    for n in ('imgs', 'ui', 'lang'):
        shutil.copytree(original / n, app / n)
    for n in ('score/base.ksc', 'score/base_additional.ksc', 'courses/score/base.ksc',
              'skins/custom/image.png', 'songs/custom/chart.ksh', 'config.ini',
              'skin_preset.json', 'audio_calibration_profiles.json'):
        f = app / n
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(('USER DATA ' + n).encode())
    return app

def inventory(app):
    return {p.relative_to(app).as_posix(): sha(p) for p in app.rglob('*')
            if p.is_file() and not p.relative_to(app).parts[0].startswith('.ksm-enhanced')}

def run(app, action, success=True, exe=None):
    report = work / (uuid.uuid4().hex + '.json')
    result = subprocess.run([str(exe or a.setup), '--quiet', '--action', action,
                             '--target', str(app), '--report', str(report)], timeout=180)
    data = json.loads(report.read_text(encoding='utf-8-sig'))
    check((result.returncode == 0) == success, action + ': expected outcome')
    return data

try:
    baseline = json.loads((ROOT / 'compatibility/ksm-2.3.0-baseline.json').read_text(encoding='utf8'))
    check(sha(a.official_updater) == baseline['archiveSha256'], 'Official updater matches recorded baseline archive')
    app = fixture('日本語 한국어 2.3.0')
    before = inventory(app)
    run(app, 'inspect'); run(app, 'install'); run(app, 'verify')
    for n in ('ui/font/font_monospace.noco', 'ui/parts/option_setting_heading.noco',
              'ui/parts/select_folder_loading.noco', 'ui/scene/option.noco'):
        check((app / n).read_bytes() == (ROOT / 'kshootmania/App' / n).read_bytes(),
              'New upstream UI included: ' + n)
    check(sha(app / 'kshootmania.exe') == before['kshootmania.exe'], 'Original 2.3 EXE unchanged')
    state = json.loads((app / '.ksm-enhanced-install.json').read_text(encoding='utf-8-sig'))
    for name in ('base_wipe.gif', 'fx_long_wipe_mask.gif', 'judge_wipe_mask.gif', 'lanelight_wipe.gif'):
        key = 'imgs/' + name
        row = next(x for x in state['files'] if x['path'] == key)
        check(sha(app / key) == before[key] and not row['owned'], 'Native 2.3 mask stays original and unowned: ' + name)
    expected_game = json.loads(a.build_information.read_text(encoding='utf-8-sig'))['sha256'].lower()
    check(sha(app / 'ksm-enhanced-vertical.exe') == expected_game, 'Exact normal Release is installed')

    run(app, 'remove')
    check(inventory(app) == before, '2.3 install/remove restores every baseline file')
    run(app, 'install'); run(app, 'remove')
    check(inventory(app) == before, '2.3 reinstall/remove preserves every baseline file')

    app = fixture('edited and missing resources')
    (app / 'imgs/base.gif').unlink()
    (app / 'ui/scene/play_hud.noco').unlink()
    (app / 'ui/scene/option.noco').write_bytes(b'USER CUSTOM UI')
    before = inventory(app)
    run(app, 'install'); run(app, 'remove')
    check(inventory(app) == before, 'Missing images/UI accepted; customized original UI restored')

    app = fixture('reject 2.1')
    shutil.copy2(a.original21 / 'kshootmania.exe', app / 'kshootmania.exe')
    before = inventory(app)
    result = run(app, 'inspect', False)
    check(result['code'] == 'target', '2.1 original EXE explicitly rejected by 2.3 setup')
    run(app, 'install', False)
    check(inventory(app) == before, 'Rejected 2.1 installation has no file changes')

    app = fixture('reject clean 2.2', a.original22)
    before = inventory(app)
    report = run(app, 'inspect', False)
    check(report['code'] == 'target', 'Clean 2.2 executable rejected by 2.3 setup')
    run(app, 'install', False)
    check(inventory(app) == before, 'Rejected 2.2 target has no file changes')

    app = fixture('old mod record with new original exe')
    state = app / '.ksm-enhanced-install.json'
    state.write_text(json.dumps({'schemaVersion': 4, 'modId': 'ksm-enhanced-vertical',
        'runtimeContract': 'ksm-2.1.0-enhanced-skin-v2'}), encoding='utf8')
    before = inventory(app); old_state = state.read_bytes()
    for action in ('inspect', 'install', 'update', 'remove'):
        result = run(app, action, False)
        check(result['code'] == 'runtime_mismatch', 'Cross-base state blocked before inventory access: ' + action)
        check(inventory(app) == before and state.read_bytes() == old_state,
              'Cross-base rejection preserves all data: ' + action)

    app = fixture('2.3 same base update')
    original = inventory(app)
    older = work / 'Earlier230FixtureSetup.exe'
    builder.assemble(ROOT / 'build/native-installer/SetupStub.exe', older,
        builder.sources(a.build_information), json.loads((ROOT / 'compatibility/targets.json').read_text()),
        version='0.5.5-Beta5', build_id='20261201-000000-00000000')
    run(app, 'install', exe=older)
    run(app, 'update'); run(app, 'verify'); run(app, 'remove')
    check(inventory(app) == original, 'Synthetic same-base 2.3 update restores earliest original on removal')

    app = fixture('preserve edits after install')
    run(app, 'install')
    index = json.loads(a.setup.with_suffix('.payload.json').read_text())
    image = next(x['path'] for x in index['files'] if x['path'].startswith('imgs/') and x['kind'] == 'image')
    (app / image).write_bytes(b'USER EDIT AFTER INSTALL')
    new_ex = app / 'score/after_additional.ksc'
    new_ex.write_bytes(b'NEW EX MAX RECORD')
    run(app, 'remove')
    check((app / image).read_bytes() == b'USER EDIT AFTER INSTALL', 'Post-install image edits preserved')
    check(new_ex.read_bytes() == b'NEW EX MAX RECORD', 'Post-install EX records preserved')
    # Real linked user songs on NTFS remain outside the installer's ownership.
    import tempfile
    junction_root = Path(tempfile.mkdtemp(prefix='Ksm230LinkedSongs-'))
    linked = junction_root / 'App'
    source = fixture('linked songs source')
    shutil.copytree(source, linked)
    song_dir = (linked / 'songs').resolve()
    song_dir.relative_to(junction_root.resolve())
    shutil.rmtree(song_dir)
    external = junction_root / 'external-songs'
    external.mkdir()
    external_chart = external / 'user-song.ksh'
    external_chart.write_bytes(b'EXTERNAL SONG MUST NOT CHANGE')
    command = subprocess.run(['cmd','/d','/c','mklink','/J',str(linked/'songs'),str(external)],capture_output=True)
    check(command.returncode == 0, 'Create owned NTFS songs junction')
    before = inventory(linked)
    run(linked, 'install'); run(linked, 'verify'); run(linked, 'remove')
    check(inventory(linked) == before, 'Linked-song installation preserves all baseline and user files')
    check(external_chart.read_bytes() == b'EXTERNAL SONG MUST NOT CHANGE', 'External song content remains byte-identical')
    check(bool((linked/'songs').lstat().st_file_attributes & 0x400), 'User songs junction remains intact')

    # The already published 2.2 setup must reject a new journal even when the
    # interrupted install has not committed an installation state. New optional
    # fields alone are insufficient: old setup only enforces journal schema 1.
    app = fixture('old setup rejects new journal schema')
    sample = work / 'journal-sample.txt'
    # The package contract requires the mod executable path. This deliberately
    # non-executable marker is never launched; only installer transactions run.
    sample.write_bytes(b'TEST ONLY: NON-EXECUTABLE INTERRUPTED FIXTURE')
    interrupted_setup = work / 'Interrupted230Fixture.exe'
    builder.assemble(ROOT / 'build/native-installer/SetupTestStub.exe', interrupted_setup,
        {'ksm-enhanced-vertical.exe': sample, 'mods/enhanced/journal-sample.txt': sample},
        json.loads((ROOT / 'compatibility/targets.json').read_text(encoding='utf-8-sig')),fixture=True)
    import os
    env = dict(os.environ, KSM_SETUP_CRASH_AFTER='1')
    crashed = subprocess.run([str(interrupted_setup),'--quiet','--action','install','--target',str(app)],env=env,timeout=180)
    check(crashed.returncode == 93 and not (app / '.ksm-enhanced-install.json').exists(),
          'Real new fixture interrupted before installation-state commit')
    journal = json.loads((app / '.ksm-enhanced-journal.json').read_text(encoding='utf-8-sig'))
    check(journal['schemaVersion'] == 2 and journal['runtimeContract'] == 'ksm-2.3.0-enhanced-skin-v1',
          'New journal uses incompatible schema 2 and an explicit runtime contract')
    def complete_inventory():
        return {f.relative_to(app).as_posix(): sha(f) for f in app.rglob('*') if f.is_file()}
    interrupted = complete_inventory()
    for action in ('inspect','install','update','verify','remove'):
        report = run(app, action, False, exe=a.previous22_setup)
        check(report['code'] == 'journal', 'Published old setup refuses new journal schema: ' + action)
        check(complete_inventory() == interrupted, 'Old setup does not replay or delete new recovery files: ' + action)
    run(app, 'inspect', exe=interrupted_setup)
    check(not (app / '.ksm-enhanced-journal.json').exists(), 'Matching 2.3 setup can recover its own new journal')

    # A real published old setup must finish removal while its original EXE is intact.
    app = fixture('published 2.2 to 2.3 migration', a.original22)
    run(app, 'install', exe=a.previous22_setup)
    check(json.loads((app / '.ksm-enhanced-install.json').read_text(encoding='utf-8-sig'))['runtimeContract'] == 'ksm-2.2.0-enhanced-skin-v1', 'Actual previous setup belongs to KSM 2.2.0')
    new_score = app / 'score/during-old_additional.ksc'
    new_score.write_bytes(b'NEW EX RECORD AFTER OLD INSTALL')
    protected = {n: sha(app / n) for n in ('config.ini', 'skin_preset.json',
        'audio_calibration_profiles.json', 'score/base.ksc', 'score/base_additional.ksc',
        'courses/score/base.ksc', 'score/during-old_additional.ksc', 'skins/custom/image.png',
        'songs/custom/chart.ksh')}
    before = inventory(app)
    old_state = (app / '.ksm-enhanced-install.json').read_bytes()
    for action in ('inspect', 'install', 'update', 'verify', 'remove'):
        report = run(app, action, False)
        check(report['code'] == 'runtime_mismatch', 'Published 2.2 state rejected: ' + action)
        check(inventory(app) == before and (app / '.ksm-enhanced-install.json').read_bytes() == old_state,
              'Published old installation untouched: ' + action)
    run(app, 'remove', exe=a.previous22_setup)
    import zipfile
    with zipfile.ZipFile(a.official_updater) as archive:
        for item in archive.infolist():
            if item.is_dir():
                continue
            name = item.filename.removeprefix('kshootmania_v2_updater/')
            check(name != item.filename and not Path(name).is_absolute() and '..' not in Path(name).parts,
                  'Official updater member remains inside the owned fixture: ' + name)
            check(Path(name).parts[0] not in ('score', 'skins', 'songs', 'courses') and
                  name not in ('config.ini', 'skin_preset.json', 'audio_calibration_profiles.json'),
                  'Official updater does not replace protected user data: ' + name)
            dest = app / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(archive.read(item))
    check(sha(app / 'kshootmania.exe') == 'a677030c746c89ac452d60f39bd228c7fb9fda841a0dedaba65db44acea377b9',
          'Ordered migration applies exact original 2.3.0 executable')
    migrated = inventory(app)
    run(app, 'install'); run(app, 'verify'); run(app, 'remove')
    check(inventory(app) == migrated, 'Removal restores the 2.3 baseline, never 2.2 backups')
    check(all(sha(app / name) == digest for name, digest in protected.items()),
          'Actual cross-base manual migration preserves settings, all records, songs and skins')
    result = {'status': 'PASS', 'checks': len(checks), 'cases': checks,
              'fixture': str(work), 'gameLaunched': False, 'audioDevicesUsed': False,
              'runtimeContract': 'ksm-2.3.0-enhanced-skin-v1', 'setupSha256': sha(a.setup),
              'gameBuildId': json.loads(a.build_information.read_text(encoding='utf-8-sig'))['buildId'],
              'publishedPreviousSetupSha256': sha(a.previous22_setup)}
except Exception as e:
    result = {'status': 'FAIL', 'checks': len(checks), 'error': str(e), 'fixture': str(work)}
    raise
finally:
    (ROOT / 'build/installer230-results.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))
