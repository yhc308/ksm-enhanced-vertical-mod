"""Publish only completed, hash-verified BGA options runs; never synthesize images."""
import argparse
import hashlib
import html
import json
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT/'build/qa'
RUNS = (
    ('portrait', 'movie-options-720x1280', '세로 720 × 1280', 'full-options'),
    ('landscape', 'movie-options-1280x720', '가로 1280 × 720', 'full-options'),
    ('landscape-small', 'movie-options-640x480', '가로 640 × 480', 'localized-ui-only'),
    ('landscape-large', 'movie-options-1920x1080', '가로 1920 × 1080', 'localized-ui-only'),
    ('portrait-large', 'movie-options-1080x1920', '세로 1080 × 1920', 'localized-ui-only'),
)
LABELS = {
    'ordinary-lane-reference.png': '일반 플레이 · 레인 기준',
    'ordinary-fill-screen.png': '일반 플레이 · 화면 채움',
    'ordinary-global-off.png': '일반 플레이 · 원본 MOVIE OFF',
    'preview-default-on.png': '뷰포트 · 기본 BGA 켜짐과 상단 체크박스',
    'preview-opacity0.png': '뷰포트 · BGA 불투명도 0%',
    'preview-opacity50.png': '뷰포트 · BGA 불투명도 50%',
    'preview-opacity100.png': '뷰포트 · BGA 불투명도 100%',
    'ordinary-opacity0.png': '일반 플레이 · BGA 불투명도 0%',
    'ordinary-opacity50.png': '일반 플레이 · BGA 불투명도 50%',
    'ordinary-opacity100.png': '일반 플레이 · BGA 불투명도 100%',
    'preview-temporary-expired.png': '뷰포트 · 입력 후 5초 경과, 자동 숨김',
    'preview-manual-on.png': '뷰포트 · 수동 켜기 유지',
    'preview-shipped-piano-bga.png': '뷰포트 · 실제 기본 피아노 채보와 제공 BGA',
    'preview-fill-screen.png': '뷰포트 · 화면 채움',
    'preview-layout-option-hidden.png': '뷰포트 · 가로에서 세로 영상 배치 항목 숨김',
        'preview-global-off.png': '뷰포트 · 원본 MOVIE OFF와 불투명도 0%',
    'preview-native-off-draft-on.png': '뷰포트 · 양수 불투명도 초안으로 미리 표시',
    'preview-native-on-saved.png': '뷰포트 · 저장 후 원본 MOVIE ON과 양수 값 복원',
    'preview-language-en.png': 'English',
    'preview-language-ja.png': '日本語',
    'preview-language-ko.png': '한국어',
    'preview-language-sc.png': '简体中文',
    'preview-language-tc.png': '繁體中文',
}


def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--evidence-name', default='viewport-bga-sync-20261203')
    args = parser.parse_args()
    assert re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]*',args.evidence_name), 'Evidence name must be one directory component'
    DEST = ROOT/'reference'/args.evidence_name/'samples'
    # Validate every required run before creating any sample output.
    validated = []
    for folder, runtime_name, title, mode in RUNS:
        runtime = QA/runtime_name
        result, verification = load(runtime/'movie-options.json'), load(runtime/'verification.json')
        assert result['status'] == verification['status'] == 'PASS'
        assert result['mode'] == mode
        assert result['portraitVideoOptionVisible'] == result['vertical']
        assert result['previewBgaOptionVisible'] is False
        assert result['previewBgaCheckboxVisible'] is True
        assert result['movieOpacityOptionVisible'] is True
        assert result['previewDefaultEnabled'] is True
        assert result['localizedPreviewLabels'] == {'en':'Preview BGA','ja':'プレビューBGA','ko':'프리뷰 BGA','sc':'预览BGA','tc':'預覽BGA'}
        assert verification['privateDesktop'] is True and verification['audioSink'] == 'discard-only mock'
        assert len(result['imageNames']) == (22 if mode == 'full-options' else 6)
        assert set(result['imageNames']) == {x['file'] for x in verification['images']}
        for entry in verification['images']:
            assert entry['file'] in LABELS
            assert digest(runtime/'movie-options-captures'/entry['file']) == entry['sha256']
        validated.append((folder,runtime,title,mode,result,verification))
    builds = {v['buildId'] for *_,v in validated}
    executables = {v['exeSha256'] for *_,v in validated}
    assert len(builds) == len(executables) == 1, 'All images must use the same verified build'
    assert DEST.resolve().is_relative_to((ROOT/'reference').resolve())
    DEST.mkdir(parents=True,exist_ok=True)
    records, summaries, sections = [], [], []
    for folder,runtime,title,mode,result,verification in validated:
        target = DEST/folder
        target.mkdir(exist_ok=True)
        for filename in ('movie-options.json','verification.json','host.txt'):
            shutil.copy2(runtime/filename,target/filename)
        for entry in verification['images']:
            filename = entry['file']
            shutil.copy2(runtime/'movie-options-captures'/filename,target/filename)
            assert digest(target/filename) == entry['sha256']
            records.append(dict(path=f'{folder}/{filename}',sha256=entry['sha256'],width=entry['width'],height=entry['height']))
        summaries.append(dict(folder=folder,mode=mode,width=result['width'],height=result['height'],checkCount=result['checkCount'],imageCount=len(result['imageNames']),
                              layoutMeanAbsoluteImageDifference=verification.get('layoutImageMeanAbsoluteDifferenceExcludingFps'),opacityPixels=verification.get('opacityPixels')))
        figures = []
        # Put ordinary play comparisons before UI shots; the landscape is the
        # mod's native horizontal path, not a pristine-upstream executable.
        for filename,label in LABELS.items():
            if filename not in result['imageNames']:
                continue
            link=f'{folder}/{filename}'
            figures.append(f'<figure><a href="{link}" target="_blank"><img src="{link}" loading="lazy" alt="{html.escape(title+" / "+label)}"></a><figcaption>{html.escape(label)} · 원본 PNG</figcaption></figure>')
        scope = '설정 동작·저장·복원 + 화면·언어 검사' if mode=='full-options' else '화면 배치·5개 언어 표시 검사'
        sections.append(f'<section id="{folder}"><h2>{title}</h2><p>{scope} · <a href="{folder}/movie-options.json">런타임 결과</a> · <a href="{folder}/verification.json">해시 검증</a></p><div class="grid">{"".join(figures)}</div></section>')
    assert len(records)==62
    result=dict(status='PASS',buildId=next(iter(builds)),exeSha256=next(iter(executables)),imageCount=len(records),copiedWithoutModification=True,
                source='Actual mod GameMain and SkinOverlay using authored synthetic KSH and autoplay',renderer='WARP',audioSink='discard-only mock',privateDesktop=True,
                limitations=['Not a pristine-upstream screenshot comparison','No physical input/audio latency or GPU performance measurement','Option handlers exercised directly; not physical-key E2E'],runs=summaries,images=records)
    (DEST/'verification.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    nav=' · '.join(f'<a href="#{f}">{t}</a>' for f,_,t,_ in RUNS)
    page='''<!doctype html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>BGA 배치와 프리뷰 표시 검증</title><style>
body{margin:0;background:#111820;color:#e7edf4;font:16px/1.7 system-ui,sans-serif}main{max-width:1450px;margin:auto;padding:28px}a{color:#8dceff}.note{padding:20px;background:#1b2934;border:1px solid #3c5364;border-radius:10px}h2{margin-top:54px;border-bottom:1px solid #405260;padding-bottom:10px}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:22px}figure{margin:0 0 25px}img{max-width:100%;max-height:850px;display:block;margin:auto}figcaption{text-align:center;margin-top:8px;color:#bdcad6}nav{margin:20px 0}code{word-break:break-all}@media(max-width:760px){.grid{grid-template-columns:1fr}main{padding:14px}}
</style><main><h1>BGA 배치와 프리뷰 표시 검증</h1>
<p>기본 켜짐인 상단 프리뷰 BGA 체크박스, 설정 조정 후 5초 자동 표시, 수동 표시 유지, BGA 불투명도를 실제 모드 실행으로 확인한 자료입니다. 실제 기본 피아노 프리뷰의 제공 BGA와 5개 언어 UI도 포함합니다. PNG는 원본 바이트 그대로 복사했으며 클릭하면 원래 해상도로 열립니다.</p>
<div class="note"><strong>화면을 읽는 방법</strong><p>세로의 두 일반 플레이 이미지는 같은 채보·시각에서 영상 배치만 바꾼 화면입니다. 가로는 이 모드의 기존 가로 렌더 경로이며, 수정하지 않은 원본 게임의 비교 실행 사진은 아닙니다. 프리뷰 숨김은 뷰포트에만 적용되며 일반 플레이에는 영향을 주지 않습니다. 원본 MOVIE OFF는 불투명도 0%와 동기화됩니다. 뷰포트의 양수 불투명도는 초안 프리뷰에 즉시 적용되며 저장할 때 원본 MOVIE도 ON으로 바뀝니다. 취소하면 원래 설정을 유지합니다.</p><p>무음 테스트 채보·자동 플레이·버리는 오디오 콜백·비공개 데스크톱을 사용했습니다. 실제 장치로 소리를 출력하지 않았고 사용자 데스크톱으로 전환하거나 포커스를 가져오지 않았습니다. 화면의 FPS는 WARP 소프트웨어 렌더링 값으로 실제 GPU 성능 지표가 아닙니다. 물리 입력·오디오 지연과 실제 키보드 전체 E2E는 이 자료의 검증 범위에 포함하지 않습니다.</p></div>
'''
    page+=f'<p>빌드 <code>{html.escape(result["buildId"])}</code> · <a href="verification.json">62개 이미지 검증</a> · <a href="RESULT_KO.md">한국어 결과 요약</a></p><nav>{nav}</nav>'
    page+=''.join(sections)+'</main></html>'
    (DEST/'index.html').write_text(page,encoding='utf-8')
    table='\n'.join(f'| {r["width"]}×{r["height"]} | {"전체 옵션 검사" if r["mode"]=="full-options" else "5언어 화면 검사"} | {r["imageCount"]} | PASS |' for r in summaries)
    text=f'''# BGA 옵션 검증 결과

빌드: `{result['buildId']}`

EXE SHA256: `{result['exeSha256']}`

| 해상도 | 범위 | 원본 PNG | 결과 |
| --- | --- | ---: | --- |
{table}

720×1280·1280×720에서는 실제 뷰포트 옵션 처리 함수를 통해 다음을 확인했습니다.

- 세로에서는 레인 기준 / 화면 채움 항목 표시와 전환·즉시 반영.
- 가로에서는 세로 영상 배치 항목 숨김, 직접 조정 무시와 기존 비기본 선택값 보존.
- 프리뷰 BGA는 일반 설정 행에서 제외하고 가로·세로 프리뷰 이미지 밖 상단 체크박스로 표시; 기본값 켜짐, 기존 명시적 꺼짐 보존.
- 불투명도·세로 배치 입력 시 임시 켜짐과 강조, 4.999초 유지 / 정확히 5초에 종료, 마지막 입력과 범위 끝값 입력 시 타이머 재시작.
- 수동 ON 유지, 수동 OFF로 임시 표시 취소, 저장·취소 시 임시 상태를 영구 설정으로 저장하지 않음.
- 불투명도 0/50/100%의 동일 채보 시각 이미지 비교; 중간값 합성과 불투명한 점수 글자 보존.
- 실제 기본 피아노 채보에 포함된 무음 BGA를 오버라이드 없이 재생.
- 배치·프리뷰 표시 변경 시 차트 시계와 배경 애니메이션 기준 시각 유지.
- 프리뷰 숨김 / 다시 표시 시 디코더 비활성화 / 재활성화.
- 채보 동영상 오프셋 유지, 설정 취소와 저장 후 다시 읽기.
- 프리뷰 숨김이 일반 플레이에 영향을 주지 않음.
- 원본 MOVIE OFF ↔ 불투명도 0%, ON ↔ 기억한 양수 값 복원; 반복 OFF도 마지막 값을 보존.
- 뷰포트 양수/0% 초안의 즉시 표시, 저장 시 원본 옵션 동기화, 취소 시 미변경.
- 디코더 재생성 후에도 채보 오프셋·배경 위상·진행 기준 시각 유지.

5개 해상도마다 영어·일본어·한국어·중국어 간체·번체 UI를 같은 실제 프리뷰에서 캡처했습니다. 전체 62개 PNG는 편집·재인코딩하지 않고 복사했으며 파일별 SHA256은 `verification.json`에 있습니다.

실제 장치로 소리를 출력하지 않았고 사용자 데스크톱으로 전환하거나 포커스를 가져오지 않았습니다.

가로 화면도 모드 빌드입니다. 수정하지 않은 원본과의 픽셀 동일성을 주장하지 않습니다. WARP·자동 플레이·무음 모의 ASIO를 사용했으므로 실제 GPU 성능, 물리 버튼·이어폰 지연, 실제 키보드 전체 E2E는 별도 검증이 필요합니다.
'''
    (DEST/'RESULT_KO.md').write_text(text,encoding='utf-8')
    print(json.dumps(dict(status='PASS',images=len(records),gallery=str(DEST/'index.html')),ensure_ascii=False))


if __name__=='__main__':
    main()
