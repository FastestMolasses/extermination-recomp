#!/usr/bin/env python3
"""The comparison tool's offline audio carries the movie's PCM
(make test-movie-field; about 4 s).

The decomp's tools/video_compare/ records the port with EM_INPUT_RECORD,
plays the recording back with EM_REPLAY_AUDIO (no audio device: em_replay
pulls the shared mixer em_bgm_render_offline on the game thread, 800.8
frames a step, into a WAV) and puts the WAV beside the original's audio.
The movies' sound is core 1's sound data input from the IOP backend: the
movie player's feed moves the PCM to the IOP buffer and the sound driver's
channel-1 callback mixes it into the Auto DMA's input (docs/IOP_STREAM.md
"The PCM input path"; its placement is proven sample for sample against the
original by make test-iop-pcm-input). This check:

  1. records a short run: EM_NEW_GAME=1 (the comparison video's switch,
     which holds START on the New Game movie as the video's recording
     does), stopped at the AREA11 opening's first frame
     (EM_NEW_GAME_STATE_TEST);
  2. plays it back with EM_REPLAY_AUDIO;
  3. asserts the run log's movie sound line: the key-on's step, the PCM
     frames the feed gave the EE ring and the bytes it sent to the IOP;
  4. asserts the WAV's movie sound: silent until two to three fields after
     the key-on's step (the key-on leaves with the next exchange, the
     driver's next tick runs it, the next half boundary mixes, the Auto
     DMA plays it 768 samples later), then the movie's PCM16 frames from
     frame 6,144 on (the original never plays the first 6,144: the feed's
     first pass after the key-on overwrites them), consecutive and bit for
     bit as the stage plays them (x 0x7FFF the driver's record volume,
     x BVOL 0x7FFF, x the master 0x3FFF, each floored; EM_SOUND_DRY_MIX=1:
     x 0x7FFF only) for at least a field, and silent again from the tail
     mute (the masters 0) until the movie's end.
"""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

BIN = os.environ.get('EM_BIN', 'build/extermination')
MOVIE_TEST = 'build/movie_test'
E900 = 'assets/startup/intro.mov'


def run(env, out, name):
    e = {k: v for k, v in os.environ.items() if not k.startswith('EM_') or k == 'EM_SOUND_DRY_MIX'}
    e.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_NEW_GAME='1', EM_NEW_GAME_STATE_TEST=str(out / f'{name}.img'))
    e.update(env)
    p = subprocess.run([BIN], env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=300)
    (out / f'{name}.log').write_text(p.stdout)
    assert p.returncode == 0, (name, p.returncode, p.stdout[-2000:])
    return p.stdout


def main():
    assert Path(MOVIE_TEST).exists(), 'build/movie_test is missing (make test-movie-field builds it)'
    with tempfile.TemporaryDirectory(prefix='replay_movie_audio_', dir='build') as tmp:
        out = Path(tmp)
        rec, wav, log = out / 'run.rec', out / 'run.wav', out / 'play.rec'
        run({'EM_INPUT_RECORD': str(rec)}, out, 'record')
        text = run({'EM_INPUT_PLAY': str(rec), 'EM_REPLAY_AUDIO': str(wav), 'EM_INPUT_RECORD': str(log)}, out,
                   'play')
        begin = re.findall(r'^startup: movie 0 \(E900\.PSS\) for the game task', text, re.M)
        sound = re.findall(r'^startup: movie sound: key-on at step (-?\d+), (\d+) PCM frames to the EE ring, '
                           r'(\d+) bytes to the IOP buffer', text, re.M)
        end = re.findall(r'^startup: movie (\w+), .*; (\d+) steps .*$', text, re.M)
        assert len(begin) == 1 and len(sound) == 1 and len(end) == 1, ('one New Game movie in the playback',
                                                                       begin, sound, end)
        keyon, fed, sent = (int(x) for x in sound[0])
        outcome = end[0][0]
        assert outcome == 'skipped', ('the switch skips the New Game movie', outcome)
        assert keyon >= 0 and fed >= 6144 + 800 and sent >= 0x6000 + 0x5C00, ('the movie sounded too little to check',
                                                                             keyon, fed, sent)
        ref = out / 'e900.raw'
        subprocess.run([MOVIE_TEST, '--pcm', E900, str(fed), str(ref)], check=True)
        raw = ref.read_bytes()
        assert len(raw) == 4 * fed, ('the decoder\'s PCM', len(raw), fed)
        x = struct.unpack(f'<{len(raw) // 2}h', raw)[2 * 6144:]
        dry = os.environ.get('EM_SOUND_DRY_MIX') == '1'
        # the driver's records (x 0x7FFF), then the stage: BVOL 0x7FFF and the master 0x3FFF (32766)
        want = [v * 32767 >> 15 for v in x] if dry else [((v * 32767 >> 15) * 32767 >> 15) * 32766 >> 15 for v in x]
        data = wav.read_bytes()
        assert data[:4] == b'RIFF' and data[36:40] == b'data', 'the WAV header'
        size = struct.unpack_from('<I', data, 40)[0]
        got = struct.unpack(f'<{size // 2}h', data[44:44 + size])
        lo = keyon * 4004 // 5                          # the key-on step's first frame
        first = next(i for i in range(2 * lo, len(got), 2) if got[i] or got[i + 1]) // 2
        k0 = next(i for i in range(0, len(want), 2) if want[i] or want[i + 1]) // 2
        assert 801 + 768 <= first - lo + k0 <= 2 * 801 + 768 + 256, ('the movie sound starts too early or late',
                                                                     first - lo, k0)
        same = 0
        while 2 * (first + same) + 1 < len(got) and 2 * (k0 + same) + 1 < len(want) and \
                got[2 * (first + same):2 * (first + same) + 2] == tuple(want[2 * (k0 + same):2 * (k0 + same) + 2]):
            same += 1
        assert same >= 801, ('the WAV does not hold the movie\'s PCM from frame 6144 as the stage plays it', same,
                            got[2 * (first + same):2 * (first + same) + 2], want[2 * (k0 + same):2 * (k0 + same) + 2])
        tail = got[2 * (first + same):2 * (first + same) + 2 * 1600]
        if not dry:
            assert not any(tail), 'the movie\'s sound goes on after its PCM run (the tail mute)'
        print(f'replay movie audio: the New Game movie {outcome}; key-on at step {keyon}; {fed} PCM frames fed, '
              f'{sent} bytes to the IOP; the WAV is silent until frame {first} ({first - lo} after the key-on '
              f'step\'s first), then holds PCM frames {6144 + k0}..{6144 + k0 + same - 1} bit for bit as the '
              f'{"dry mix" if dry else "stage"} plays them{"" if dry else ", then silence (the tail mute)"}')
    print('replay movie audio: PASS')


if __name__ == '__main__':
    main()
