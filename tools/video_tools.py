"""Reads playtest recordings made by scripts/record_game.ps1 (ours, stop 40).

  python tools/video_tools.py frames  VIDEO --at 812.5 [--game] [--count 6] [--step 0.0167] [--out DIR] [--width 960]
  python tools/video_tools.py stutter VIDEO [--from S] [--to S] [--game] [--csv FILE]

Times are video seconds, or with --game the game's own seconds (the "[gs-stats] N s" clock of the log), converted with
the offset in the recording's .json. "frames" writes PNGs a session can look at. "stutter" measures how smoothly the
picture moves: ffmpeg's signalstats gives each video frame's mean difference from the one before (YDIF); a frame that
is (almost) identical to the previous one while the scene is moving is a repeat, i.e. that display refresh showed no
new picture. Per second it prints the new pictures, the repeats and the longest run of repeats; a steady 30 fps game
shows a regular "new, repeat" pattern, judder shows as irregular runs. Uses only the standard library and the ffmpeg
the build downloaded.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FFMPEG = os.path.join(ROOT, 'out', 'game', 'ThirdParty', 'ffmpeg-prefix', 'src', 'ffmpeg_external', 'bin', 'ffmpeg.exe')


def offset_of(video):
    side = os.path.splitext(video)[0] + '.json'
    if not os.path.exists(side):
        sys.exit(f'no {side}: --game needs the recording\'s .json')
    with open(side, encoding='utf-8-sig') as f:
        return float(json.load(f)['offset_s'])


def to_video_time(video, t, game):
    return t - offset_of(video) if game else t


def cmd_frames(a):
    out = a.out or os.path.splitext(a.video)[0] + '_frames'
    os.makedirs(out, exist_ok=True)
    start = to_video_time(a.video, a.at, a.game)
    for i in range(a.count):
        t = start + i * a.step
        name = os.path.join(out, f'{"g" if a.game else "v"}{a.at + i * a.step:09.3f}.png')
        subprocess.run([FFMPEG, '-hide_banner', '-loglevel', 'error', '-ss', f'{t:.3f}', '-i', a.video, '-frames:v', '1',
                        '-vf', f'scale={a.width}:-2', '-y', name], check=True)
        print(name)


def cmd_stutter(a):
    with tempfile.TemporaryDirectory() as tmp:
        meta = os.path.join(tmp, 'ydif.txt')
        args = [FFMPEG, '-hide_banner', '-loglevel', 'error']
        offset = offset_of(a.video) if a.game else 0.0
        if a.start is not None:
            args += ['-ss', f'{a.start - offset:.3f}']
        args += ['-i', a.video]
        if a.end is not None:
            args += ['-t', f'{(a.end - a.start) if a.start is not None else (a.end - offset):.3f}']
        # The metadata filter's file name is an option value: escape the drive colon and backslashes for ffmpeg.
        esc = meta.replace('\\', '/').replace(':', '\\:')
        args += ['-vf', f"scale=320:-2,signalstats,metadata=print:key=lavfi.signalstats.YDIF:file='{esc}'", '-f', 'null', '-']
        subprocess.run(args, check=True)
        times, difs = [], []
        t = None
        for line in open(meta, encoding='utf-8', errors='replace'):
            m = re.search(r'pts_time:([\d.]+)', line)
            if m:
                t = float(m.group(1))
            m = re.search(r'YDIF=([\d.]+)', line)
            if m and t is not None:
                times.append(t)
                difs.append(float(m.group(1)))
    base = (a.start - offset) if a.start is not None else 0.0
    shift = offset if a.game else 0.0
    rows = []
    sec = {}
    for i, (t, d) in enumerate(zip(times, difs)):
        sec.setdefault(int(base + t), []).append(d)
    for s in sorted(sec):
        ds = sec[s]
        moving = sorted(ds)[len(ds) // 2] > 0.3 or max(ds) > 2.0
        repeat = [d < 0.05 for d in ds]
        runs, run = [], 0
        for r in repeat:
            if r:
                run += 1
            elif run:
                runs.append(run)
                run = 0
        if run:
            runs.append(run)
        new = len(ds) - sum(repeat)
        pattern = ''.join('.' if r else '|' for r in repeat)
        rows.append((s + shift, len(ds), new, max(runs) if runs else 0, moving, pattern))
    label = 'game s' if a.game else 'video s'
    print(f'{label:>8} frames  new  longest-repeat  moving  pattern (| new picture, . repeat)')
    for s, n, new, longest, moving, pattern in rows:
        print(f'{s:8.0f} {n:6d} {new:4d} {longest:15d}  {"yes" if moving else "no ":>6}  {pattern}')
    if a.csv:
        with open(a.csv, 'w', encoding='utf-8') as f:
            f.write('second,frames,new,longest_repeat,moving\n')
            for s, n, new, longest, moving, _ in rows:
                f.write(f'{s:.0f},{n},{new},{longest},{int(moving)}\n')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='cmd', required=True)
    f = sub.add_parser('frames')
    f.add_argument('video')
    f.add_argument('--at', type=float, required=True)
    f.add_argument('--game', action='store_true')
    f.add_argument('--count', type=int, default=1)
    f.add_argument('--step', type=float, default=1 / 60)
    f.add_argument('--out')
    f.add_argument('--width', type=int, default=960)
    s = sub.add_parser('stutter')
    s.add_argument('video')
    s.add_argument('--from', dest='start', type=float)
    s.add_argument('--to', dest='end', type=float)
    s.add_argument('--game', action='store_true')
    s.add_argument('--csv')
    a = p.parse_args()
    {'frames': cmd_frames, 'stutter': cmd_stutter}[a.cmd](a)


if __name__ == '__main__':
    main()
