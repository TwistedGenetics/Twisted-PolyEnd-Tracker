# Twisted (TWP-F02): shared helpers for the CRAFTY preset library tools. Parameter facts come from the firmware's own
# code through patch_tool (info, table, factory), so the tools and the Tracker agree.
import json, os, subprocess
import numpy as np

SR = 44100
BLOCK = 128


class Tools:
    """the built host tools (build.sh) and the facts they report"""

    def __init__(self, bindir):
        self.bin = bindir
        self.info = json.loads(self._run('info'))
        self.table = json.loads(self._run('table'))
        fac = os.path.join(bindir, 'factory.bin')
        subprocess.run([os.path.join(bindir, 'patch_tool'), 'factory', fac], check=True)
        self.factory = open(fac, 'rb').read()
        self.params = self.info['params']
        self.np = self.info['np']
        self.key = {}
        for p in self.params:
            self.key[(p['name'] + ' ' + p['page']).strip()] = p['id']
        for p in self.params:
            self.key.setdefault(p['name'], p['id'])
        self.dest = {n: i for i, n in enumerate(self.info['dest_names'])}
        self.src = {n: i for i, n in enumerate(self.info['src_names'])}

    def _run(self, *a):
        return subprocess.run([os.path.join(self.bin, 'patch_tool')] + list(a), check=True,
                              capture_output=True, text=True).stdout

    def preset(self, slot):
        return bytearray(self.factory[slot * 128:(slot + 1) * 128])

    def id(self, k):
        return self.key[k]

    def text(self, k, v):
        return self.table[self.key[k]][v]

    def label_value(self, k, label, base=0):
        """a stepped value's raw value for a label: the base preset's own value when it shows that label (knob 0),
        else the choice's canonical value, so a Tracker part can always hold it exactly"""
        i = self.key[k]
        b = self.factory[base * 128 + 12 + i]
        if self.table[i][b] == label:
            return b
        p = self.params[i]
        return p['choices'][p['labels'].index(label)]

    def labels(self, k):
        return self.params[self.key[k]]['labels']

    @staticmethod
    def _num(s):
        s = s.replace(' ', '')
        for suf, m in (('KHZ', 1000.0), ('HZ', 1.0), ('MS', 0.001), ('S', 1.0)):
            if s.endswith(suf):
                try:
                    return float(s[:-len(suf)]) * m
                except ValueError:
                    return None
        return None

    def raw_for(self, k, target):
        """the raw value whose screen value (Hz or seconds) is nearest the target, on a log scale"""
        i = self.key[k]
        best = None
        for v in range(128):
            x = self._num(self.table[i][v])
            if x is None or x <= 0:
                continue
            d = abs(np.log(x / target))
            if best is None or d < best[0]:
                best = (d, v)
        return best[1]


def patch_name(b):
    return bytes(b[0:12]).split(b'\0')[0].decode()


def render(tools, patches, jobs, outdir):
    """jobs: (patch index, note, velocity, blocks held, blocks in all, file name)"""
    os.makedirs(outdir, exist_ok=True)
    pb = os.path.join(outdir, 'patches.bin')
    jb = os.path.join(outdir, 'jobs.txt')
    open(pb, 'wb').write(b''.join(bytes(p) for p in patches))
    open(jb, 'w').write('\n'.join(' '.join(map(str, j)) for j in jobs) + '\n')
    subprocess.run([os.path.join(tools.bin, 'crafty_render'), pb, jb, outdir], check=True)


def load(outdir, name):
    return np.fromfile(os.path.join(outdir, name), dtype=np.float32).reshape(-1, 2).astype(np.float64)
