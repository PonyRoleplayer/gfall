import sys, bisect, subprocess, collections
exe, samples = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 25
syms = []
for line in subprocess.run(['i686-w64-mingw32-nm', '-n', exe], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 3 and p[1] in 'tT' and not p[2].startswith('.'):
        syms.append((int(p[0], 16), p[2].lstrip('_')))
addrs = [a for a, _ in syms]
def name(a):
    i = bisect.bisect_right(addrs, a) - 1
    return syms[i][1] if i >= 0 else '?'
scenes = collections.defaultdict(lambda: (collections.Counter(), collections.Counter(), [0]))
for line in open(samples):
    v = [int(x, 16) for x in line.split()]
    selfc, incl, tot = scenes[v[0]]
    tot[0] += 1
    selfc[name(v[1])] += 1
    seen = set()
    for a in v[1:]:
        if a == 0: break
        n = name(a)
        if n not in seen:
            seen.add(n); incl[n] += 1
for sc in sorted(scenes):
    selfc, incl, tot = scenes[sc]
    print('== scene %d: %d samples' % (sc, tot[0]))
    print('  self:')
    for n, c in selfc.most_common(top):
        print('   %5.1f%%  %s' % (100.0 * c / tot[0], n))
    print('  inclusive:')
    for n, c in incl.most_common(top):
        print('   %5.1f%%  %s' % (100.0 * c / tot[0], n))
