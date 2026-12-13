#!/usr/bin/env python3
"""Inventory original Xbox and selected prepared MCC Classic sound metadata.

Run with python3 tools/run_test.py -- python3 -B tools/audit_tu15_sound_coverage.py
--report build/test-results/<run>/inventory.json. Only the report is written.
This checks exact tag paths, loop sound links and resource extents, not event
generation, decoding, admission, timing, mixing or audible TU1.5 parity.

Counts are per map, including resident shared tags in each map where loaded.
Categories are path prefixes. Only English/neutral Classic payload extents
are checked. A changed name need not imply a missing sound in gameplay.
"""
from collections import Counter, defaultdict
from contextlib import closing
import argparse
import hashlib
import json
import os
from pathlib import Path

from inspect_multiplayer import Cache, ROOT
from mcc_content import MccCache

NONE = 0xffffffff
GROUPS = ('snd!', 'lsnd')
RESOURCES = ('shared.map', 'single_player_shared.map')
SELECTION = ROOT / 'gameplay-runtime-selection.json'
DISC = ROOT / 'assets/disc/maps'
MAX_REPORT = 1024 * 1024


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def original_maps(final_dlc):
    # The map pack links mainmenu/shared resources back to the disc. Final DLC
    # is a separate bank, with the revised Tombstone named highplains2.map.
    result = {}
    for directory in (DISC, ROOT / 'assets/map-pack/maps', final_dlc):
        for path in sorted(directory.glob('*.map')):
            if path.name in RESOURCES:
                continue
            name = 'highplains.map' if path.name == 'highplains2.map' else path.name
            prior = result.setdefault(name, path)
            if prior != path and not prior.samefile(path) and digest(prior) != digest(path):
                raise ValueError(f'Conflicting original versions for {name}')
    return result


def directory(local, shared):
    # Cache::initialize_mcc and merge_shared_tag_directory(unloaded_only).
    # Campaign maps with complete directories do not inherit either bank.
    tags = {datum: (local, tag) for datum, tag in local.tags.items()}
    if local.u32(local.index + 12) != NONE and any(t['offset'] is None for t in local.tags.values()):
        slots = {datum & 65535: datum for datum in local.tags}
        for datum, tag in shared.tags.items():
            if tag['offset'] is None:
                continue
            previous = slots.get(datum & 65535)
            if previous is not None:
                existing = local.tags[previous]
                if previous != datum or any(existing[k] != tag[k] for k in ('group', 'name')):
                    raise ValueError(f'{local.path.name}: shared slot collision at {datum:08x}')
                if existing['offset'] is not None:
                    continue
            tags[datum] = shared, tag
    return tags


def class_banks(local, tags):
    # Cache::mcc_sound_class_tag selects the Classic sncl through this map's
    # globals, even if an individual snd! inherited its gestalt from shared.
    bank, globals_tag = tags[local.u32(local.index + 16)]
    if globals_tag['group'] != 'matg':
        raise ValueError('Invalid map globals')
    row, = bank.block(globals_tag['offset'] + 0xc0, 0x2c)
    owner, classes = tags[bank.u32(row + 12)]
    if classes['group'] != 'sncl':
        raise ValueError('Invalid sound classes')
    return ['sounds_en.dat' if owner.u16(at + 8) & 0x80 else 'sounds_neutral.dat'
            for at in owner.block(classes['offset'], 0x78)]


def loop_links(bank, at, tags, mcc):
    """Compare the ordered track slots and detail targets by full sound path."""
    word = bank.u32 if mcc else bank.u
    root = at + (8 if mcc else 0)

    def target(datum):
        if datum == NONE:
            return None
        owner, tag = tags[datum]
        if tag['group'] != 'snd!' or tag['offset'] is None:
            raise ValueError('unresolved_loop_sound')
        if mcc and owner.u16(tag['offset']) & 0x800:
            raise ValueError('remastered_only_loop_sound')
        return tag['name']

    # Cache::load_looping_sound includes alternate transitions and details.
    tracks = tuple(tuple(target(word(row + field)) for field in
                         (0x18, 0x20, 0x28, 0x30, 0x38, 0x44, 0x4c))
                   for row in bank.block(root + 0x1c, 0x58))
    details = tuple(target(word(row + 8)) for row in bank.block(root + 0x24, 0x34))
    return tracks, details


def tables(bank, mcc):
    g, = (t['offset'] for t in bank.tags.values() if t['group'] == 'ugh!' and t['offset'] is not None)
    if mcc:
        language = bank.block(g + 0x60, 8)[0]  # English / neutral
        return bank.block(g + 0x28, 12), bank.block(g + 0x30, 16), bank.block(language, 16)
    return bank.block(g + 0x20, 12), bank.block(g + 0x28, 16), bank.block(g + 0x40, 12)


def sound_shape(bank, at, rows, classes, sizes, counts):
    """Check each selected-format chunk range without reading its payload."""
    ranges, permutations, chunks = rows
    mcc = classes is not None
    word = bank.u32 if mcc else bank.u
    short = bank.u16 if mcc else bank.h
    sound_class = bank.data[at + 2]
    if sound_class >= 54:
        raise ValueError('invalid_class')
    first_range = short(at + 8)
    if first_range < 0:
        raise ValueError('invalid_pitch_range')
    shape = []
    for pitch in range(bank.data[at + 10]):
        row = ranges[first_range + pitch]
        first, number = short(row + 8), short(row + 10)
        if first < 0 or number <= 0:
            raise ValueError('invalid_permutation_count')
        shape.append(number)
        for index in range(first, first + number):
            perm = permutations[index]
            info = bank.block(perm + 8, 8)[0] if mcc else perm + 8
            start, count = short(info + 4), short(info + 6)
            if start < 0 or count <= 0 or start + count > len(chunks):
                raise ValueError('invalid_chunk_interval')
            for i in range(start, start + count):
                offset, flags = word(chunks[i]), word(chunks[i] + 4)
                if mcc:
                    resource = classes[sound_class]
                    length = flags & 0x1fffffff
                else:
                    resource = (bank.path.name, 'mainmenu.map', *RESOURCES)[offset >> 30]
                    offset &= 0x3fffffff
                    length = flags & 0x3fffffff
                if not length or offset + length > sizes[resource]:
                    raise ValueError('empty_or_out_of_bounds_chunk')
                counts['chunks'] += 1
            counts['permutations'] += 1
    if not shape:
        raise ValueError('empty_sound')
    return sound_class, tuple(shape)


def inventory(tags, classes, sizes, counts, issue):
    mcc = classes is not None
    prefix = 'mcc' if mcc else 'xbox'
    result, gestalts = {}, {}
    for owner, tag in tags.values():
        group, name, at = tag['group'], tag['name'], tag['offset']
        if group not in GROUPS:
            continue
        key = group, name
        if at is None:
            issue(prefix + '_nonresident', key)
            continue
        if mcc:
            if owner.path.name == 'shared.map':
                counts['inherited'] += 1
            # lsnd has an eight-byte MCC-only prefix before its flags.
            remastered = owner.u16(at) & 0x800 if group == 'snd!' else owner.u32(at + 8) & 0x200
            if remastered:
                counts['remastered_only_' + group] += 1
                continue
        counts[group] += 1
        if key in result:
            issue(prefix + '_duplicate_path', key)
            continue
        result[key] = None
        try:
            if group == 'lsnd':
                result[key] = loop_links(owner, at, tags, mcc)
            else:
                if owner not in gestalts:
                    gestalts[owner] = tables(owner, mcc)
                result[key] = sound_shape(owner, at, gestalts[owner], classes, sizes, counts)
        except (IndexError, KeyError):
            issue(prefix + '_unresolved_index', key)
        except ValueError as error:
            issue(prefix + '_' + str(error), key)
    return result


def audit(maps, references, selected):
    paths = {p.name: p for p in maps.glob('*.map') if p.name not in RESOURCES}
    results, totals, issues = {}, Counter(), defaultdict(lambda: defaultdict(list))
    categories, details = defaultdict(Counter), []
    unique = defaultdict(set)
    files = [maps / n for n in ('shared.map', 'sounds_en.dat', 'sounds_neutral.dat')]
    files.extend(DISC / n for n in (*RESOURCES, 'mainmenu.map'))
    sizes = {p.name: p.stat().st_size for p in files}
    with closing(MccCache(maps / 'shared.map')) as shared:
        for name in sorted(paths.keys() | references.keys() | selected.keys()):
            row = results[name] = {}
            messages = Counter()

            def issue(reason, key, difference=None):
                issues[reason][key].append(name)
                messages[reason] += 1
                if difference is not None and len(details) < 64:
                    details.append(dict(map=name, reason=reason, path=key[1],
                                        xbox=difference[0], mcc=difference[1]))

            def scan(tags, classes):
                counts = Counter()
                side = 'xbox' if classes is None else 'mcc'
                content = inventory(tags, classes, sizes, counts, issue)
                row[side] = counts
                totals.update({side + '_' + k: v for k, v in counts.items()})
                unique[side].update(content)
                for group, path in content:
                    categories[category(path)][side + '_' + group] += 1
                return content

            if name in paths:
                row['mcc_sha256'] = digest(paths[name])
                if name in selected and selected[name] != row['mcc_sha256']:
                    raise ValueError(f'{name} differs from launcher selection')
                with closing(MccCache(paths[name])) as local:
                    tags = directory(local, shared)
                    prepared = scan(tags, class_banks(local, tags))
            if name in references:
                path = references[name]
                row['xbox_map'] = path.name
                row['xbox_sha256'] = digest(path)
                sizes[path.name] = path.stat().st_size
                cache = Cache(path)
                try:
                    original = scan({d: (cache, t) for d, t in cache.tags.items()}, None)
                finally:
                    cache.data.close()
                    cache.stream.close()
            if name in paths and name in references:
                totals['paired_maps'] += 1
                for key, shape in original.items():
                    group, path = key
                    if key not in prepared:
                        issue('missing_classic_path', key)
                        categories[category(path)]['missing_' + group] += 1
                    elif shape is not None and prepared[key] is not None:
                        if group == 'lsnd':
                            if shape != prepared[key]:
                                issue('different_loop_targets', key, (shape, prepared[key]))
                        else:
                            if shape[0] != prepared[key][0]:
                                issue('different_class', key, (shape[0], prepared[key][0]))
                            if shape[1] != prepared[key][1]:
                                issue('different_permutation_counts', key, (shape[1], prepared[key][1]))
            if messages:
                row['issues'] = messages
            totals.update(messages)
    return dict(scope=__doc__, maps=results, totals=totals, categories=categories,
                difference_examples=details,
                unique_paths={side: Counter(g for g, name in keys) for side, keys in unique.items()},
                resource_sha256={str(p.relative_to(ROOT)): digest(p) for p in files},
                without_xbox_reference=sorted(paths.keys() - references.keys()),
                missing_mcc_maps=sorted((references.keys() | selected.keys()) - paths.keys()),
                issue_paths={reason: dict(unique=len(items), examples=[
                    dict(group=group, path=path, maps=names)
                    for (group, path), names in sorted(items.items())[:64]])
                    for reason, items in issues.items()})


def category(path):
    return path.removeprefix('sound\\').split('\\', 1)[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--final-dlc', type=Path, help='Original revised DLC bank with derelict.map and highplains2.map')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if args.report.suffix != '.json':
        parser.error('Expected a .json report')
    final_dlc = args.final_dlc
    if final_dlc is None:
        source = dict(line.split('\t', 1) for line in (ROOT / 'assets/gameplay-source.tsv').read_text().splitlines() if '\t' in line)
        final_dlc = Path(source['xbe']).parent.parent / 'c/4d53006400000004'
    selection = json.loads(SELECTION.read_text())
    maps = ROOT / selection['cache'] / 'halo2/h2_maps_win64_dx11'
    report = audit(maps, original_maps(final_dlc), selection['maps'])
    report.update(cache=selection['cache'], selection_sha256=digest(SELECTION),
                  reader_sha256={name: digest(ROOT / 'tools' / name)
                                 for name in ('inspect_multiplayer.py', 'mcc_content.py')},
                  tool_sha256=digest(Path(__file__)), scratch=os.environ['HALO2_TEST_SCRATCH'],
                  runtime_playback_verified=False, large_artifacts_retained=[])
    data = json.dumps(report, sort_keys=True, separators=(',', ':')) + '\n'
    if len(data) > MAX_REPORT:
        raise ValueError('Report exceeds 1 MiB')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    with args.report.open('x') as output:
        output.write(data)
    print(json.dumps({k: report[k] for k in ('totals', 'without_xbox_reference', 'missing_mcc_maps', 'unique_paths', 'scratch')}))


if __name__ == '__main__':
    main()
