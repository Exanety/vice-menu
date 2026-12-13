#!/usr/bin/env python3
"""Kerosene layer check: which source files are on the engine, and how much hook code the rest still has.

    python tools/check_layers.py            # report
    python tools/check_layers.py --strict   # also exit 1 if an engine file reaches for the hook

An engine file includes "core.h" / "engine.h" and not "kerosene.h". The compiler already stops it from calling
natives; this also catches hook headers or raw ids sneaking in. Adapters (engine_*.cpp) are the hook layer by
design and are listed separately.
"""
import os, re, sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
NATIVE = re.compile(r'\b(AICOVERPOINT|AITRANSPORT|ANIMSCENE|ATTRIBUTE|AUDIO|CAM|CLOCK|ENTITY|EVENT|FIRE|GRAPHICS|HUD|'
                    r'INTERIOR|INVENTORY|LAW|MAP|MISC|NETWORK|OBJECT|PAD|PATHFIND|PED|PLAYER|SCRIPT|STREAMING|TASK|'
                    r'VEHICLE|WEAPON|WATER|_UNNAMED)::[A-Z_]')
RAW = re.compile(r'vh::invoke|nativeCall\(|nativeInit\(')
HOOK_HEADERS = ('"kerosene.h"', '"natives.h"', '"main.h"', '"types.h"', '"nativecaller.h"')

def main():
    strict = '--strict' in sys.argv
    engine, adapters, hook, bad = [], [], [], []
    for name in sorted(os.listdir(SRC)):
        if not name.endswith('.cpp'):
            continue
        text = open(os.path.join(SRC, name), encoding='utf-8', errors='replace').read()
        includes = re.findall(r'#include\s+("[^"]+")', text)
        natives = len(NATIVE.findall(text))
        raw = len(RAW.findall(text))
        if name.startswith('engine_'):
            adapters.append((name, natives, raw))
        elif '"engine.h"' in includes and not any(h in includes for h in HOOK_HEADERS):
            engine.append(name)
            if natives or raw:
                bad.append(f'{name}: {natives} native calls, {raw} raw ids in an engine file')
        else:
            hook.append((name, natives, raw))
    print('On the engine (no hook code):')
    for n in engine:
        print(f'  {n}')
    print('Engine adapters (the hook layer):')
    for n, a, r in adapters:
        print(f'  {n:24} {a:4} native calls  {r:3} raw ids')
    print('Still on the hook (move when you next touch them):')
    for n, a, r in sorted(hook, key=lambda t: -(t[1] + t[2])):
        print(f'  {n:24} {a:4} native calls  {r:3} raw ids')
    total = sum(a + r for _, a, r in hook)
    print(f'{len(engine)} on the engine, {len(hook)} on the hook, {total} hook calls left outside the adapters')
    for b in bad:
        print('PROBLEM: ' + b)
    return 1 if (strict and bad) else 0

if __name__ == '__main__':
    sys.exit(main())
