"""Links every compiled game unit and reports what the PC build is still missing.

Run from the repository root in a shell with the VS x86 tools on PATH (pc/build.ps1 -Link does
this). It links build/pc/lib/shadow_game.lib whole, with the port's modules (port_*.lib) and the C runtime, so the
undefined symbols are everything the game's own code needs that nothing provides yet. Each one
is traced to the GameCube unit that defines it (config/GUPE8P/symbols.txt and splits.txt), which
says what kind of work it is:

  SDK          a Dolphin SDK function or variable: pc/src/platform and the other modules provide it (stage 3)
  runtime      the Metrowerks C/C++ runtime and MSL: host CRT equivalents or small shims
  debugger     TRK/debug-monitor code: not needed on PC
  game         defined by a game, CRI or RenderWare unit that does compile: the declaration and
               the definition disagree on PC (C++ name mangling covers types MWCC leaves out)
  unknown      not a GameCube symbol (PC-only names)

Writes pc/LINK.md and build/pc/link.json.
"""
import json, os, re, subprocess, sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build' / 'pc'

# ---- GameCube symbol -> unit ------------------------------------------------------------------

def gc_units():
    ranges = []  # (section, start, end, unit)
    unit = None
    for line in (ROOT / 'config/GUPE8P/splits.txt').read_text().splitlines():
        if line and not line[0].isspace() and line.endswith(':') and line != 'Sections:':
            unit = line[:-1]
        elif unit and line.strip().startswith('.') or (unit and re.match(r'\s+(extab|extabindex)\b', line)):
            m = re.match(r'\s+(\S+)\s+start:0x([0-9A-Fa-f]+)\s+end:0x([0-9A-Fa-f]+)', line)
            if m:
                ranges.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16), unit))
    by_section = defaultdict(list)
    for sec, a, b, u in ranges:
        by_section[sec].append((a, b, u))
    for v in by_section.values():
        v.sort()
    return by_section


def gc_symbols(by_section):
    import bisect
    starts = {s: [r[0] for r in v] for s, v in by_section.items()}
    out = {}
    for line in (ROOT / 'config/GUPE8P/symbols.txt').read_text().splitlines():
        m = re.match(r'(\S+) = (\S+):0x([0-9A-Fa-f]+);(.*)$', line)
        if not m:
            continue
        name, sec, addr = m.group(1), m.group(2), int(m.group(3), 16)
        unit = None
        if sec in by_section:
            i = bisect.bisect_right(starts[sec], addr) - 1
            if i >= 0:
                a, b, u = by_section[sec][i]
                if a <= addr < b:
                    unit = u
        kind = 'function' if 'type:function' in m.group(4) else 'data'
        out.setdefault(name, (unit, kind))
    return out

# ---- MWCC names -> qualified names ------------------------------------------------------------

def mw_qualified(sym):
    """`Update__Q33Chao3CSD6CSceneFf` -> `Chao::CSD::CScene::Update` (enough to match names)."""
    m = re.match(r'^(.+?)__((?:Q\d|\d).*)$', sym)
    if not m or m.group(1) == '':
        # __ct__7Vector3Ffff style: name starts with __
        m = re.match(r'^(__\w+?)__((?:Q\d|\d).*)$', sym)
        if not m:
            return None
    func, rest = m.group(1), m.group(2)
    quals = []
    i = 0
    def read_name(i):
        j = i
        while j < len(rest) and rest[j].isdigit():
            j += 1
        if j == i:
            return None, i
        n = int(rest[i:j])
        return rest[j:j + n], j + n
    if rest.startswith('Q'):
        count = int(rest[1]); i = 2
        for _ in range(count):
            nm, i = read_name(i)
            if nm is None:
                return None
            quals.append(nm)
    else:
        nm, i = read_name(0)
        if nm is None:
            return None
        quals.append(nm)
    cls = quals[-1].split('<')[0] if quals else ''
    if func == '__ct':
        func = cls
    elif func == '__dt':
        func = '~' + cls
    return norm('::'.join(quals + [func]))


def untemplated(q):
    out, depth = [], 0
    for c in q:
        if c == '<': depth += 1
        elif c == '>': depth -= 1
        elif depth == 0: out.append(c)
    return ''.join(out)


def norm(q):
    q = re.sub(r'\b(class|struct|union|enum)\s+', '', q)
    q = re.sub(r'\s+', '', q)
    q = q.replace('const*', '*').replace('const&', '&')
    return q

# ---- MS names -> qualified names --------------------------------------------------------------

def demangle_all(names):
    if not names:
        return {}
    # As arguments: read from stdin, llvm-cxxfilt splits MS names at '?' and '@'.
    out = {}
    for i in range(0, len(names), 150):
        chunk = names[i:i + 150]
        p = subprocess.run(['llvm-cxxfilt'] + chunk, capture_output=True, text=True)
        out.update(zip(chunk, p.stdout.splitlines()))
    return out


def ms_key(dem):
    """The qualified name of a demangled MS symbol (function or variable)."""
    s = dem
    # functions: the name before the parameter list's '(' at angle depth 0
    depth = 0
    cut = None
    for i, c in enumerate(s):
        if c == '<': depth += 1
        elif c == '>': depth -= 1
        elif c == '(' and depth == 0:
            if s.startswith('operator', i - 8) or s[i - 1:i] == ' ' and s[:i].rstrip().endswith('operator'):
                continue
            cut = i
            break
    head = s[:cut] if cut is not None else s
    # last token at depth 0
    depth = 0
    start = 0
    for i, c in enumerate(head):
        if c == '<': depth += 1
        elif c == '>': depth -= 1
        elif c == ' ' and depth == 0:
            start = i + 1
    return norm(head[start:])

# ---- link -------------------------------------------------------------------------------------

def link():
    libs = ['libcmt.lib', 'libucrt.lib', 'libvcruntime.lib', 'kernel32.lib', 'user32.lib']
    cmd = ['lld-link', '/nologo', '/machine:x86', '/subsystem:console', '/errorlimit:0', '/force:multiple',
           '/out:' + str(BUILD / 'link_probe.exe'),
           '/wholearchive:' + str(BUILD / 'lib' / 'shadow_game.lib')] + \
          [str(p) for p in sorted((BUILD / 'lib').glob('port_*.lib'))] + libs
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    return p.stdout + p.stderr


def parse(out):
    undefined = {}
    duplicates = {}
    cur = None
    for line in out.splitlines():
        m = re.match(r'.*error: undefined symbol: (.+)$', line)
        if m:
            cur = undefined.setdefault(m.group(1).strip(), {'refs': 0, 'from': []}); continue
        m = re.match(r'.*(?:error|warning): duplicate symbol: (.+?)(?: in .*)?$', line)
        if m:
            cur = duplicates.setdefault(m.group(1).strip(), {'refs': 0, 'from': []}); continue
        m = re.match(r'>>> referenced (\d+) more times', line)
        if m and cur is not None:
            cur['refs'] += int(m.group(1)); continue
        m = re.match(r'>>> (?:referenced by|defined at) (.+)$', line)
        if m and cur is not None:
            cur['refs'] += 1
            src = m.group(1)
            u = re.search(r'src[\\/](.+?)\.obj', src)
            cur['from'].append(u.group(1).replace('\\', '/') if u else src[-80:])
    return undefined, duplicates

# ---- classify ---------------------------------------------------------------------------------

SDK_LIB = re.compile(r'^dolphin/(\w+)/')


def category(unit):
    if unit is None:
        return 'unknown'
    if unit.startswith('dolphin/'):
        return 'SDK'
    if re.match(r'(PowerPC_EABI_Support|Runtime|MSL)', unit):
        return 'runtime'
    if re.match(r'(TRK|OdemuExi|amcstubs|odenotstub|debugger)', unit, re.I):
        return 'debugger'
    if unit.startswith(('Game/', 'CRI/', 'RenderWare/')):
        return 'game'
    return 'other:' + unit.split('/')[0]


def main():
    out = link()
    (BUILD / 'link_probe.log').write_text(out, encoding='utf-8')
    undefined, duplicates = parse(out)
    by_section = gc_units()
    gsyms = gc_symbols(by_section)
    mw_index = {}
    for name, (unit, kind) in gsyms.items():
        q = mw_qualified(name)
        if q:
            mw_index.setdefault(untemplated(q), (name, unit, kind))
    # lld-link prints names demangled . A C++ name
    # has a space or a parameter list; a C name keeps its leading underscore.
    rows = []
    for sym, info in undefined.items():
        if ' ' in sym or '(' in sym:
            d = sym
            key = ms_key(d).lstrip('*&')
            hit = mw_index.get(untemplated(key))
            if hit is None and '::' not in key:
                hit = (key,) + gsyms[key] if key in gsyms else None
            gc_name, unit = (hit[0], hit[1]) if hit else (None, None)
            shown = d
        else:
            base = sym[1:] if sym.startswith('_') else sym  # the x86 C prefix
            base = re.sub(r'@\d+$', '', base)
            unit = gsyms.get(base, (None, None))[0]
            gc_name = base if base in gsyms else None
            shown = base
        rows.append({'symbol': sym, 'name': shown, 'gc_name': gc_name, 'unit': unit,
                     'category': category(unit), 'refs': info['refs'],
                     'from': sorted(set(info['from']))[:5]})
    rows.sort(key=lambda r: (r['category'], r['unit'] or '', r['name']))
    json.dump({'undefined': rows, 'duplicates': duplicates}, open(BUILD / 'link.json', 'w'), indent=1)

    cats = Counter(r['category'] for r in rows)
    sdk_libs = Counter((SDK_LIB.match(r['unit']).group(1) if r['unit'] and SDK_LIB.match(r['unit']) else '?')
                       for r in rows if r['category'] == 'SDK')
    lines = ['# PC link report', '',
             'Generated by `pc/tools/link_report.py` (`pc\\build.ps1 -Link`): every compiled unit linked',
             'whole, with the port\'s modules (`port_*`) and the C runtime. Each undefined symbol is traced to the GameCube',
             'unit that defines it.', '',
             f'**{len(rows)} undefined symbols, {len(duplicates)} duplicate definitions.**', '',
             '| Kind | Symbols | What it means |', '|---|---:|---|']
    meaning = {'SDK': 'Dolphin SDK: the port\'s modules (`pc/src`) provide it (stage 3)',
               'runtime': 'MWCC runtime / MSL: host CRT or a shim',
               'debugger': 'debug monitor: not needed on PC',
               'game': 'defined by a game unit that compiles: the PC declaration and definition disagree',
               'unknown': 'not a GameCube symbol'}
    for c, n in cats.most_common():
        lines.append(f'| {c} | {n} | {meaning.get(c, "")} |')
    lines += ['', '## SDK symbols by library', '', '| Library | Symbols |', '|---|---:|']
    for lib, n in sdk_libs.most_common():
        lines.append(f'| {lib} | {n} |')
    for c in ['SDK', 'runtime', 'game', 'unknown', 'debugger']:
        sel = [r for r in rows if r['category'] == c]
        if not sel:
            continue
        lines += ['', f'## {c} ({len(sel)})', '', '| Symbol | GameCube unit | References |', '|---|---|---:|']
        for r in sel[:400]:
            lines.append(f"| `{r['name'][:110]}` | {r['unit'] or ''} | {r['refs']} |")
        if len(sel) > 400:
            lines.append(f'| ... {len(sel) - 400} more in build/pc/link.json | | |')
    if duplicates:
        lines += ['', f'## Duplicate definitions ({len(duplicates)})', '', '| Symbol | Defined in |', '|---|---|']
        for s, d in sorted(duplicates.items())[:150]:
            lines.append(f"| `{s[:100]}` | {', '.join(d['from'][:3])} |")
    (ROOT / 'pc' / 'LINK.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print(f'{len(rows)} undefined, {len(duplicates)} duplicate')
    for c, n in cats.most_common():
        print(f'  {c}: {n}')
    print('SDK by library: ' + ', '.join(f'{k} {v}' for k, v in sdk_libs.most_common()))


if __name__ == '__main__':
    main()
