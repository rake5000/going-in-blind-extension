"""Generate the exact shared uniform block and fixtures from local game assets."""
from pathlib import Path
import json
import hashlib
import argparse
root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('game', type=Path)
parser.add_argument('gib', type=Path)
args = parser.parse_args()
game = args.game
text = (game/'data/shaders/unified_uniforms.h').read_text()
block = text[text.index('layout(std140)'):text.index('};')+2]+'\n'
(root/'uniform_block.h').write_text('#pragma once\n#define RAKE_UNIFORM_BLOCK '+json.dumps(block)+'\n')
fixtures=root/'fixtures'
fixtures.mkdir(exist_ok=True)
records={}
for name in ('fov_mask.vert','fov_mask_falloff.frag','area_highlight.frag','unified.frag','downscaleUI.frag'):
    sources=[game/'data/shaders'/name]
    mod=args.gib/'shaders'/name
    if mod.exists(): sources.append(mod)
    for i,source in enumerate(sources):
        data=source.read_bytes()
        target=fixtures/f'{i}-{name}'
        target.write_bytes(data)
        records[target.name]={'source':str(source),'sha256':hashlib.sha256(data).hexdigest()}
(root/'fixture-sources.json').write_text(json.dumps(records,indent=2)+'\n')
