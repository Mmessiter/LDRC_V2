#!/usr/bin/env python3
"""NOTHING PRIVATE GOES TO THE WEBSITE OR A STORE (the rule of 29 Sep 2026; for the receiver and the apps since 26 Dec 2026).

    private_scan.py <file or folder> ...

Every file, and everything inside a .gz, .apk, .ipa or .zip, is searched for every text of the transmitter screen
project's include/secrets.h (this Mac's bench only, never in the repository). The list is made by the transmitter's own
release tool (TXV2/dev/release_v1b.py, private_values). A VALUE IS NEVER PRINTED: a file is refused by the name of what
it holds. No secrets.h on this computer = nothing to look for; it says so and passes (another builder has none).

    private_scan.py --secrets <file> ...     another secrets.h (the test's make-believe one)
"""
import gzip, io, os, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'TXV2', 'dev'))
sys.dont_write_bytecode = True


def search(name, b, private, found, count, depth=0):
    count[0] += 1
    for k, v in private.items():
        if v in b: found.append('%s holds %s' % (name, k))
    if depth > 3: return
    if b[:2] == b'\x1f\x8b':
        try: search(name + ' (unpacked)', gzip.decompress(b), private, found, count, depth + 1)
        except Exception: pass                                   # not a .gz after all: it has been searched as it is
    elif b[:4] == b'PK\x03\x04':
        with zipfile.ZipFile(io.BytesIO(b)) as z:
            for i in z.infolist():
                if not i.is_dir(): search(name + ' / ' + i.filename, z.read(i), private, found, count, depth + 1)


def main(argv):
    path = None
    if argv[:1] == ['--secrets']: path, argv = argv[1], argv[2:]
    if not argv: sys.exit(__doc__)
    from release_v1b import private_values
    private = private_values(path)
    if not private: print('ALL PASS (no include/secrets.h on this computer: nothing private to look for)'); return 0
    files = []
    for a in argv:
        if not os.path.exists(a): sys.exit('NOT SEARCHED: %s is not there' % a)       # a gate that looked at nothing is no gate
        if os.path.isdir(a): files += [os.path.join(d, f) for d, _, fs in os.walk(a) for f in sorted(fs)]
        else: files.append(a)
    found, count = [], [0]
    for f in files: search(os.path.basename(f), open(f, 'rb').read(), private, found, count)
    if found: print('REFUSED, it must not be published:\n  ' + '\n  '.join(found[:20])); return 1
    print('ALL PASS (%d files searched for %d private texts: none)' % (count[0], len(private)))
    return 0


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
