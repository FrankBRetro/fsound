import glob, os, shutil, subprocess, sys, tempfile, unittest

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}

import array, io, math, wave
LEAVE = 'key ^Q\nclicktext Discard\n'


def wav(rate, bits, *channels):
    o = io.BytesIO()
    w = wave.open(o, 'wb')
    w.setnchannels(len(channels))
    w.setsampwidth(bits // 8)
    w.setframerate(rate)
    all = [v for frame in zip(*channels) for v in frame]
    w.writeframes(bytes(v + 128 for v in all) if bits == 8 else array.array('h', all).tobytes())
    w.close()
    return o.getvalue()


def sine(n, rate, hz, high):
    return [round(high * math.sin(2 * math.pi * hz * i / rate)) for i in range(n)]


def waves(v):
    return sum(a < 0 <= b for a, b in zip(v, v[1:]))


class Tests(App):
    def sound(self, n):                         # rate, bits, channels as lists
        w = wave.open(io.BytesIO(self.get(n, None)))
        b, c = w.readframes(w.getnframes()), w.getnchannels()
        v = [x - 128 for x in b] if w.getsampwidth() == 1 else list(array.array('h', b))
        return w.getframerate(), w.getsampwidth() * 8, [v[i::c] for i in range(c)]

    def rexx(self, *pairs, **more):             # commands with their answers
        s = ''
        for p in pairs:
            c, want = p if isinstance(p, tuple) else (p, None)
            rc = 0
            if c[0] == '!':
                rc, c = 10, c[1:]
            s += 'rexx %d %s\n' % (rc, c) + ('result %s\n' % want if want is not None else '')
        env = {k: v for k, v in more.items() if k.startswith('EMU')}
        return self.run_(more.get('before', '') + s + more.get('end', 'rexx 0 SAVE C:\\OUT.WAV\n' + LEAVE), *more.get('args', ()), EMU_REXX=1, **env)

    def test_look(self):
        a = [round(v * (1 - i % 6000 / 6000)) for i, v in enumerate(sine(24000, 12517, 100, 30000))]
        self.put('A.WAV', wav(12517, 16, a, [v // 2 for v in a]))
        for env in self.MODES:
            self.run_('idle\nshot a.ppm\ndrag 200 200 400 220\nshot b.ppm\nmenu Sound|Kind\nexpect 12517\nshot c.ppm\nkey Undo\nkey ^D\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nkey ^F\nidle\nshot d.ppm\nkey ^Q\n', 'A.WAV', **env)

    def test_files(self):                       # what is read is written again
        v = [i % 256 - 128 for i in range(701)]
        for bits, rate, ch in (8, 25033, [v]), (16, 44100, [[x * 256 + 7 for x in v], [-x for x in v]]):
            self.put('A.WAV', wav(rate, bits, *ch))
            self.rexx(('INFO', '=701 %d %d %d' % (rate, bits, len(ch))), 'SAVE C:\\A.AVR', 'SAVE C:\\A.AU', 'SAVE C:\\A.RAW', '!SAVE C:\\NO\\A.WAV', args=('A.WAV',), end='rexx 0 QUIT\n')
            self.assertEqual(self.get('A.AVR', None)[:4], b'2BIT')
            self.assertEqual(self.get('A.AVR', None)[128:], self.get('A.RAW', None))
            for n in 'A.AVR', 'A.AU':
                self.rexx(args=(n,), end='rexx 0 SAVE C:\\OUT.WAV\nrexx 0 QUIT\n')
                self.assertEqual(self.sound('OUT.WAV'), (rate, bits, ch))
        self.put('B.WAV', 'nonsense')
        self.run_('expect not a sound\nkey Return\nkey ^Q\n', 'B.WAV')

    def test_other_wavs(self):                  # with 24 bits, more parts, a wrong length
        d = b''.join((i * 1000).to_bytes(3, 'little', signed=True) for i in range(-50, 50))
        self.put('A.WAV', b'RIFF\0\0\0\0WAVELIST\3\0\0\0abc\0fmt \x10\0\0\0\1\0\1\0' + (8000).to_bytes(4, 'little') + (24000).to_bytes(4, 'little') + b'\3\0\x18\0data\xff\xff\xff\x7f' + d)
        self.rexx(('INFO', '=100 8000 16 1'), args=('A.WAV',), end='rexx 0 SAVE C:\\OUT.WAV\nrexx 0 QUIT\n')
        self.assertEqual(self.sound('OUT.WAV')[2][0], [i * 1000 // 256 for i in range(-50, 50)])

    def test_cutting(self):
        v = list(range(-100, 100))
        self.put('A.WAV', wav(12517, 8, v))
        self.rexx('SELECT 10 20', 'CUT', ('INFO', '=190 12517 8 1'), 'SELECT 100', 'PASTE', ('SELECTION', '=100 110'), 'SELECT 0 50', 'DELETE', 'UNDO', 'REDO', '!CUT', '!SELECT 5 1000', args=('A.WAV',))
        r = v[:10] + v[20:]
        r = r[:100] + v[10:20] + r[100:]
        self.assertEqual(self.sound('OUT.WAV')[2][0], r[50:])
        self.rexx('SELECT 10 20', 'CROP', 'SELECT 0 5', 'COPY', 'SELECT 7', 'MIX', args=('A.WAV',))
        self.assertEqual(self.sound('OUT.WAV')[2][0], v[10:17] + [max(-128, v[17 + i] + v[10 + i]) for i in range(3)] + v[13:15])

    def test_undo_everything(self):
        self.put('A.WAV', wav(12517, 8, sine(3000, 12517, 500, 90), sine(3000, 12517, 900, 50)))
        did = 'GAIN 50', 'SELECT 100 900', 'REVERSE', 'FADE IN', 'ECHO 20 50', 'DELETE', 'CONVERT 8000 16 1', 'SELECT 5 5', 'INSERT NOISE 100 50', 'RATE 9000'
        self.rexx(*did, *['UNDO'] * 8, ('INFO', '=3000 12517 8 2'), args=('A.WAV',))
        self.assertEqual(self.sound('OUT.WAV'), self.sound('A.WAV'))
        self.rexx(*did, 'SAVE C:\\B.WAV', *['UNDO'] * 8, *['REDO'] * 8, args=('A.WAV',))
        self.assertEqual(self.sound('OUT.WAV'), self.sound('B.WAV'))

    def test_effects(self):
        v = sine(2000, 25033, 500, 10000)
        self.put('A.WAV', wav(25033, 16, v, [x + 1000 for x in v]))

        def does(*c):
            self.rexx(*c, args=('A.WAV',))
            return self.sound('OUT.WAV')[2]
        l, r = does('GAIN 200')
        self.assertTrue(all(abs(a - 2 * b) < 2 for a, b in zip(l, v)))
        self.assertEqual(max(does('GAIN 1000')[0]), 32767)
        self.assertTrue(32000 < max(max(c) for c in does('NORMALISE')) <= 32767)
        self.assertEqual(does('REVERSE')[0], v[::-1])
        l, r = does('CENTRE')
        self.assertTrue(abs(sum(r) / 2000) < 2 and abs(sum(l) / 2000) < 2)
        l, r = does('FADE IN')
        self.assertTrue(all(abs(l[i] - v[i] * i / 2000) < 3 for i in range(2000)))
        l, r = does('FADE OUT')
        self.assertTrue(all(abs(l[i] - v[i] * (2000 - i) / 2000) < 3 for i in range(2000)))
        l, r = does('SELECT 500 600', 'SILENCE')
        self.assertEqual(l, v[:500] + [0] * 100 + v[600:])
        l, r = does('ECHO 40 50')
        self.assertEqual(len(l), 5003)
        self.assertTrue(all(abs(l[i] - (v[i] if i < 2000 else 0) - l[i - 1001] / 2) < 400 for i in range(1001, 1900)))
        l, r = does('SMOOTH')
        self.assertTrue(9000 < max(l) < 10000)

    def test_converting(self):
        self.put('A.WAV', wav(25033, 8, sine(25033, 25033, 440, 100)))
        for rate, bits, ch in (12517, 8, 1), (6258, 16, 2), (50066, 8, 1), (44100, 16, 2), (8000, 8, 1):
            self.rexx('CONVERT %d %d %d' % (rate, bits, ch), args=('A.WAV',))
            r, b, c = self.sound('OUT.WAV')
            self.assertEqual((r, b, len(c)), (rate, bits, ch))
            self.assertTrue(abs(len(c[0]) - rate) < 3)
            for x in c:
                self.assertTrue(439 <= waves(x) <= 440)
                self.assertTrue(85 <= max(x) / (256 if b == 16 else 1) <= 101, max(x))
        self.rexx('RATE 12517', ('INFO', '=25033 12517 8 1'), '!RATE 5', args=('A.WAV',))
        self.assertEqual(self.sound('OUT.WAV')[2], self.sound('A.WAV')[2])

    def test_making(self):
        self.rexx('INSERT SINE 1000 500', ('INFO', '=12516 25033 8 1'), ('PEAK', None), 'SELECT 0', 'INSERT SILENCE 0 100', 'INSERT SQUARE 50 100', '!INSERT BANG 1 2')
        v = self.sound('OUT.WAV')[2][0]
        self.assertTrue(500 <= waves(v) <= 510)
        self.run_('key ^I\nexpect Hertz\nshot a.ppm\nkey Return\nidle\nshot b.ppm\nkey ^R\nkey ^Z\nmenu Sound|Echo\nexpect loud\nkey Return\nmenu Sound|Louder\ntype 50\nkey Return\nkey ^T\nclicktext 16 bits\nclicktext Stereo\nkey Return\nidle\nkey ^S\nkey Esc\ntype M.WAV\nkey Return\nexpect M.WAV\nkey ^Q\n')
        r, b, c = self.sound('M.WAV')
        self.assertEqual((r, b, len(c)), (25033, 16, 2))

    def test_playing(self):
        v = sine(20000, 12517, 440, 100)
        self.put('A.WAV', wav(12517, 8, v))
        self.put('B.WAV', wav(49170, 16, [x * 256 for x in v], [0] * 20000))
        out = self.rexx('PLAY', ('POSITION', None), end='idle\nshot a.ppm\nidle 40\nrexx 0 POSITION\nresult =-1\nrexx 0 QUIT\n', args=('A.WAV',), EMU_SOUND=1)
        self.assertIn('SOUND 12517 mono', out)
        self.assertIn('SOUND ends', out)
        o = self.get('SOUND.OUT', None)
        self.assertEqual([x - 256 if x > 127 else x for x in o[:len(o) if len(o) < 20000 else 20000]], v[:len(o)])
        out = self.rexx('SELECT 100 5000', 'PLAY LOOP', ('POSITION', None), 'STOP', ('POSITION', '=-1'), end='rexx 0 QUIT\n', args=('B.WAV',), EMU_SOUND=2)
        self.assertIn('SOUND 49170 Falcon', out)
        self.rexx('!PLAY', end='expect Play\nkey ^P\nexpect no DMA sound\nkey Return\nrexx 0 QUIT\n', args=('A.WAV',))

    def test_clipboard(self):                   # another kind of sound is made to fit
        self.put('A.WAV', wav(25033, 16, sine(25033, 25033, 100, 20000)))
        self.put('CLIPBRD/SCRAP.WAV', wav(12517, 8, sine(12517, 12517, 300, 100)))
        self.rexx('SELECT 25033', 'PASTE', ('INFO', '=50066 25033 16 1'), args=('A.WAV',))
        v = self.sound('OUT.WAV')[2][0]
        self.assertTrue(398 <= waves(v) <= 402)
        self.rexx('PASTE', ('INFO', '=12517 12517 8 1'))                    # an empty one takes it as it is
        self.run_('key ^A\nkey ^X\nidle\nkey ^V\nkey ^S\nkey ^Q\n', 'A.WAV')
        self.assertEqual(len(self.sound('A.WAV')[2][0]), 25033)




if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
