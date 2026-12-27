"""Build a local listening page from hash-verified current captures."""
import argparse,hashlib,html,json,os
from pathlib import Path
from urllib.parse import quote

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build'

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path):return json.loads(path.read_text())

def generate(host):
    report_path=Path((BUILD/f'latest-suite-{host}.txt').read_text().strip())
    report=read(report_path)
    assert report['engine_sha256']==digest(BUILD/'engine.spc'),'stale regression SPC'
    out=BUILD/'auditions';out.mkdir(exist_ok=True)
    def href(path):return quote(Path(os.path.relpath(path,out)).as_posix(),safe='/')
    def audio(path,sha=None):
        assert path.is_file(),path
        if sha:assert digest(path)==sha,(path,'capture changed')
        return '<audio controls preload="none" src="'+html.escape(href(path),quote=True)+'"></audio>'
    sections=[]
    research=ROOT.parent/'research/audio'
    for selected in read(research/'music-selection.json')['music']:
        name=selected['id'];captures=report['checks']['native']['captures']
        matches=[c for c in captures if Path(c['command'][2]).name==name+'.wav']
        assert len(matches)==1,(name,'missing full capture')
        c=matches[0]
        section='<section><h2>'+html.escape(selected['title'])+'</h2><div class="compare"><div><h3>Original XM preview</h3>'+audio(research/selected['preview'])+'</div><div><h3>SPC engine: six-slot arrangement</h3>'+audio(Path(c['command'][2]),c['wav_sha256'])+'</div></div>'
        solos=[c for c in captures if Path(c['command'][2]).name.startswith(name+'-slot')]
        assert len(solos)==6
        section+='<details><summary>Six physical slot recordings</summary>'
        for c in sorted(solos,key=lambda x:x['command'][2]):
            section+='<p>'+html.escape(Path(c['command'][2]).stem)+'</p>'+audio(Path(c['command'][2]),c['wav_sha256'])
        sections.append(section+'</details></section>')
    sections.append('<section><h2>Depth transitions and effects</h2><p>These record the authored sparse percussion bridges, including holds, reversals and skipped zones. The songs retain independent tempos. Listening acceptance remains open.</p>')
    for c in report['checks']['depth']['runs']:
        path=Path(c['output'])/'transition.wav'
        sections.append('<p>Song '+str(c['from_song'])+' to '+str(c['to_song'])+'</p>'+audio(path,c['capture']['wav_sha256']))
    for kind in ('sfx','load'):
        c=report['checks'][kind]
        sections.append('<p>'+html.escape(kind.upper())+' stress</p>'+audio(Path(c['output'])/'transition.wav',c['capture']['wav_sha256']))
    sections.append('</section>')
    if 'held' in report['checks']:
        sections.append('<section><details><summary>Extended held mixes with continuous effects</summary><p>Six fixed mixes per direction, each crossing both natural song loops. These long stress recordings include continuous SFX.</p>')
        for c in report['checks']['held']['runs']:
            sections.append('<p>Song '+str(c['from_song'])+' to '+str(c['to_song'])+'</p>'+audio(Path(c['output'])/'transition.wav',c['capture']['wav_sha256']))
        sections.append('</details></section>')
    sample=read(BUILD/'sample-audit/report.json')
    sections.append('<section><h2>Sample comparisons</h2><p>Offline PCM and BRR decoding, without DSP filtering or envelopes. Compare source to resampled for resampling changes, resampled to prepared for pre-emphasis and headroom attenuation, then prepared to decoded BRR for quantization loss.</p>')
    for t in sample['tracks']:
        sections.append('<details><summary>'+html.escape(t['track'])+'</summary>')
        for s in t['samples']:
            if not s['bytes']:continue
            sections.append('<h3>Instrument '+str(s['instrument'])+', sample '+str(s['sample'])+'</h3><div class="compare">')
            for label,c in s['sample_only_auditions'].items():
                sections.append('<div><p>'+html.escape(label)+'</p>'+audio(Path(c['path']),c['sha256'])+'</div>')
            sections.append('</div>')
        sections.append('</details>')
    sections.append('</section>')
    page='''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>DEEP CORE audio auditions</title>
<style>body{font:17px/1.5 system-ui,sans-serif;max-width:1100px;margin:40px auto;padding:0 24px;background:#10161e;color:#e1e8ef}h1,h2{color:#80dfca}h3{font-size:1rem}section{border-top:1px solid #35434d;margin-top:32px;padding-top:12px}.compare{display:flex;gap:24px;flex-wrap:wrap}.compare>div{flex:1;min-width:280px}audio{width:100%;max-width:520px}summary{cursor:pointer;margin:20px 0}a{color:#80dfca}</style>
<h1>DEEP CORE audio auditions</h1><p>All recordings are unreviewed. Original previews are source-XM renders; engine recordings execute the assembled SPC/S-DSP. Playback does not record or imply listening approval.</p><p>Listen for tuning, attack/sustain changes, loop clicks, lost parts, transition sparsity and competing rhythms. The recordings retain their captured levels; browser players do not normalize them.</p>'''+''.join(sections)+'</html>'
    path=out/'index.html';path.write_text(page,encoding='utf-8')
    (out/'provenance.json').write_text(json.dumps(dict(host=host,regression=str(report_path),regression_sha256=digest(report_path),sample_report_sha256=digest(BUILD/'sample-audit/report.json'),page_sha256=digest(path),listened=False),indent=2)+'\n')
    print('PASS verified listening index:',path,flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos');generate(p.parse_args().host)
