"""Verify recovery refuses foreign or unidentified journals before any mutation."""
from pathlib import Path
import hashlib, json, runpy
ctx = runpy.run_path(str(Path(__file__).with_name('TestEngine.py')))
globals().update({key: ctx[key] for key in ('ROOT','WORK','fixture','run','check','put','js')})
checks = []
def check(value, message):
    assert value, message
    checks.append(message)
def all_files(app):
    return {p.relative_to(app).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in app.rglob('*') if p.is_file()}
try:
    for variant in ('foreign22', 'foreign21', 'unidentified', 'missing-hash', 'changed-original', 'committed-foreign22', 'legacy-schema1'):
        app = fixture('cross-base-journal-' + variant)
        if variant == 'committed-foreign22':
            run(app, 'install')
            run(app, 'remove', None, {'KSM_SETUP_CLEANUP_CRASH_AFTER': '1'})
        else:
            run(app, 'install', None, {'KSM_SETUP_CRASH_AFTER': '1'})
        check(not (app / '.ksm-enhanced-install.json').exists(), 'Interrupted install has no state: ' + variant)
        journal_path = app / '.ksm-enhanced-journal.json'
        journal = js(journal_path)
        if 'foreign' in variant:
            journal['runtimeContract'] = 'ksm-2.2.0-enhanced-skin-v1' if 'foreign22' in variant else 'ksm-2.1.0-enhanced-skin-v2'
        elif variant == 'unidentified':
            journal.pop('runtimeContract')
        elif variant == 'legacy-schema1':
            journal['schemaVersion'] = 1
        elif variant == 'missing-hash':
            journal.pop('upstreamHash')
        else:
            put(app / 'kshootmania.exe', b'DIFFERENT ORIGINAL VERSION')
        put(journal_path, json.dumps(journal))
        before = all_files(app)
        for action in ('inspect','install','update','verify','remove'):
            report, _ = run(app, action, False)
            expected = 'runtime_mismatch' if variant in ('foreign22','foreign21','unidentified','committed-foreign22') else 'journal' if variant in ('missing-hash','legacy-schema1') else 'target'
            check(report['code'] == expected, 'Specific journal rejection: ' + variant + '/' + action)
            check(all_files(app) == before, 'No file, backup or journal changed: ' + variant + '/' + action)
    result = {'status':'PASS','checks':len(checks),'cases':checks,'runtimeContract':'ksm-2.3.0-enhanced-skin-v1',
              'testStubSha256':hashlib.sha256((ROOT/'build/native-installer/SetupTestStub.exe').read_bytes()).hexdigest(),
              'fixture':str(WORK)}
except Exception as error:
    result = {'status':'FAIL','checks':len(checks),'error':str(error),'fixture':str(WORK)}
    raise
finally:
    (ROOT/'build/installer230-journal-results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    print(json.dumps(result,indent=2))
