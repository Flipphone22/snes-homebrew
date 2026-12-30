"""Compare actual NPC dispatch rows, respecting the disabled Sega splash branch.

The upstream snapshot also retains visual bindings for the native renderer;
NULL is recorded explicitly rather than inventing a visible placeholder.
Refresh with --refresh after fetching gba-upstream/master, then review changes.
"""
from pathlib import Path
import argparse,hashlib,json,re,subprocess

ROOT=Path(__file__).resolve().parents[2]
SNAPSHOT=ROOT/'res/native-npc-bindings.json'

def sha(data):return hashlib.sha256(data).hexdigest()

def rows(source,upstream=False):
    # Both trees have exactly one conditional in this table. Fail closed if
    # upstream adds another configuration rather than shifting NPC type IDs.
    source=source[source.index('const npc_info_def'):]
    source=source[:source.index('};')+2]
    assert re.findall(r'^\s*#\s*(\w+).*$',source,re.M)==['ifdef','else','endif']
    condition='TRUE' if upstream else 'SEGA_LOGO'
    source,n=re.subn(r'^#ifdef '+condition+r'[ \t]*\r?$\n(.*?)^#else[ \t]*\r?$\n(.*?)^#endif[ \t]*\r?$',
                     r'\1' if upstream else r'\2',source,flags=re.M|re.S)
    assert n==1
    tokens=re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\r\n]*',re.S)
    source=tokens.sub(lambda m:m[0] if m[0][0] in ('"',"'") else '',source)
    result=[]
    for entry in re.findall(r'\{([^{}]*)\}',source[source.index('{')+1:]):
        columns=[v.strip() for v in entry.split(',',7)]
        assert len(columns)==8,columns
        result.append(dict(id=len(result),sprite=columns[0],sheet=columns[1],palette=columns[2],
                           objects=int(columns[3]),spawn=columns[4],update=columns[5],death=columns[6]))
    assert len(result)==409,len(result)
    return result

def audit(refresh=False):
    if refresh:
        commit=subprocess.check_output(['git','rev-parse','gba-upstream/master'],cwd=ROOT,text=True).strip()
        data=subprocess.check_output(['git','show',commit+':src/db/npc.c'],cwd=ROOT)
        snapshot=dict(commit=commit,source='https://github.com/tilderain/cave-story-gba',
                      path='src/db/npc.c',sha256=sha(data),configuration='Upstream TRUE splash branch; native Sega splash intentionally disabled',rows=rows(data.decode('utf8'),upstream=True))
        SNAPSHOT.write_text(json.dumps(snapshot,indent=2)+'\n')
    snapshot=json.loads(SNAPSHOT.read_text())
    local_data=(ROOT/'src/db/npc.c').read_bytes();local=rows(local_data.decode('utf8'))
    differences=[];intentional=[]
    for actual,expected in zip(local,snapshot['rows']):
        for field in ['spawn','update','death']:
            if actual[field]!=expected[field]:
                change=dict(id=actual['id'],field=field,actual=actual[field],expected=expected[field])
                # The SNES startup does not play the Sega splash sequence.
                if expected['update'] in ('&ai_segalogo','&ai_balrog_splash') and actual['update']=='&ai_null':intentional.append(change)
                else:differences.append(change)
    declared=set(re.findall(r'^SPRITE\s+(\w+)',(ROOT/'res/native-sprites.res').read_text(),re.M))
    for row in snapshot['rows']:
        assert row['sprite']=='NULL' or row['sprite'].lstrip('&') in declared,row
    out=ROOT/'out/native-sprites';out.mkdir(parents=True,exist_ok=True)
    report=dict(status='failed' if differences else 'passed',rows=len(local),upstream_commit=snapshot['commit'],
                source_sha256=sha(local_data),snapshot_sha256=sha(SNAPSHOT.read_bytes()),differences=differences,intentional_splash_differences=intentional,
                direct_visual_rows=sum(r['sprite']!='NULL' for r in snapshot['rows']),
                shared_sheet_rows=sum(r['sheet']!='NOSHEET' for r in snapshot['rows']),
                unresolved_visual_rows=[r['id'] for r in snapshot['rows'] if r['objects'] and r['sprite']=='NULL' and r['sheet']=='NOSHEET'])
    (out/'npc-bindings-audit.json').write_text(json.dumps(report,indent=2)+'\n')
    assert not differences,differences
    print('PASS 409 NPC dispatch rows audited; only the intentionally disabled Sega splash differs; visual bindings retained')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--refresh',action='store_true')
    audit(parser.parse_args().refresh)
