"""Generate the project-owned, silent viewport BGA (no external media).

Requires Pillow and ffmpeg only when regenerating the committed asset.
The game uses the checked-in MP4 directly; it needs neither build tool.
"""
from pathlib import Path
import argparse
import hashlib
import math
import subprocess
from PIL import Image, ImageDraw


def generate(ffmpeg, target):
    width, height, fps, seconds = 640, 360, 30, 6
    target.parent.mkdir(parents=True, exist_ok=True)
    command = [str(ffmpeg), "-hide_banner", "-loglevel", "error", "-y",
               "-f", "rawvideo", "-pixel_format", "rgb24", "-video_size", "640x360",
               "-framerate", str(fps), "-i", "pipe:0", "-an", "-c:v", "libx264",
               "-threads", "1", "-preset", "medium", "-crf", "22", "-pix_fmt", "yuv420p",
               "-movflags", "+faststart", "-map_metadata", "-1", str(target)]
    process = subprocess.Popen(command, stdin=subprocess.PIPE)
    try:
        for index in range(fps * seconds):
            phase = 2 * math.pi * index / (fps * seconds)
            frame = Image.new("RGB", (width, height), (11, 24, 38))
            draw = ImageDraw.Draw(frame)
            for x in range(0, width, 40):
                draw.line((x, 0, x, height), fill=(21, 43, 59), width=1)
            for y in range(0, height, 40):
                draw.line((0, y, width, y), fill=(21, 43, 59), width=1)
            draw.rectangle((20, 20, width-21, height-21), outline=(75, 140, 160), width=2)
            draw.line((40, 110, 600, 110), fill=(48, 104, 123), width=2)
            center_x = 320 + round(45 * math.sin(phase))
            center_y = 72 + round(9 * math.cos(phase))
            draw.ellipse((center_x-24, center_y-24, center_x+24, center_y+24),
                         fill=(49, 129, 145), outline=(132, 223, 226), width=3)
            draw.polygon(((center_x-12, center_y), (center_x, center_y-12),
                          (center_x+12, center_y), (center_x, center_y+12)), fill=(193, 244, 241))
            draw.text((260, 137), "PREVIEW BGA", fill=(171, 213, 222), font_size=20)
            draw.text((230, 169), "POSITION / OPACITY", fill=(93, 150, 169), font_size=18)
            draw.line((220, 208, 420, 208), fill=(58, 117, 139), width=2)
            tick = 320 + round(95 * math.sin(phase))
            draw.ellipse((tick-4, 204, tick+4, 212), fill=(132, 223, 226))
            process.stdin.write(frame.tobytes())
    finally:
        process.stdin.close()
    if process.wait() != 0:
        raise RuntimeError("Preview video encoding failed")
    print(str(target))
    print("SHA256: " + hashlib.sha256(target.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", type=Path, required=True)
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parents[1] / "kshootmania/App/skin_preview/Preview_BGA.mp4")
    args = parser.parse_args()
    generate(args.ffmpeg, args.output)
