#!/usr/bin/env python3
"""Headless host for the Dungeonheart core: loads the libretro core and its picture file with no RetroArch, with
scripted pads, PNG screenshots, WAV audio and a way to read and write the game's variables by name.

  host.py --frames 600 --shot 120,300 --out build/shots --input "100-200:1R;150-200:2U"

Input: FROM-TO:<port><buttons>, ports 1 and 2, buttons U D L R X(cross) O(circle) Q(square) T(triangle) S(start) E(select).
DH_CORE and DH_DATA name another core and picture file than the ones `make` builds.
libretro API: https://github.com/libretro/RetroArch/blob/master/libretro-common/include/libretro.h
"""
import argparse, ctypes as C, os, struct, subprocess, sys, wave
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.environ.get('DH_CORE') or os.path.join(HERE, '..', 'build', 'dungeonheart_libretro.so')
DATA = os.environ.get('DH_DATA') or os.path.join(HERE, '..', 'build', 'dungeonheart.dh')
SYS = os.path.join(HERE, '..', 'build', 'sys')
PAD = {'X': 0, 'Q': 1, 'E': 2, 'S': 3, 'U': 4, 'D': 5, 'L': 6, 'R': 7, 'O': 8, 'T': 9}
ENV_GET_CAN_DUPE, ENV_GET_SYSTEM_DIRECTORY, ENV_SET_PIXEL_FORMAT = 3, 9, 10
ENV_GET_VARIABLE, ENV_GET_VARIABLE_UPDATE, ENV_GET_SAVE_DIRECTORY = 15, 17, 31

class GameInfo(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p), ('size', C.c_size_t), ('meta', C.c_char_p)]
class Geometry(C.Structure):
    _fields_ = [('bw', C.c_uint), ('bh', C.c_uint), ('mw', C.c_uint), ('mh', C.c_uint), ('aspect', C.c_float)]
class Timing(C.Structure):
    _fields_ = [('fps', C.c_double), ('sample_rate', C.c_double)]
class AVInfo(C.Structure):
    _fields_ = [('geometry', Geometry), ('timing', Timing)]
class Variable(C.Structure):
    _fields_ = [('key', C.c_char_p), ('value', C.c_char_p)]

class Host:
    def __init__(self, options=None, audio=False):
        path = DATA
        self.core = C.CDLL(os.path.abspath(CORE))
        self.fmt, self.frame, self.n = 0, None, 0
        self.keep_audio, self.audio = audio, bytearray()
        self.held = [set(), set()]            # libretro ids held on each port right now
        self.script = []
        self._opts = {k.encode(): C.c_char_p(v.encode()) for k, v in (options or {}).items()}
        self._sysdir = C.c_char_p(os.path.abspath(SYS).encode())
        self._cb = [C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)(self.env),
                    C.CFUNCTYPE(None, C.c_void_p, C.c_uint, C.c_uint, C.c_size_t)(self.video),
                    C.CFUNCTYPE(None, C.c_int16, C.c_int16)(lambda l, r: None),
                    C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)(self.abatch),
                    C.CFUNCTYPE(None)(lambda: None),
                    C.CFUNCTYPE(C.c_int16, C.c_uint, C.c_uint, C.c_uint, C.c_uint)(self.state)]
        c = self.core
        c.retro_set_environment(self._cb[0]); c.retro_set_video_refresh(self._cb[1])
        c.retro_set_audio_sample(self._cb[2]); c.retro_set_audio_sample_batch(self._cb[3])
        c.retro_set_input_poll(self._cb[4]); c.retro_set_input_state(self._cb[5])
        c.retro_init()
        info = GameInfo(os.path.abspath(path).encode(), None, 0, None)
        c.retro_load_game.restype = C.c_bool
        if not c.retro_load_game(C.byref(info)):
            raise SystemExit('core refused ' + path)
        av = AVInfo(); c.retro_get_system_av_info(C.byref(av))
        self.fps, self.rate = av.timing.fps, av.timing.sample_rate
        c.retro_get_memory_data.restype = C.c_void_p
        c.retro_get_memory_size.restype = C.c_size_t
        self.ram_ptr, self.ram_size = c.retro_get_memory_data(2), c.retro_get_memory_size(2)

    def env(self, cmd, data):
        cmd &= 0xFFFF
        if cmd == ENV_SET_PIXEL_FORMAT:
            self.fmt = C.cast(data, C.POINTER(C.c_int))[0]; return True
        if cmd in (ENV_GET_SYSTEM_DIRECTORY, ENV_GET_SAVE_DIRECTORY):
            C.cast(data, C.POINTER(C.c_char_p))[0] = self._sysdir; return True
        if cmd == ENV_GET_CAN_DUPE:
            C.cast(data, C.POINTER(C.c_bool))[0] = True; return True
        if cmd == ENV_GET_VARIABLE_UPDATE:
            C.cast(data, C.POINTER(C.c_bool))[0] = False; return True
        if cmd == ENV_GET_VARIABLE:
            var = C.cast(data, C.POINTER(Variable))
            if var[0].key in self._opts:
                var[0].value = self._opts[var[0].key]; return True
            return False
        return False

    def video(self, data, w, h, pitch):
        if data:
            self.frame = (C.string_at(data, pitch * h), w, h, pitch)

    def abatch(self, data, frames):
        if self.keep_audio:
            self.audio += C.string_at(data, frames * 4)
        return frames

    def state(self, port, device, index, ident):
        if device != 1 or port > 1:
            return 0
        if ident in self.held[port]:
            return 1
        for a, b, p, ids in self.script:
            if p == port and a <= self.n <= b and ident in ids:
                return 1
        return 0

    def run(self, frames=1):
        for _ in range(frames):
            self.core.retro_run(); self.n += 1

    def image(self):
        raw, w, h, pitch = self.frame
        if self.fmt == 2:
            a = np.frombuffer(raw, dtype='<u2').reshape(h, pitch // 2)[:, :w]
            rgb = np.dstack(((a >> 11) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31)).astype(np.uint8)
        elif self.fmt == 1:
            a = np.frombuffer(raw, dtype=np.uint8).reshape(h, pitch // 4, 4)[:, :w]
            rgb = a[:, :, [2, 1, 0]]
        else:
            a = np.frombuffer(raw, dtype='<u2').reshape(h, pitch // 2)[:, :w]
            rgb = np.dstack((((a >> 10) & 31) * 255 // 31, ((a >> 5) & 31) * 255 // 31, (a & 31) * 255 // 31)).astype(np.uint8)
        return Image.fromarray(rgb)

    def shot(self, path):
        self.image().save(path)

    def peek(self, addr, n=1):
        return C.string_at(self.ram_ptr + addr, n)
    def peek32(self, addr): return struct.unpack('<I', self.peek(addr, 4))[0]
    def peek16(self, addr): return struct.unpack('<H', self.peek(addr, 2))[0]
    def peeks32(self, addr): return struct.unpack('<i', self.peek(addr, 4))[0]
    def poke(self, addr, data):
        C.memmove(self.ram_ptr + addr, bytes(data), len(data))
    def poke32(self, addr, v): self.poke(addr, struct.pack('<I', v & 0xFFFFFFFF))

    def save_wav(self, path):
        with wave.open(path, 'wb') as w:
            w.setnchannels(2); w.setsampwidth(2); w.setframerate(int(round(self.rate))); w.writeframes(bytes(self.audio))

def symbols():
    """Name -> address of every variable in the core, so tests read them by name. Addresses are offsets into the
    loaded core, which is what the core hands out as its memory."""
    out = {}
    for line in subprocess.run(['nm', '--defined-only', CORE], capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) == 3: out[p[2]] = int(p[0], 16)
    return out

def parse_input(spec):
    out = []
    for part in filter(None, (spec or '').split(';')):
        rng, keys = part.split(':')
        a, b = (int(x) for x in rng.split('-'))
        out.append((a, b, int(keys[0]) - 1, {PAD[k] for k in keys[1:]}))
    return out

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--frames', type=int, default=300)
    ap.add_argument('--shot', default=''); ap.add_argument('--out', default='build/shots')
    ap.add_argument('--input', default=''); ap.add_argument('--wav'); ap.add_argument('--peek', default='')
    a = ap.parse_args()
    m = Host(audio=bool(a.wav))
    m.script = parse_input(a.input)
    os.makedirs(a.out, exist_ok=True)
    shots = {int(x) for x in a.shot.split(',') if x}
    sym = symbols() if a.peek else {}
    for f in range(1, a.frames + 1):
        m.run()
        if f in shots:
            m.shot(os.path.join(a.out, 'f%05d.png' % f))
    for name in filter(None, a.peek.split(',')):
        print(name, hex(sym[name]), m.peeks32(sym[name]))
    if a.wav: m.save_wav(a.wav)
    print('ran', a.frames, 'frames at', m.fps, 'fps,', m.frame[1:3] if m.frame else None)

if __name__ == '__main__':
    main()
