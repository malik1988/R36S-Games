#!/usr/bin/env python3
"""Generate dist/ports/gamelist.xml from each source game's meta/gameinfo.xml."""
import glob
import os
import sys
import xml.etree.ElementTree as ET

src = sys.argv[1] if len(sys.argv) > 1 else 'src'
out = sys.argv[2] if len(sys.argv) > 2 else 'dist/ports/gamelist.xml'

root = ET.Element('gameList')
seen = set()
for meta in sorted(glob.glob(os.path.join(src, '*', 'meta', 'gameinfo.xml'))):
    tree = ET.parse(meta)
    game = tree.getroot().find('game')
    if game is None:
        continue
    launchers = glob.glob(os.path.join(os.path.dirname(meta), '*.sh'))
    if not launchers:
        print(f'[skip] {meta}: no launcher', file=sys.stderr)
        continue
    launcher = os.path.basename(launchers[0])
    path = './' + launcher
    if path in seen:
        print(f'[skip] duplicate path {path}', file=sys.stderr)
        continue
    seen.add(path)
    entry = ET.SubElement(root, 'game')
    fields = {}
    for child in game:
        fields[child.tag] = child.text
    fields['path'] = path
    fields['image'] = './images/' + os.path.splitext(launcher)[0] + '.png'
    for tag in ('path', 'name', 'desc', 'image', 'releasedate', 'developer', 'publisher', 'genre'):
        if fields.get(tag):
            ET.SubElement(entry, tag).text = fields[tag]

ET.indent(root, space='\t')
os.makedirs(os.path.dirname(out), exist_ok=True)
with open(out, 'w', encoding='utf-8', newline='\n') as f:
    f.write("<?xml version='1.0' encoding='utf-8'?>\n")
    f.write(ET.tostring(root, encoding='unicode'))
    f.write('\n')
print(f'wrote {out}: {len(seen)} game(s)')
