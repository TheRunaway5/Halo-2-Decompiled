#!/usr/bin/env python3
"""Read-only comparison of Xbox sound references with a retail MCC installation.

Use through tools/run_test.py. Supply a context JSON with 'contexts' rows
containing map, group, path, xbox_datum and optional mcc_slots. Verify each
Xbox tag and compare all encoded permutations. Report actual Classic and
Remastered owners separately. Correlation is evidence of related audio only.
"""
from collections import defaultdict
from contextlib import closing
import argparse
import ctypes as ct
import ctypes.util
from functools import lru_cache
import hashlib
import json
import mmap
import os
from pathlib import Path
import struct

import numpy as np
from scipy.signal import correlate, resample_poly

from audit_tu15_sound_coverage import (
    DISC, MAX_REPORT, RESOURCES, ROOT, SELECTION, class_banks, digest, directory,
    loop_links, original_maps, tables,
)
from h2ek_loading_ambience import decode_mono_adpcm
from inspect_multiplayer import Cache
import mcc_content


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, pos, length):
    if not 0 < length <= 128 * 1024 * 1024:
        raise ValueError('Invalid audio extent')
    with path.open('rb') as stream:
        stream.seek(pos)
        data = stream.read(length)
    if len(data) != length:
        raise ValueError(f'Truncated audio in {path}')
    return data


def permutations(cache, rows, at, mcc):
    # Match Cache::load_sound and load_mcc_sound. All references in this
    # investigation have one pitch. Reject unexpected geometry explicitly.
    ranges, perms, chunks = rows
    short = cache.u16 if mcc else cache.h
    if cache.data[at+10] != 1 or short(at+8) < 0:
        raise ValueError('Expected one pitch')
    pitch = ranges[short(at+8)]
    start, count = short(pitch+8), short(pitch+10)
    if start < 0 or not 0 < count <= 256 or start + count > len(perms):
        raise ValueError('Invalid permutation range')
    for perm in perms[start:start+count]:
        entry = cache.block(perm+8, 8)[0] if mcc else perm+8
        first, size = short(entry+4), short(entry+6)
        if first < 0 or not 0 < size or first + size > len(chunks):
            raise ValueError('Invalid chunk range')
        yield entry, chunks[first:first+size]


def xbox_payload(cache, rows, at):
    if cache.data[at+3:at+6] not in (b'\1\0\1', b'\1\1\1'):
        raise ValueError('Expected mono/stereo 44100 Hz Xbox ADPCM')
    paths = [cache.path, DISC/'mainmenu.map', *(DISC/n for n in RESOURCES)]
    result = []
    for entry, chunks in permutations(cache, rows, at, False):
        parts = []
        for chunk in chunks:
            pointer = cache.u(chunk)
            parts.append(read(paths[pointer >> 30], pointer & 0x3fffffff,
                              cache.u(chunk+4) & 0x3fffffff))
        data = b''.join(parts)
        if len(data) != cache.u(entry):
            raise ValueError('Unexpected serialized ADPCM length')
        result.append(data)
    return result


def references(contexts, originals):
    groups = defaultdict(list)
    for row in contexts:
        groups[row['map']].append(row)
    report, payloads, candidates, pins = {}, {}, defaultdict(set), {}
    for name, entries in sorted(groups.items()):
        cache = Cache(originals[name])
        try:
            pins[name] = sha(cache.data)
            rows = tables(cache, False)
            tags = {d: (cache, tag) for d, tag in cache.tags.items()}
            # Shared serialized bytes are stronger evidence than similar names.
            by_start = defaultdict(list)
            for tag in cache.tags.values():
                at = tag['offset']
                if at is not None and tag['group'] == 'snd!' and cache.data[at+10] == 1:
                    _, chunks = next(permutations(cache, rows, at, False))
                    by_start[cache.u(chunks[0])].append(tag)
            for item in entries:
                path, group = item['path'], item['group']
                tag = cache.tags[int(item['xbox_datum'], 16)]
                at = tag['offset']
                if (tag['name'], tag['group']) != (path, group) or at is None:
                    raise ValueError(f'Xbox datum mismatch for {name} {path}')
                record = report.setdefault(path, dict(group=group, maps=[], aliases={}))
                record['maps'].append(name)
                candidates[path].add(path)
                for slot in (item.get('mcc_slots') or {}).values():
                    if slot and slot['group'] == group:
                        candidates[path].add(slot['name'])
                if group == 'lsnd':
                    record['links'] = loop_links(cache, at, tags, False)
                    continue
                data = xbox_payload(cache, rows, at)
                if payloads.setdefault(path, data) != data:
                    raise ValueError(f'Map-dependent Xbox audio at {name} {path}')
                record.update(channels=cache.data[at+4]+1, sha256=[sha(p) for p in data])
                _, first = next(permutations(cache, rows, at, False))
                for other in by_start[cache.u(first[0])]:
                    if (other != tag and
                            cache.data[other['offset']+3:other['offset']+6] == cache.data[at+3:at+6] and
                            xbox_payload(cache, rows, other['offset']) == data):
                        record['aliases'].setdefault(other['name'], []).append(name)
                        candidates[path].add(other['name'])
        finally:
            cache.data.close()
            cache.stream.close()
    return report, payloads, candidates, pins


def scan_banks(maps, selected, payloads):
    # Search even bytes that have no tag. Exact contiguous payloads only.
    targets = {sha(p): p for values in payloads.values() for p in values}
    banks = {}
    for path in sorted(maps.glob('sounds_*.dat')):
        matches = {}
        with path.open('rb') as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as bank:
            bank_hash = sha(bank)
            for key, target in targets.items():
                # Check every anchor hit until an entire permutation matches.
                mid = len(target)//2
                anchor = target[mid:mid+256]
                start = mid
                while (at := bank.find(anchor, start)) >= 0:
                    if bank[at-mid:at-mid+len(target)] == target:
                        matches[key] = at-mid
                        break
                    start = at+1
        banks[path.name] = dict(bytes=path.stat().st_size, sha256=bank_hash, first_offsets=matches,
                                same_as_selected=digest(selected/path.name) == bank_hash)
    return banks


@lru_cache(maxsize=1)
def opus_library():
    lib = ct.CDLL(ctypes.util.find_library('opus'))
    lib.opus_decoder_create.restype = ct.c_void_p
    lib.opus_decoder_destroy.restype = None
    return lib


def opus_pcm(chunks, channels, samples):
    # src/audio/mcc_audio.cpp. Each packet has a signed little-endian length.
    # Trim allocation padding separately per chunk and honor reset_after.
    lib = opus_library()
    error = ct.c_int()
    dec = ct.c_void_p(lib.opus_decoder_create(48000, channels, ct.byref(error)))
    if not dec.value or error.value:
        raise ValueError('Cannot initialize Opus')
    out = bytearray()
    try:
        pcm = (ct.c_int16 * (240*channels))()
        for block, size, reset in chunks:
            pos, decoded = 0, bytearray()
            while pos < len(block):
                length, = struct.unpack_from('<h', block, pos)
                pos += 2
                end = pos + abs(length)
                if not length or end > len(block) or (length < 0 and end != len(block)):
                    raise ValueError('Invalid packet length')
                frames = lib.opus_decode(dec, block[pos:end], abs(length), pcm, 240, 0)
                if frames <= 0:
                    raise ValueError('Opus decode error')
                decoded.extend(bytes(pcm)[:frames*channels*2])
                pos = end
            unit = channels*480
            if not size or len(decoded) != ((size+unit-1)//unit)*unit:
                raise ValueError('Opus chunk PCM mismatch')
            out.extend(decoded[:size])
            if reset and lib.opus_decoder_ctl(dec, 4028) != 0:  # OPUS_RESET_STATE
                raise ValueError('Cannot reset Opus')
    finally:
        lib.opus_decoder_destroy(dec)
    if not 0 < samples <= len(out):
        raise ValueError('Opus permutation PCM mismatch')
    return np.frombuffer(out[:samples], dtype=np.int16).reshape(-1, channels).astype(float)


def adpcm_pcm(data, channels):
    # Demultiplex Xbox ADPCM in 4-byte groups for the existing mono decoder.
    parts = np.frombuffer(data, dtype=np.uint8).reshape(-1, 9, channels, 4)
    mono = [decode_mono_adpcm(parts[:, :, ch, :].tobytes()) for ch in range(channels)]
    return np.column_stack([np.frombuffer(p, '<i2') for p in mono]).astype(float)


def correlation(a, b):
    # Compare full signals, normalized by full energy. No short winning excerpt.
    # Both inputs are at 48 kHz. Report each channel's peak positive correlation.
    values = []
    for x, y in zip(a.T, b.T):
        x, y = x - x.mean(), y - y.mean()
        denom = np.sqrt((x*x).sum() * (y*y).sum())
        if not denom:
            raise ValueError('Silent comparison input')
        scores = correlate(y, x, method='fft') / denom
        peak = int(scores.argmax())
        values.append([round(float(scores[peak]), 5), peak - len(x) + 1])
    return values

def mcc_payload(cache, rows, codecs, at, bank):
    codec = codecs[cache.data[at+3]]
    rate, layout, compression = cache.data[codec:codec+3]
    if layout > 1 or (rate, compression) not in ((1, 1), (3, 5)):
        raise ValueError('Unexpected MCC codec')
    payloads, locations = [], []
    for entry, chunks in permutations(cache, rows, at, True):
        parts, coords = [], []
        for chunk in chunks:
            offset, flags, size = (cache.u32(chunk+n) for n in (0, 4, 8))
            length = flags & 0x1fffffff
            parts.append((read(bank, offset, length), size, bool(flags & 0x20000000)))
            coords.append([offset, length])
        locations.append(coords)
        payloads.append((parts, cache.u32(entry)))
    return dict(channels=layout+1, codec=compression, bank=bank.name, locations=locations,
                sha256=[sha(b''.join(p[0] for p in parts)) for parts, _ in payloads]), payloads


def examine(maps, targets, payloads, candidates):
    # Scan physical owners once and separately resolve accessibility using
    # each map's normal directory. A retail shared bank is not a global pool.
    wanted = defaultdict(set)
    for target, names in candidates.items():
        for name in names:
            wanted[name].add(target)
    results, pins, directories, counts = defaultdict(dict), {}, {}, defaultdict(int)
    cache_pcm = {}
    # When a multi-permutation recording has no same-slot or Xbox alias,
    # also search all Classic names by the ordered duration of every variant.
    shapes = {target: [len(p)/36*64/44100/targets[target]['channels'] for p in audio]
              for target, audio in payloads.items() if len(audio) > 1 and len(candidates[target]) == 1}
    with closing(mcc_content.MccCache(maps/'shared.map')) as shared:
        for path in sorted(maps.glob('*.map')):
            pins[path.name] = digest(path)
            with closing(mcc_content.MccCache(path)) as local:
                tags = directory(local, shared)
                classes = class_banks(local, tags)
                names = {}
                rows = tables(local, True) if any(t['group'] == 'ugh!' and t['offset'] is not None
                                                 for t in local.tags.values()) else None
                if rows:
                    g, = (t['offset'] for t in local.tags.values()
                          if t['group'] == 'ugh!' and t['offset'] is not None)
                    codecs = local.block(g, 3)
                for datum, (cache, tag) in tags.items():
                    at, name, group = tag['offset'], tag['name'], tag['group']
                    if at is None or group not in ('lsnd', 'snd!'):
                        continue
                    remaster = bool(cache.u16(at) & 0x800 if group == 'snd!' else cache.u32(at+8) & 0x200)
                    if cache is local:
                        counts[('remaster_' if remaster else 'classic_') + group] += 1
                        if rows and not remaster and group == 'snd!' and cache.data[at+10] == 1:
                            pitch = rows[0][cache.u16(at+8)]
                            codec = codecs[cache.data[at+3]]
                            rate, layout, compression = cache.data[codec:codec+3]
                            for target, shape in shapes.items():
                                if (cache.u16(pitch+10) != len(shape) or
                                        layout+1 != targets[target]['channels'] or
                                        (rate, compression) not in ((1, 1), (3, 5))):
                                    continue
                                bps = 2 * (1+layout) * (44100 if rate == 1 else 48000)
                                if all(abs(cache.u32(entry)/bps-seconds) <= 0.05
                                       for seconds, (entry, _) in zip(shape, permutations(cache, rows, at, True))):
                                    wanted[name].add(target)
                                    candidates[target].add(name)
                    if name not in wanted:
                        continue
                    if not remaster:
                        names[name] = cache.path.name
                    if cache is not local:
                        continue
                    if group == 'snd!':
                        if remaster:
                            # These comparisons target nonlinguistic sounds.
                            owner, matg = tags[local.u32(local.index+16)]
                            globals_row, = owner.block(matg['offset']+0xc0, 0x2c)
                            cb, ct = tags[owner.u32(globals_row+4)]
                            cls = cb.block(ct['offset'], 0x78)[local.data[at+2]]
                            bank = 'sounds_en.dat' if cb.u16(cls+8) & 0x80 else 'sounds_remastered.dat'
                        else:
                            bank = classes[local.data[at+2]]
                        record, encoded = mcc_payload(local, rows, codecs, at, maps/bank)
                    else:
                        record = dict(links=loop_links(local, at, tags, True))
                    record.update(group=group, remaster=remaster, name=name)
                    for target in wanted[name]:
                        if group != targets[target]['group']:
                            continue
                        key = json.dumps(record, sort_keys=True)
                        if key not in results[target]:
                            value = results[target][key] = dict(**record, owners={})
                            if group == 'snd!':
                                source = targets[target]
                                value['identical_permutations'] = [x == y for x, y in
                                    zip(source['sha256'], record['sha256'])]
                                if (len(encoded) == len(payloads[target]) and record['codec'] == 5
                                        and record['channels'] == source['channels']):
                                    if target not in cache_pcm:
                                        cache_pcm[target] = [resample_poly(adpcm_pcm(p, source['channels']),
                                                                           160, 147, axis=0)
                                                             for p in payloads[target]]
                                    value['peak_r_and_lag_samples'] = [
                                        correlation(x, opus_pcm(parts, record['channels'], size))
                                        for x, (parts, size) in zip(cache_pcm[target], encoded)]
                        results[target][key]['owners'][path.name] = f'{datum:08x}'
                directories[path.name] = names
    for path, record in targets.items():
        record['candidates'] = list(results[path].values())
        record['available_classic'] = {
            name: {candidate: directories[name][candidate] for candidate in sorted(candidates[path])
                   if candidate in directories[name]} for name in record['maps']}
    return pins, counts


def selected_candidates(maps, targets, candidates):
    wanted = {name for names in candidates.values() for name in names}
    pins = {'shared.map': digest(maps/'shared.map')}
    with closing(mcc_content.MccCache(maps/'shared.map')) as shared:
        for name in sorted({n for record in targets.values() for n in record['maps']}):
            pins[name] = digest(maps/name)
            with closing(mcc_content.MccCache(maps/name)) as local:
                active = {}
                for cache, tag in directory(local, shared).values():
                    at, group = tag['offset'], tag['group']
                    if at is None or tag['name'] not in wanted or group not in ('snd!', 'lsnd'):
                        continue
                    if not (cache.u16(at) & 0x800 if group == 'snd!' else cache.u32(at+8) & 0x200):
                        active[tag['name']] = cache.path.name
                for path, record in targets.items():
                    if name in record['maps']:
                        record.setdefault('selected_classic_names', {})[name] = {
                            n: active[n] for n in candidates[path] if n in active}
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mcc-root', type=Path)
    parser.add_argument('--contexts', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.report.suffix != '.json':
        parser.error('Use tools/run_test.py with a new .json report')
    retail = mcc_content.directory(args.mcc_root) if args.mcc_root else mcc_content.discover()
    maps = retail/'h2_maps_win64_dx11'
    selected = ROOT/json.loads(SELECTION.read_text())['cache']/'halo2/h2_maps_win64_dx11'
    source = dict(line.split('\t', 1) for line in (ROOT/'assets/gameplay-source.tsv').read_text().splitlines()
                  if '\t' in line)
    originals = original_maps(Path(source['xbe']).parent.parent/'c/4d53006400000004')
    contexts = json.loads(args.contexts.read_text())['contexts']
    report = dict(scope=__doc__, scratch=os.environ['HALO2_TEST_SCRATCH'],
                  install=str(retail), build=(retail.parent/'build_tag.txt').read_text().splitlines()[0].strip(),
                  selected=str(selected), contexts_sha256=digest(args.contexts),
                  script_sha256=digest(Path(__file__)), contexts=len(contexts),
                  playback_verified=False, large_artifacts_retained=[])
    print(report['scratch'], report['install'], flush=True)
    targets, payloads, candidates, pins = references(contexts, originals)
    report.update(targets=targets, xbox_map_sha256=pins,
                  xbox_shared_sha256={n: digest(DISC/n) for n in RESOURCES})
    print('Verified Xbox references', len(targets), flush=True)
    report['retail_map_sha256'], report['counts'] = examine(maps, targets, payloads, candidates)
    print('Verified retail map candidates', len(report['retail_map_sha256']), flush=True)
    report['selected_map_sha256'] = selected_candidates(selected, targets, candidates)
    for target, item in targets.items():
        print(target, sum(bool(v) for v in item['selected_classic_names'].values()), len(item['maps']),
              [(c['name'].split('\\')[-1], sum(c.get('identical_permutations', [])),
                min((r for variant in c.get('peak_r_and_lag_samples', []) for r, _ in variant),
                    default=None)) for c in item['candidates']], flush=True)
    report['banks'] = scan_banks(maps, selected, payloads)
    manifests = sorted((retail/'preload/paks').glob('*.csv'))
    report['pak_manifests'] = {p.name: digest(p) for p in manifests}
    report['pak_path_hits'] = {p.name: [name for name in targets if name.encode() in data]
                               for p in manifests if (data := p.read_bytes().lower().replace(b'/', b'\\'))}
    text = json.dumps(report, sort_keys=True, separators=(',', ':'))+'\n'
    if len(text) > MAX_REPORT:
        raise ValueError('Report exceeds 1 MiB')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    with args.report.open('x') as output:
        output.write(text)
    print('Retained', len(text), 'bytes in', args.report)


if __name__ == '__main__':
    main()

