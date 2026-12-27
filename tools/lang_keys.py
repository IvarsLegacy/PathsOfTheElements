"""Lists every English text Paths of the Elements shows, as keys for a Polyglot translation file.

    python -I tools/lang_keys.py            -> prints the keys, one per line
    python -I tools/lang_keys.py --check F  -> lists keys missing in translation file F (and keys F has that no longer exist)

Sources: view/Pfade/index.html (T/TF/k calls, KIND, ENAME), native/src (messages, Notify), data/tree.json (names, texts,
classes, trainers, places), esp/EspBuilder/Program.cs (spell and effect names, effect descriptions, the dialogue line)."""
import json, re, sys
from pathlib import Path

P = Path(__file__).resolve().parent.parent
keys = []
def add(s):
    if s and s not in keys: keys.append(s)

html = (P / 'view/Pfade/index.html').read_text(encoding='utf-8')
for m in re.finditer(r"\b(?:T|TF)\('((?:[^'\\]|\\.)*)'", html): add(m.group(1))
for m in re.finditer(r"\bk\('((?:[^'\\]|\\.)*)', '((?:[^'\\]|\\.)*)'\)", html): add(m.group(1)); add(m.group(2))
for name in ('KIND', 'ENAME'):
    block = re.search(name + r" = \{([^}]*)\}", html).group(1)
    for m in re.finditer(r":\s*'([^']*)'", block): add(m.group(1))
for m in re.finditer(r"\['#[0-9a-f]+', '([^']*)'\]", html): add(m.group(1))
add(re.search(r"S\.message = '([^\\]*)\\u001f", html).group(1))
for f in sorted((P / 'native/src').glob('*.cpp')):
    src = f.read_text(encoding='utf-8')
    for m in re.finditer(r'Msg\("((?:[^"\\]|\\.)*)"', src): add(m.group(1))
    for m in re.finditer(r'return "((?:[^"\\]|\\.)+)";', src): add(m.group(1))
    for m in re.finditer(r'Lang::T\("((?:[^"\\]|\\.)*)"\)', src): add(m.group(1))
t = json.loads((P / 'data/tree.json').read_text(encoding='utf-8'))
for c in t['classes']: add(c['name']); add(c['desc'])
for tr in t['trainers']: add(tr['name']); add(tr['place'])
for n in t['nodes']: add(n['name']); add(n['desc'])
cs = (P / 'esp/EspBuilder/Program.cs').read_text(encoding='utf-8')
for m in re.finditer(r'Copy\(0x[0-9A-F]+, 0x[0-9A-F]+, "[^"]*", "([^"]*)"', cs): add(m.group(1))
for m in re.finditer(r'Sp\(0x[0-9A-F]+, "[^"]*", "([^"]*)"', cs): add(m.group(1))
for m in re.finditer(r'Description = "([^"]*)"', cs): add(m.group(1))
for m in re.finditer(r'EditorID = "PF_(?:ViewTree|ViewTreeEffect|TrainerTopic)", Name = "([^"]*)"', cs): add(m.group(1))
for m in re.finditer(r'"((?:Nobody)[^"]*)"', ''.join(f.read_text(encoding='utf-8') for f in (P / 'native/src').glob('*.cpp'))): add(m.group(1))
keys = [k for k in keys if k not in ('Unknown node.', 'Unknown.') and not k.startswith('Paths of the Elements - ')]

if len(sys.argv) > 2 and sys.argv[1] == '--check':
    have = json.loads(Path(sys.argv[2]).read_text(encoding='utf-8'))
    miss = [k for k in keys if k not in have]
    extra = [k for k in have if not k.startswith('_') and k not in keys]
    print('missing', len(miss)); [print('  ', k) for k in miss]
    print('no longer used', len(extra)); [print('  ', k) for k in extra]
    sys.exit(1 if miss else 0)
sys.stdout.reconfigure(encoding='utf-8')
for k in keys: print(k)
