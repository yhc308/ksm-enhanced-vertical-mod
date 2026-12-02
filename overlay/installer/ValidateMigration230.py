"""Bind the KSM 2.3.0 release package to fresh installer and silent game evidence.

Physical hardware timing/performance is not inferred from mock audio or WARP.
"""
from pathlib import Path
import argparse
import hashlib
import json

ROOT = Path(__file__).resolve().parents[1]
BASE = '5f654dd8f087adc3acdf326ce9b2158a073a3f7d'
CONTRACT = 'ksm-2.3.0-enhanced-skin-v1'

def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def validate(setup, build_information, game_verification):
    evidence = []
    def record(path, must_pass=True):
        path = Path(path).resolve()
        value = read(path)
        if must_pass:
            assert value.get('status') == 'PASS', str(path)
        evidence.append({'path':str(path), 'sha256':sha(path)})
        return value
    build = record(build_information, False)
    assert build['configuration'] == 'Release' and build['diagnostics'] is False
    assert build['baseCommit'] == BASE and sha(build['executable']) == build['sha256'].lower()
    setup_hash = sha(setup)
    index = record(Path(setup).with_suffix('.payload.json'), False)
    assert index['buildId'] == build['buildId'] and index['fixture'] is False
    assert next(f['sha256'] for f in index['files'] if f['path'] == 'ksm-enhanced-vertical.exe') == build['sha256'].lower()
    assert index['targets']['profiles'][0]['runtimeContract'] == CONTRACT
    game = record(game_verification)
    assert game['normalBuild']['buildId'] == build['buildId']
    assert game['normalBuild']['sha256'].lower() == build['sha256'].lower()
    assert game['normalBuild']['diagnostics'] is False
    diagnostic = game['diagnosticBuild']
    assert diagnostic['diagnostics'] is True
    parity = game['productionSourceParity']
    assert parity['status'] == 'PASS' and parity['files'] >= 367
    units = game['unitTests']
    assert units['failures'] == units['errors'] == 0 and units['cases'] >= 100 and units['assertions'] >= 93000
    assert len(game['runtimeReports']) >= 2
    for item in game['runtimeReports']:
        assert item['status'] == 'PASS' and sha(item['path']) == item['sha256'].lower()
        report = record(item['path'])
        assert item['buildId'] == report['buildId'] == diagnostic['buildId']
        assert item['exeSha256'].lower() == report['exeSha256'].lower() == diagnostic['sha256'].lower()
        assert report['privateDesktop'] is True and report['physicalTimingOrPerformanceClaim'] is False
        assert 'mock' in report['audioSink'] and report['renderer'] == 'WARP'
    reports = {
        'game':game,
        'installerEngine':record(ROOT/'build/native-installer-update-latest.json'),
        'actualOriginal':record(ROOT/'build/installer230-results.json'),
        'crossBaseJournal':record(ROOT/'build/installer230-journal-results.json'),
        'installerRefresh':record(ROOT/'build/installer-refresh-engine-results.json'),
        'onlineUpdate':record(ROOT/'build/online-update-results.json'),
        'installerGui':record(ROOT/'build/installer230-gui-results.json'),
        'sourceContracts':record(ROOT/'build/migration230-source-checks.json'),
    }
    test_stub = sha(ROOT/'build/native-installer/SetupTestStub.exe')
    for key in ('installerEngine','crossBaseJournal','installerRefresh'):
        assert reports[key]['runtimeContract'] == CONTRACT
        assert reports[key]['testStubSha256'] == test_stub
    assert reports['actualOriginal']['runtimeContract'] == CONTRACT
    assert reports['actualOriginal']['setupSha256'] == reports['installerGui']['setupSha256'] == setup_hash
    assert reports['actualOriginal']['gameBuildId'] == build['buildId']
    assert reports['sourceContracts']['baseCommit'] == BASE
    assert reports['sourceContracts']['installer']['runtimeContract'] == CONTRACT
    assert reports['onlineUpdate']['runtimeContract'] == CONTRACT
    assert reports['onlineUpdate']['testBinarySha256'] == sha(ROOT/'build/native-installer/OnlineUpdateTest.exe')
    assert reports['installerEngine']['checks'] >= 400
    assert reports['crossBaseJournal']['checks'] >= 30 and reports['actualOriginal']['checks'] >= 20
    assert reports['installerRefresh']['checks'] >= 330 and reports['onlineUpdate']['checks'] >= 33
    assert reports['installerGui']['languages'] == 5 and reports['installerGui']['progressComplete']
    assert reports['installerGui']['onlineTestStubSha256'] == test_stub
    assert len(reports['installerGui']['onlineNotices']['onlineNoticeCases']) == 15
    return {'status':'PASS','validationKind':'KSM230-silent-release-validation',
            'runtimeContract':CONTRACT,'setupSha256':setup_hash,'gameBuildId':build['buildId'],
            'reports':reports,'evidence':evidence,
            'limitations':list(game['limitations']) + [
                'Installer tests invoke actual native setup; no game/audio device is launched by installer transaction tests.',
                'Installed normal Release bytes are checked exactly. Runtime scenarios use a separately built diagnostic executable with matching production sources, mock audio and WARP.',
                'No physical audio/input latency or hardware GPU/OBS performance measurement is claimed.',
                'KSM 2.2.0 and earlier require their own setup for removal before the official 2.3.0 update; cross-base automatic update is not supported.']}

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--setup',type=Path,required=True)
    p.add_argument('--build-information',type=Path,required=True)
    p.add_argument('--game-verification',type=Path,required=True)
    p.add_argument('--output',type=Path,default=ROOT/'build/migration230-validation.json')
    a = p.parse_args()
    result = validate(a.setup,a.build_information,a.game_verification)
    a.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    print(json.dumps({'status':'PASS','validation':str(a.output),'gameBuildId':result['gameBuildId'],'setupSha256':result['setupSha256']},indent=2))
