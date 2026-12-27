#!/usr/bin/env python3
"""Makes the card folder of the engine test: libraries with only the files that given runs opened.

    tools/cardfolder.py [--silent] <out folder> run/h1/files.txt run/h8/files.txt ...

files.txt comes from a run of build-host/d3host with D3_FILES in d3run.txt: bytes read, length, library, name.
At its start the engine reads the head of every texture and sound of the game, and later the whole of those
that it uses; so a file is cut after the last byte that any of the runs read. The script modules (.so) are
left out: they are in d3.plg. --silent
makes the samples of all .wav files zero: the engine does the same work on them, and they pack to nothing.
The result holds files of the owner's game: never commit it."""
import collections, os, struct, sys

silent = '--silent' in sys.argv
if silent:
    sys.argv.remove('--silent')
out = sys.argv[1]


def silence(d):
    """A PCM RIFF file with a data chunk of zeros."""
    if d[:4] != b'RIFF':
        return d
    at, pcm = 12, False
    while at + 8 <= len(d):
        tag, size = struct.unpack('<4sI', d[at:at + 8])
        if tag == b'fmt ':
            pcm = d[at + 8:at + 10] == b'\x01\0'
        if tag == b'data' and pcm:
            end = min(at + 8 + size, len(d))
            return d[:at + 8] + bytes(end - at - 8) + d[end:]
        at += 8 + size + (size & 1)
    return d


want = collections.defaultdict(dict)
for lst in sys.argv[2:]:
    for l in open(lst):
        read, length, lib, name = l.rstrip('\n').split(' ', 3)
        name = name.lower()
        if name.endswith('.osf'):
            read = length  # a stream has its header at the end of the file
        if not name.endswith('.so'):
            want[lib][name] = max(want[lib].get(name, 0), min(int(read), int(length)))
total = 0
for lib, names in sorted(want.items()):
    rel = 'missions/' + os.path.basename(lib) if '/missions/' in lib else os.path.basename(lib)
    with open(lib, 'rb') as f:
        head = f.read(68)
        assert head[:4] == b'HOG2'
        n, off = struct.unpack('<II', head[4:12])
        entries = []
        for _ in range(n):
            e = f.read(48)
            length = struct.unpack('<I', e[40:44])[0]
            entries.append((e, off, length))
            off += length
        keep = []
        for e, at, length in entries:
            name = e[:36].split(b'\0')[0].decode('latin1').lower()
            if name in names:
                cut = min(names[name], length)
                keep.append((e[:40] + struct.pack('<I', cut) + e[44:], at, cut))
        path = os.path.join(out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as o:
            o.write(head[:4] + struct.pack('<II', len(keep), 68 + 48 * len(keep)) + head[12:])
            for e, _, _ in keep:
                o.write(e)
            for e, at, cut in keep:
                f.seek(at)
                d = f.read(cut)
                if silent and b'.wav' in e[:36].lower():
                    d = silence(d)
                o.write(d)
        size = os.path.getsize(path)
        total += size
        print(f'{size/1e6:8.2f} MB  {rel}: {len(keep)} of {n} files')
print(f'{total/1e6:8.2f} MB in all; at 70 kB/s {total/70e3/60:.0f} minutes')
