"""Read-only pixel checks of the master background dimmer and foreground HUD."""
import json
from pathlib import Path
from PIL import Image, ImageStat

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT/'build/qa'
# Rectangles were selected by viewing the unchanged full-size captures. Background
# rectangles contain no highway, HUD, notes or effects. HUD rectangles contain
# the same score numerals at the same authored time, including real previews.
REGIONS = (
    ('landscape', 'render-1280x720', 'ingame', (600, 10, 700, 150), (780, 60, 1040, 100)),
    ('portrait', 'render-720x1280', 'ingame', (310, 330, 430, 400), (453, 257, 697, 291)),
    ('landscape', 'render-1280x720', 'viewport', (410, 220, 440, 290), (492, 246, 622, 266)),
    ('portrait', 'render-720x1280', 'viewport', (216, 507, 273, 536), (292, 461, 435, 482)),
)


def pixels(image):
    return list(image.get_flattened_data() if hasattr(image, 'get_flattened_data') else image.getdata())


def main():
    results = []
    for layout, runtime, mode, background, hud in REGIONS:
        a = Image.open(QA/runtime/'migration230-captures'/f'baseline-{mode}.png').convert('RGB')
        b = Image.open(QA/(runtime+'-brightness50')/'migration230-captures'/f'baseline-{mode}.png').convert('RGB')
        aa, bb = a.crop(background), b.crop(background)
        ma, mb = ImageStat.Stat(aa).mean, ImageStat.Stat(bb).mean
        half_error = max(abs(y-x*.5) for ap,bp in zip(pixels(aa),pixels(bb)) for x,y in zip(ap,bp))
        ah, bh = pixels(a.crop(hud)), pixels(b.crop(hud))
        # The stock texture uses off-white glyphs; scaled previews also filter it.
        # Choose the brightest glyph cores from the 100% capture alone, never
        # select pixels based on whether the 50% capture happens to match them.
        peak = max(min(p) for p in ah)
        core = [(ap,bp) for ap,bp in zip(ah,bh) if min(ap)==peak]
        delta = max(abs(x-y) for ap,bp in core for x,y in zip(ap,bp))
        row = dict(layout=layout, mode=mode,
                   background=dict(box=background, meanRgb100=ma, meanRgb50=mb,
                                   meanRatio=sum(mb)/sum(ma), maximumHalfBrightnessError=half_error),
                   hud=dict(box=hud, selection='Brightest score-glyph cores selected from the 100% capture only',
                            minimumChannelValue=peak, pixelCount=len(core), maximumAbsoluteChange=delta))
        assert .47 < row['background']['meanRatio'] < .53, row
        assert half_error <= 1.0, row  # 8-bit blend/filter rounding only.
        assert peak >= 240 and len(core) >= 10 and delta == 0, row
        results.append(row)
    report = dict(status='PASS',
                  method='Read-only original PNG pixel measurements. Unobstructed background patches and brightest score-glyph cores selected by visual inspection. Semi-transparent HUD backdrop panels composite against the changed background and are not asserted pixel-identical. No image files changed.',
                  tests=results)
    (QA/'brightness-comparison.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report,indent=2))


if __name__ == '__main__':
    main()
