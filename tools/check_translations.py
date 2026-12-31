"""Checks a translation for Paths of the Elements against the English template.

    python tools/check_translations.py RUSSIAN.json
    python tools/check_translations.py RUSSIAN.txt --json RUSSIAN.json   (also converts the filled template to JSON)

Accepts the mod's JSON format (like GERMAN.json) or the filled TRANSLATION_TEMPLATE.txt (English TAB translation).
Reports missing, empty, unknown and outdated texts and placeholders ({0}, {1} ...) that don't match. Exit code 1 on errors."""
import json, re, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent / 'SKSE' / 'Plugins' / 'Polyglot' / 'Pfade'
PH = re.compile(r'\{\d+\}')


def load_template():
    keys = []
    for line in (HERE / 'TRANSLATION_TEMPLATE.txt').read_text(encoding='utf-8').splitlines():
        if line and not line.startswith('#'):
            keys.append(line.split('\t', 1)[0])
    return keys


def load(path):
    text = Path(path).read_text(encoding='utf-8-sig')
    if path.lower().endswith('.json'):
        return json.loads(text)
    table = {}
    for n, line in enumerate(text.splitlines(), 1):
        if not line or line.startswith('#'):
            continue
        if '\t' not in line:
            print(f'line {n}: no TAB: {line[:60]}')
            continue
        k, v = line.split('\t', 1)
        if v.strip():
            table[k] = v
    return table


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    if len(sys.argv) < 2:
        print(__doc__); return 2
    keys = load_template()
    table = load(sys.argv[1])
    errors = 0
    for k in ('_name', '_by'):
        if not table.get(k):
            print(f'warning: {k} is empty')
    missing = [k for k in keys if k not in ('_name', '_by') and not table.get(k)]
    unknown = [k for k in table if k not in keys]
    for k in keys:
        if k in table and not k.startswith('_') and sorted(PH.findall(k)) != sorted(PH.findall(table[k])):
            print(f'placeholders differ: {k!r} -> {table[k]!r}'); errors += 1
    for k in unknown:
        print(f'not in this version (outdated or typo): {k!r}')
    print(f'{len(keys) - 2 - len(missing)} of {len(keys) - 2} texts translated, {len(missing)} missing (shown in English), {len(unknown)} unknown')
    if '--json' in sys.argv:
        out = sys.argv[sys.argv.index('--json') + 1]
        data = {k: table[k] for k in keys if table.get(k)}
        Path(out).write_text(json.dumps(data, ensure_ascii=False, indent=1), encoding='utf-8')
        print('written', out)
    return 1 if errors else 0


sys.exit(main())
