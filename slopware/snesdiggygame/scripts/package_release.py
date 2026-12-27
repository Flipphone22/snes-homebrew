"""Create deterministic player/test archives from verified build evidence."""
import hashlib
import json
import posixpath
import re
from pathlib import Path
from urllib.parse import unquote
import zipfile

from verify_independence import check, ROOT
from audit_credits import audit

STAMP = (2026, 9, 26, 0, 0, 0)
VARIANTS = {'regular': 'SNESDiggyGame', 'ore50x': 'SNESDiggyGame-50xOre'}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify_sources(root, sources):
    require(bool(sources), 'Missing source bindings')
    for name, digest in sources.items():
        require(sha(root / name) == digest, 'Stale source evidence: ' + name)


def verify_variant(root, variant):
    stem = VARIANTS[variant]
    rom = root / 'build' / (stem + '.sfc')
    report = read(rom.with_name(stem + '-build.json'))
    require(report['variant'] == variant, 'Wrong build variant')
    require(sha(rom) == report['rom_sha256'], 'ROM does not match build report')
    require(rom.stat().st_size == report['rom_bytes'] == 262144, 'Unexpected ROM size')
    verify_sources(root, report['sources'])
    for group in ('engine_sources', 'arrangement_sources', 'conversion_sources'):
        verify_sources(root, report['engine_build'][group])
    for name, key in [('engine.spc', 'engine_sha256'), ('payload.bin', 'payload_sha256')]:
        require(sha(root / 'audio/build' / name) == report[key], 'Stale audio payload')
    out = root / 'build' / ('mesen-50xOre' if variant == 'ore50x' else '.')
    smoke = read(out / 'mesen-validation.json')
    require(smoke['status'] == 'passed' and smoke['variant'] == variant and
            smoke['rom_sha256'] == report['rom_sha256'], 'Stale gameplay validation')
    verify_sources(root, smoke['sources'])
    require(sha(out / 'mesen_result.txt') == smoke['result_sha256'], 'Gameplay result changed')
    require(sha(out / 'lighting_dark_ore.png') == smoke['dark_ore_sha256'], 'Gameplay screenshot changed')
    audio_dir = Path((root / 'build' / ('latest-game-audio-' + variant + '.txt')).read_text().strip())
    audio = read(audio_dir / 'provenance.json')
    require(audio['variant'] == variant and audio['rom_sha256'] == report['rom_sha256'] and
            audio['engine_sha256'] == report['engine_sha256'], 'Stale audio validation')
    require(audio['test_sha256'] == sha(root / 'scripts/game_audio.lua'), 'Audio test changed')
    require((audio_dir / 'result.txt').read_text().rstrip().endswith('PASS gameplay audio integration'),
            'Audio validation did not pass')
    return report, {'gameplay_receipt_sha256': sha(out / 'mesen-validation.json'),
                    'audio_provenance_sha256': sha(audio_dir / 'provenance.json'),
                    'audio_result_sha256': sha(audio_dir / 'result.txt')}


def verify_links(entries):
    for name, data in entries.items():
        if not name.endswith('.md'):
            continue
        for link in re.findall(r'\]\(([^)]+)\)', data.decode('utf-8')):
            link = unquote(link.strip('<>').split('#')[0])
            if not link or '://' in link or link.startswith('mailto:'):
                continue
            target = posixpath.normpath(posixpath.join(posixpath.dirname(name), link))
            require(target in entries, f'Broken packaged link: {name} -> {link}')


def plain_credits(markdown):
    """Render this project's credits as UTF-8 text, retaining every link/notice."""
    lines = []
    for line in markdown.splitlines():
        if re.fullmatch(r'\|[\s:|\-]+\|', line):
            continue
        line = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', r'\1 (\2)', line)
        line = line.replace('**', '').replace('`', '')
        if line.startswith('#'):
            line = line.lstrip('#').strip()
            lines.extend((line, '=' * len(line)))
        elif line.startswith('|'):
            lines.append(' - '.join(cell.strip() for cell in line.strip('|').split('|')))
        else:
            lines.append(line)
    return ('\n'.join(lines).rstrip() + '\n').encode('utf-8')


def write_archive(target, entries):
    require('SHA256.json' not in entries, 'Checksum manifest is generated')
    verify_links(entries)
    hashes = {name: hashlib.sha256(data).hexdigest() for name, data in sorted(entries.items())}
    contents = dict(entries, **{'SHA256.json': (json.dumps(hashes, indent=2) + '\n').encode()})
    temporary = target.with_suffix('.zip.tmp')
    try:
        with zipfile.ZipFile(temporary, 'w') as archive:
            for name, data in sorted(contents.items()):
                require(not name.startswith('/') and '..' not in name.split('/'), 'Unsafe archive path')
                require(not name.endswith(('.exe', '.dll', '.p8', '.p8.png', '.spc')), 'Development binary in package')
                info = zipfile.ZipInfo(name, STAMP)
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, data)
        with zipfile.ZipFile(temporary) as archive:
            require(archive.testzip() is None, 'Archive CRC failure')
            for name, digest in hashes.items():
                require(hashlib.sha256(archive.read(name)).hexdigest() == digest, 'Archive hash mismatch')
        temporary.replace(target)
    finally:
        if temporary.exists():
            temporary.unlink()


def main():
    check()
    host = read(ROOT / 'build/host-validation.json')
    require(host['status'] == 'passed', 'Host tests did not pass')
    verify_sources(ROOT, host['sources'])
    verified = {variant: verify_variant(ROOT, variant) for variant in VARIANTS}
    audit()
    files = ['LICENSE', 'CREDITS.md', 'LICENSE_AUDIT.md', 'INDEPENDENCE.md', 'VALIDATION.md',
             'BALANCE.md', 'RELEASE_NOTES.md', 'assets/cc0/manifest.json',
             'research/audio/music-selection.json', 'audio/tests/reference/provenance.json',
             'audio/tools/renderer-vendor.json', 'audio/SFX.md', 'audio/FIDELITY.md',
             'audio/build/sfx-data-report.json']
    files += [p.relative_to(ROOT).as_posix() for p in sorted((ROOT / 'licenses').iterdir()) if p.is_file()]
    common = {name: (ROOT / name).read_bytes() for name in files}
    common['CREDITS.txt'] = plain_credits(common['CREDITS.md'].decode('utf-8'))
    # One maintained credit list; regenerate the text copy on every packaging run.
    (ROOT / 'CREDITS.txt').write_bytes(common['CREDITS.txt'])
    results = []
    for variant, (report, evidence) in verified.items():
        stem = VARIANTS[variant]
        entries = dict(common)
        guide = (ROOT / 'PLAYER.md').read_text(encoding='utf-8')
        if variant == 'ore50x':
            guide = guide.replace('# SNES Diggy Game\n', '# SNES Diggy Game - 50X ORE TEST\n')
            guide = guide.replace('`SNESDiggyGame.sfc`', '`SNESDiggyGame-50xOre.sfc`')
            guide = guide.replace('This is a release candidate',
                '**Testing build: $1,000,000 starting cash and 50x ore sale values.**\n\nThis is a release candidate')
        entries['README.md'] = guide.encode('utf-8')
        entries[stem + '.sfc'] = (ROOT / 'build' / (stem + '.sfc')).read_bytes()
        release = dict(status='release-candidate',variant=variant,rom=stem+'.sfc',
                       rom_sha256=report['rom_sha256'],rom_bytes=report['rom_bytes'],
                       checksum=report['checksum'],space=report['space'],
                       validation=dict(host_receipt_sha256=sha(ROOT/'build/host-validation.json'), **evidence))
        entries['RELEASE.json'] = (json.dumps(release, indent=2) + '\n').encode()
        target = ROOT / 'build' / ('SNESDiggyGame-release.zip' if variant == 'regular' else 'SNESDiggyGame-test.zip')
        write_archive(target, entries)
        results.append(dict(variant=variant,package=str(target),sha256=sha(target),bytes=target.stat().st_size,
                            release=release))
        print('Packaged', target)
    (ROOT / 'build/release-report.json').write_text(json.dumps(dict(status='release-candidate',packages=results),indent=2)+'\n')


if __name__ == '__main__':
    main()
