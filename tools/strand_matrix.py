"""Summarise the 36 short launches. Do not rank profiles from these windows."""
import csv
from pathlib import Path
import re
import sys

if __package__:
    from .strand_runs import has_crash, perf_fields
else:
    from strand_runs import has_crash, perf_fields

def matrix(base, output):
    with output.open("w",newline="") as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow(['map','profile','pack','match','renderer_error','windows','startup_max_ms',
                         'last_p95_ms','hd_bytes','gen_bytes','deferred','failures','capture','run'])
        for level in ['Plage00','Plage01']:
            for i,profile in enumerate(['Custom','Classic','Performance','Balanced','High','Ultra']):
                for j,pack in enumerate(['Classic','Upscaling','Generated']):
                    path=base/f'grid-{level}-{i}-{j}'
                    if (base/str(j)/'build').is_dir():
                        path=base/str(j)/'build'/path.name
                    elif level=='Plage00' and i==2 and j<2 and (base/f'repeat{j}').is_dir():
                        path=base/f'repeat{j}'
                    game=(path/'game.log').read_text(errors='replace')
                    engine=(path/'XIII.log').read_text(errors='replace')
                    log=(path/'XIIIMongooseFix.log').read_text(errors='replace')
                    rows=[dict(perf_fields(line)) for line in log.splitlines() if 'Perf: frames=' in line]
                    errors=has_crash(game,log,engine) or any(s in game+log for s in ['Queue: Timeout','VK_ERROR_', 'LLVM ERROR:'])
                    markers = re.findall(r'Texture overlay: mode ([012]), separate DDS packs (true|false)', log)
                    if markers:
                        if len(markers) != 1 or int(markers[0][0]) != j:
                            raise ValueError(f'Check overlay in {path}')
                        separate = markers[0][1] == 'true'
                    elif f'Generated overlay: {"on" if j==2 else "off"}' not in log:
                        raise ValueError(f'Check overlay in {path}')
                    else:
                        separate = False
                    if not rows or 'from the next launch' in log:
                        raise ValueError(f'No reliable startup measurements for {path}')
                    if ('Texture Pack: TexturesAI' in log) != (j != 0 and not separate) or (separate and 'Texture Pack: TexturesPC' not in log):
                        raise ValueError(f'Unexpected package in {path}')
                    writer.writerow([level,profile,pack,f'MatchStarting for {level}' in engine,errors,len(rows),
                        rows[0]['max_ms'],*(rows[-1][k] for k in ('p95_ms','hd_dds_bytes','generated_dds_bytes','deferred','failures')),
                        (path/'test12.jpg').exists(),path.name])

if __name__=='__main__':
    matrix(*map(Path,sys.argv[1:]))
