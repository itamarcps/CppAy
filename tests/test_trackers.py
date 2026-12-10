"""Independent native tracker PCM/events, mixed-case names and malformed input."""
import hashlib,json,pathlib,subprocess,sys,tempfile,wave
root=pathlib.Path(__file__).resolve().parents[1];tool=pathlib.Path(sys.argv[1]).resolve();fixtures=root/'tests/fixtures/trackers'
def run(*args,ok=True):
 r=subprocess.run([str(tool),*map(str,args)],capture_output=True,text=True)
 assert (r.returncode==0)==ok,(r.returncode,r.stdout,r.stderr)
 return r
cases=json.loads((fixtures/'manifest.json').read_text())['fixtures']
with tempfile.TemporaryDirectory(prefix='cppay-trackers-') as temp:
 out=pathlib.Path(temp)
 for f in cases:
  for name,sha in f['sha256'].items():assert hashlib.sha256((fixtures/name).read_bytes()).hexdigest()==sha,name
  source=fixtures/f['input'];wav=out/(f['input']+'.wav');run('render',source,wav)
  with wave.open(str(wav)) as w:pcm=w.readframes(w.getnframes());assert w.getnframes()==f['frames'],f['input']
  assert pcm==(fixtures/f['pcm']).read_bytes(),'Independent PCM mismatch: '+f['input']
  trace=out/(f['input']+'.jsonl');run('trace',source,trace)
  events=lambda path:[json.loads(line) for line in path.read_text().splitlines()]
  assert events(trace)==events(fixtures/f['events']),'Independent ordered events mismatch: '+f['input']
  bad=out/('bad'+source.suffix);bad.write_bytes(source.read_bytes()[:8]);run('render',bad,out/'bad.wav',ok=False)
  mixed=out/('music'+source.suffix.upper());mixed.write_bytes(source.read_bytes());run('inspect',mixed)
print('PASS: independent tracker PCM/events for',', '.join(f['input'] for f in cases))
