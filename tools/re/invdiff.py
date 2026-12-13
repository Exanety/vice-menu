#!/usr/bin/env python3
"""Diff two inventory snapshots written by the lab `tree` command (lab\\tree.txt style).

Use for cash / relationship research: take a snapshot, change one thing in game (spend money, raise the
relationship), take another, then run:

    python invdiff.py before.txt after.txt

Each line of a snapshot is:  <indent>ITEM slot SLOT kids N flags AA BB q QTY guid G0G1
Items are matched by (item, slot, parent path). Shows added / removed nodes and any change in worn flag,
child count or the quantity field (q), which is where a balance would show up.
"""
import re
import sys

LINE = re.compile(r'^(\s*)([0-9A-Fa-f]{8}) slot ([0-9A-Fa-f]{8}) kids (\d+) flags ([0-9A-Fa-f]{2}) ([0-9A-Fa-f]{2}) q ([0-9A-Fa-f]{16}) guid ([0-9A-Fa-f]{32})')


def load(path):
    nodes = {}
    stack = []
    for raw in open(path, encoding='utf-8', errors='replace'):
        m = LINE.match(raw.rstrip('\n'))
        if not m:
            continue
        depth = len(m.group(1)) // 2
        key = (m.group(2).upper(), m.group(3).upper())
        del stack[depth:]
        path_key = tuple(stack) + (key,)
        stack.append(key)
        # Duplicate siblings (same item and slot) get a counter so none are dropped.
        n = 0
        while (path_key, n) in nodes:
            n += 1
        nodes[(path_key, n)] = dict(kids=int(m.group(4)), worn=m.group(5), flag2=m.group(6), q=int(m.group(7), 16), guid=m.group(8))
    return nodes


def name(k):
    path, n = k
    return ' > '.join(f'{i}@{s}' for i, s in path) + (f' #{n}' if n else '')


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a, b = load(sys.argv[1]), load(sys.argv[2])
    print(f'{len(a)} nodes before, {len(b)} after')
    for k in sorted(set(b) - set(a), key=name):
        print('ADDED  ', name(k), b[k])
    for k in sorted(set(a) - set(b), key=name):
        print('REMOVED', name(k), a[k])
    for k in sorted(set(a) & set(b), key=name):
        x, y = a[k], b[k]
        ch = [f'{f} {x[f]} -> {y[f]}' for f in ('q', 'kids', 'worn', 'flag2') if x[f] != y[f]]
        if ch:
            print('CHANGED', name(k), '; '.join(ch))


if __name__ == '__main__':
    main()
