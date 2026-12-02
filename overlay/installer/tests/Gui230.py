"""Capture production installer UI and test-only update notices on private desktops."""
from pathlib import Path
import argparse, hashlib, importlib.util, json, shutil, subprocess, uuid
from PIL import Image
p=argparse.ArgumentParser()
p.add_argument('--setup',type=Path,required=True)
p.add_argument('--original23',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
work=root/'build/installer230-gui'/uuid.uuid4().hex
work.mkdir(parents=True)
def fixture(name):
    app=work/name;app.mkdir()
    for name in ('kshootmania.exe','bass.dll','bass_fx.dll'):
        shutil.copy2(a.original23/name,app/name)
    for name in ('imgs','ui','lang'):
        shutil.copytree(a.original23/name,app/name)
    for name in ('score/test_additional.ksc','config.ini'):
        path=app/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(b'USER DATA')
    return app

def run(setup,app,name,language,mode=None):
    output=work/name
    command=[str(root/'build/native-installer/PrivateGuiTest.exe'),str(setup),str(app),str(output)]
    command += ['--language-case',str(language)]
    if mode is not None:command.append(str(mode))
    process=subprocess.run(command,capture_output=True,timeout=240)
    (work/(name+'.log')).write_bytes(process.stdout+process.stderr)
    result=json.loads((output/'result.json').read_text(encoding='utf-8-sig'))
    assert process.returncode==0 and result['status']=='PASS',result
    assert (app/'score/test_additional.ksc').read_bytes()==b'USER DATA' and (app/'config.ini').read_bytes()==b'USER DATA'
    for image in output.glob('*.bmp'):
        Image.open(image).save(image.with_suffix('.png'))
    return result

production_app=fixture('ProductionApp')
production=[run(a.setup.resolve(),production_app,'production-language-'+str(language),language) for language in range(5)]
result=dict(production[0]);result['languages']=5
result['screenshots']=[screen for item in production for screen in item['screenshots']]
result['freshProcesses']=5
result['guiTestHostSha256']=hashlib.sha256((root/'build/native-installer/PrivateGuiTest.exe').read_bytes()).hexdigest()
# Only the test stub accepts the injected available-state message. The ordinary
# GUI install/remove uses the production setup above. The fixture's required mod
# EXE entry is a non-executable text marker and is never launched.
import sys
sys.path.insert(0,str(root/'installer'))
import BuildPackage as builder
sample=work/'notice-fixture.txt';sample.write_text('Owned GUI fixture',encoding='utf8')
setup=work/'OnlineNoticeFixture.exe'
builder.assemble(root/'build/native-installer/SetupTestStub.exe',setup,
                 {'ksm-enhanced-vertical.exe':sample, 'mods/enhanced/notice-fixture.txt':sample},
                 json.loads((root/'compatibility/targets.json').read_text(encoding='utf-8-sig')),fixture=True)
notice_app=fixture('NoticeApp')
notices=[run(setup,notice_app,'notice-'+str(mode)+'-language-'+str(language),language,mode) for mode in range(3) for language in range(5)]
notice=dict(notices[0]);notice['languages']=5;notice['freshProcesses']=15
notice['onlineNoticeCases']=[case for item in notices for case in item['onlineNoticeCases']]
assert len(notice['onlineNoticeCases'])==15
result.update(fixture=str(work),runtimeContract='ksm-2.3.0-enhanced-skin-v1',onlineNotices=notice,
              onlineTestStubSha256=hashlib.sha256((root/'build/native-installer/SetupTestStub.exe').read_bytes()).hexdigest())
(root/'build/installer230-gui-results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
print(json.dumps(result,indent=2))
