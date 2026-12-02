"""Publish hash-verified, unmodified silent render evidence and a local gallery."""
import hashlib
import html
import json
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT / 'build/qa'
DEST = ROOT / 'reference/migration230-20261202/samples'
GROUPS = (
    ('landscape', 'render-1280x720', '가로 1280 × 720', 100, None),
    ('portrait', 'render-720x1280', '세로 720 × 1280', 100, None),
    ('landscape-brightness50', 'render-1280x720-brightness50', '가로 · 배경 밝기 50%', 50, 1),
    ('portrait-brightness50', 'render-720x1280-brightness50', '세로 · 배경 밝기 50%', 50, 1),
)
CASES = {
    'baseline': ('기본 상태', '새 카메라 효과를 넣지 않은 모드의 기준 장면입니다. 원본 KSM 실행 화면이라는 뜻은 아닙니다.'),
    'wipe_lower': ('하단 와이프', '채보의 highway_wipe=50을 읽어 레인 표면을 부분적으로 숨깁니다. 노트·판정선·HUD는 별도로 유지합니다.'),
    'wipe_upper': ('상단 와이프', 'highway_wipe=-50을 사용해 반대 방향의 부분 숨김을 확인합니다.'),
    'wipe_full': ('전체 와이프', 'highway_wipe=100에서 레인 표면이 숨겨져도 노트·판정선·HUD가 남는지 확인합니다.'),
    'rotation_independent': ('독립 회전', '레인 +18°, 판정선 −12°, 레이어 +25°를 각각 채보에 지정한 상태입니다. 서로 다른 각도는 의도한 테스트입니다.'),
    'custom_camera': ('커스텀 카메라 패턴', '채보에 정의한 Orbit 패턴을 재생합니다. 3초 지점의 레인 +20°, 판정선 −10°, 레이어 +30°, 와이프 30을 검사합니다.'),
    'movie_behind': ('레이어 뒤 동영상', '무음 테스트 영상을 레이어 뒤에 놓고 반복 재생합니다.'),
    'movie_front': ('레이어 앞 동영상', '동영상을 레이어 앞에 놓습니다. 노트와 HUD까지 영상으로 가리는 모드는 아닙니다.'),
    'movie_additive': ('동영상 합성', '50% 불투명도와 가산 합성을 지정한 동영상입니다.'),
    'movie_transformed': ('동영상 크기·위치·회전', '크기 65%, 위치 이동, 자체 회전과 카메라 회전을 함께 지정합니다.'),
    'movie_loop': ('동영상 반복', '2초 영상을 5초 시점까지 반복한 장면입니다.'),
    'movie_ended': ('동영상 종료', '같은 2초 영상을 반복하지 않고 5초 시점에 확인합니다. 반복 장면과의 표시 차이도 검사합니다.'),
    'movie_offset_fullscreen': ('전체 화면 동영상 오프셋', '채보 vo=-1250ms와 표시 기준 오프셋 +125ms를 조합합니다. 실제 동영상 시작 기준 1.125초가 일반 시작과 프리뷰 시작·재로딩·초기화 후에도 유지되는지 검사합니다.'),
    'movie_offset_panel': ('패널 동영상 오프셋', '기존 패널 방식 동영상에도 같은 비영점 오프셋을 적용해 시작·재로딩·초기화 경로를 검사합니다.'),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def main():
    assert DEST.resolve().is_relative_to((ROOT/'reference').resolve())
    DEST.mkdir(parents=True, exist_ok=True)
    build = load(ROOT/'build/migration230-diagnostic.json')
    manifest = load(QA/'fixtures230/migration230-cases.json')
    records, sections, runs = [], [], []
    for folder, runtime_name, title, brightness, count in GROUPS:
        count = count or len(manifest['cases'])
        runtime, target = QA/runtime_name, DEST/folder
        verified = load(runtime/'verification.json')
        report = load(runtime/'migration230-render.json')
        assert verified['status'] == report['status'] == 'PASS'
        assert verified['buildId'] == build['buildId']
        assert verified['exeSha256'] == build['sha256'].lower()
        assert report['bgBrightness'] == brightness and report['caseCount'] == count
        assert len(verified['images']) == count*2
        target.mkdir(exist_ok=True)
        for filename in ('migration230-render.json', 'verification.json', 'host.txt'):
            shutil.copy2(runtime/filename, target/filename)
        for entry in verified['images']:
            filename = entry['file']
            assert Path(filename).name == filename and filename.endswith('.png')
            source, copy = runtime/'migration230-captures'/filename, target/filename
            assert digest(source) == entry['sha256']
            shutil.copy2(source, copy)
            assert digest(copy) == entry['sha256']
            records.append(dict(path=f'{folder}/{filename}',sha256=entry['sha256'],width=entry['width'],height=entry['height']))
        runs.append(dict(folder=folder,caseCount=count,bgBrightness=brightness,report=f'{folder}/migration230-render.json'))
        cards = []
        for name, (label, detail) in CASES.items():
            if name not in report['cases']:
                continue
            figures = []
            for suffix, mode in (('ingame', '실제 인게임 렌더'), ('viewport', '실제 뷰포트 커스텀')):
                url = f'{folder}/{name}-{suffix}.png'
                figures.append(f'<figure><a href="{url}" target="_blank"><img src="{url}" loading="lazy" alt="{html.escape(title+" / "+label+" / "+mode)}"></a><figcaption>{mode} · 원본 PNG 열기</figcaption></figure>')
            cards.append(f'<article><h3>{html.escape(label)}</h3><p>{html.escape(detail)}</p><div class="pair">{"".join(figures)}</div></article>')
        sections.append(f'<section id="{folder}"><h2>{title}</h2><p><a href="{folder}/migration230-render.json">런타임 결과</a> · <a href="{folder}/verification.json">파일 검증</a> · <a href="{folder}/host.txt">무음 실행 기록</a></p>{"".join(cards)}</section>')
    assert len(records) == len(manifest['cases'])*4+4
    result = dict(status='PASS',buildId=build['buildId'],exeSha256=build['sha256'].lower(),imageCount=len(records),
                  copiedWithoutModification=True,source='Mod diagnostic GameMain and real Viewport Custom; authored synthetic KSH autoplay',
                  audio='Discard-only ASIO mock; all music/movie fixtures silent',renderer='WARP software',privateDesktop=True,
                  limitations=['No pristine-upstream pixel comparison','No physical input or audible output measurement','No GPU performance claim'],runs=runs,images=records)
    (DEST/'verification.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    shutil.copy2(ROOT/'build/migration230-diagnostic.json',DEST/'diagnostic-build.json')
    shutil.copy2(QA/'fixtures230/migration230-cases.json',DEST/'authored-fixtures.json')
    brightness = load(QA/'brightness-comparison.json')
    assert brightness['status'] == 'PASS'
    shutil.copy2(QA/'brightness-comparison.json',DEST/'brightness-comparison.json')
    nav = ' · '.join(f'<a href="#{f}">{t}</a>' for f,_,t,_,_ in GROUPS)
    page = '''<!doctype html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>KSM 2.3.0 모드 렌더링 확인</title><style>
body{margin:0;background:#111820;color:#e5edf3;font:16px/1.7 system-ui,sans-serif}main{max-width:1400px;margin:auto;padding:28px}a{color:#89cbff}h1,h2,h3{line-height:1.3}h2{margin-top:56px;border-bottom:1px solid #43515c;padding-bottom:12px}h3{margin-top:0}.note,article{background:#1b2630;border:1px solid #344654;border-radius:10px;padding:20px;margin:20px 0}.pair{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:20px}figure{margin:0}img{display:block;max-width:100%;max-height:850px;height:auto;margin:auto;background:#000}figcaption{text-align:center;color:#bdc9d3;font-size:14px;padding-top:8px}code{word-break:break-all}nav{padding:12px 0}@media(max-width:750px){.pair{grid-template-columns:1fr}main{padding:14px}}
</style><main><h1>KSM 2.3.0 모드 렌더링 확인</h1>
<p>직접 작성한 테스트 채보를 실제 모드 게임과 뷰포트 커스텀으로 실행한 화면입니다. 화면 상태를 별도로 그린 모형이 아니며, 저장한 PNG는 편집하거나 다시 인코딩하지 않았습니다. 이미지를 누르면 원래 해상도로 열립니다.</p>
<div class="note"><strong>검증 범위</strong><p>무음 PCM·무음 영상, 자동 플레이, 버리는 오디오 콜백, 비공개 데스크톱에서 촬영했습니다. 사용자 모니터의 포커스를 가져오거나 실제 장치에 소리를 출력하지 않았습니다.</p><p>모든 화면은 <strong>모드 빌드</strong>입니다. 수정하지 않은 원본 KSM과의 픽셀 동일성을 입증하는 비교가 아닙니다. WARP 소프트웨어 렌더링을 사용하므로 화면의 FPS는 실제 GPU 성능이나 최적화 결과로 해석하면 안 됩니다. 실제 버튼·이어폰 지연도 측정하지 않았습니다.</p></div>
'''
    page += f'<p>빌드: <code>{html.escape(build["buildId"])}</code> · <a href="verification.json">{len(records)}개 이미지 검증·SHA256</a> · <a href="authored-fixtures.json">채보와 기대 상태</a> · <a href="brightness-comparison.json">배경 밝기·HUD 픽셀 검사</a></p><nav>{nav}</nav>'
    page += ''.join(sections)+'</main></html>'
    (DEST/'index.html').write_text(page,encoding='utf-8')
    print(json.dumps(dict(status='PASS',images=len(records),gallery=str(DEST/'index.html')),ensure_ascii=False))


if __name__ == '__main__':
    main()
