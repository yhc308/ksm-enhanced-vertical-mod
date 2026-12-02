"""Exercise production WinHTTP and update selection against an owned loopback server."""
from pathlib import Path
from http.server import ThreadingHTTPServer,BaseHTTPRequestHandler
import copy,hashlib,json,subprocess,threading,time,uuid,argparse
parser=argparse.ArgumentParser();parser.add_argument('--legacy-binary',type=Path);args=parser.parse_args()
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/online-update-tests'/uuid.uuid4().hex;work.mkdir(parents=True)
repo='https://github.com/yhc308/ksm-enhanced-vertical-mod/'
current={'version':'0.5.6-beta6','buildId':'20261203-000001-12345678','installerRevisionNumber':1,'installerRevision':'fixture-ksm230-installer1'}
def metadata(**changes):
 m={'schemaVersion':1,'supportedGame':'2.3.0','runtimeContract':'ksm-2.3.0-enhanced-skin-v1','package':dict(current),'zipName':'KsmEnhancedVertical_0.5.6-Beta6.zip','zipSha256':'a'*64};m.update(changes);return m

def release(tag='v0.5.6-Beta6',**changes):
 r={'tag_name':tag,'html_url':repo+'releases/tag/'+tag,'draft':False,'prerelease':True,'assets':[{'name':'update-info-ksm-2.3.0.json','browser_download_url':repo+'releases/download/'+tag+'/update-info-ksm-2.3.0.json'},{'name':'KsmEnhancedVertical_0.5.6-Beta6.zip'}]};r.update(changes);return r
cases={}
def add(name,expected,rels=None,meta=None,**settings):cases[name]={'expected':expected,'releases':rels if rels is not None else [release()],'metadata':meta if meta is not None else metadata(),**settings}
add('capital-beta','available',meta=metadata(package={**current,'version':'0.5.7-Beta7'}))
add('case-equivalent','current',meta=metadata(package={**current,'version':'0.5.6-Beta6'}))
add('same-capital-current','current',meta=metadata(package={**current,'version':'0.5.6-Beta6'}),currentOverride={**current,'version':'0.5.6-Beta6'})
add('next-capital-current','available',meta=metadata(package={**current,'version':'0.5.7-Beta7'}),currentOverride={**current,'version':'0.5.6-Beta6'})
add('canonical-wire-display','available',meta=metadata(package={**current,'version':'0.5.7-beta7','displayVersion':'0.5.7-Beta7'}))
add('mismatched-display','unavailable',meta=metadata(package={**current,'displayVersion':'9.9.9'}))
add('same','current');add('installer-revision','available',meta=metadata(package={**current,'installerRevisionNumber':2}));add('older-installer','current',meta=metadata(package={**current,'installerRevisionNumber':0}))
add('new-version','available',meta=metadata(package={**current,'version':'0.5.7-beta7'}));add('stable-version','available',meta=metadata(package={**current,'version':'0.5.6'}));add('numeric-beta','available',meta=metadata(package={**current,'version':'0.5.6-beta10'}))
add('new-build','available',meta=metadata(package={**current,'buildId':'20261203-010101-12345678','installerRevisionNumber':0}));add('old-build','current',meta=metadata(package={**current,'buildId':'20261120-010101-12345678'}))
add('different-game','unavailable',meta=metadata(supportedGame='2.1.0'));add('different-contract','unavailable',meta=metadata(runtimeContract='ksm-2.1.0-enhanced-skin-v2'));add('draft','unknown',rels=[release(draft=True)]);add('legacy-release','unknown',rels=[release(assets=[{'name':'old.zip'}])]);add('empty','unknown',rels=[])
add('invalid-json','unavailable',raw='{');add('invalid-schema','unavailable',meta=metadata(schemaVersion=9));add('bad-revision','unavailable',meta=metadata(package={**current,'installerRevisionNumber':-1}));add('missing-revision','unavailable',meta=metadata(package={k:v for k,v in current.items()if k!='installerRevisionNumber'}));add('invalid-version','unavailable',meta=metadata(package={**current,'version':'oops'}));add('invalid-build','unavailable',meta=metadata(package={**current,'buildId':'oops'}));add('invalid-hash','unavailable',meta=metadata(zipSha256='broken'));add('zip-traversal','unavailable',meta=metadata(zipName='../evil.zip'));add('zip-missing','unavailable',rels=[release(assets=release()['assets'][:1])])
r=release();r['assets'][0]['browser_download_url']='https://evil.example/update.json';add('untrusted-asset','unavailable',rels=[r]);add('untrusted-page','unknown',rels=[release(html_url='https://evil.example/')]);add('rate-limit','unavailable',http=403);add('not-found','unavailable',http=404);add('offline','unavailable',offline=True);add('timeout','unavailable',delay=2);add('cancel','cancelled',delay=2,cancel=True);add('untrusted-redirect','unavailable',redirect='https://evil.example/');add('oversized','unavailable',huge=True)
# Pagination and semantic ordering: an older release later in the response cannot replace a newer candidate.
add('pagination','current',rels=[release(assets=[])for _ in range(100)],page2=[release()]);add('best-compatible','available',rels=[release('new'),release('old')],metadataByTag={'new':metadata(package={**current,'version':'0.5.7-beta7'}),'old':metadata()})
legacyCurrent={'version':'0.5.5-beta5','buildId':'20261120-013011-00206473','installerRevisionNumber':2,'installerRevision':'20261120-beta5-release1'}
legacyMetadata={'schemaVersion':1,'supportedGame':'2.2.0','runtimeContract':'ksm-2.2.0-enhanced-skin-v1','package':dict(legacyCurrent),'zipName':'KsmEnhancedVertical_0.5.5-Beta5.zip','zipSha256':'a1d4bff9c1bfc5681a7fc56bfbf0ed43dd8933b6b51971dd7dcae1138ca09d8f'}
def legacyRelease(tag='v0.5.5-Beta5'):
 return {'tag_name':tag,'html_url':repo+'releases/tag/'+tag,'draft':False,'prerelease':True,'assets':[{'name':'update-info-ksm-2.2.0.json','browser_download_url':repo+'releases/download/'+tag+'/update-info-ksm-2.2.0.json'},{'name':legacyMetadata['zipName']}]}
add('220-channel-ignored','unknown',rels=[legacyRelease()],meta=legacyMetadata,noMetadata=True)
add('older-channel-invalid-json-not-requested','unknown',rels=[legacyRelease()],raw='{',noMetadata=True)
add('older-channel-unknown-schema-not-requested','unknown',rels=[legacyRelease()],meta={**legacyMetadata,'schemaVersion':99},noMetadata=True)
add('220-game-in-230-asset','unavailable',meta=metadata(supportedGame='2.2.0'))
add('220-contract-in-230-asset','unavailable',meta=metadata(runtimeContract='ksm-2.2.0-enhanced-skin-v1'))
add('mixed-220-and-current-230','current',rels=[legacyRelease(),release()],metadataByTag={'v0.5.5-Beta5':legacyMetadata,'v0.5.6-Beta6':metadata()})
add('newer-incompatible-is-not-an-update','current',rels=[legacyRelease('older-base'),release()],metadataByTag={'older-base':{**legacyMetadata,'package':{**legacyCurrent,'version':'99.0.0'}},'v0.5.6-Beta6':metadata()})
# Future channels are notices, never a relaxation of local installation compatibility.
def channelRelease(game='2.4.0',tag='future'):
 r=release(tag);name='update-info-ksm-'+game+'.json';r['assets'][0]={'name':name,'browser_download_url':repo+'releases/download/'+tag+'/'+name};return r
def channelMetadata(game='2.4.0',contract=1,**changes):
 m=metadata(supportedGame=game,runtimeContract='ksm-'+game+'-enhanced-skin-v'+str(contract),package={**current,'version':'0.5.7-beta7'});m.update(changes);return m
add('future-game-notice','available',rels=[channelRelease()],meta=channelMetadata(),migration=True,target='2.4.0')
add('future-major-game-notice','available',rels=[channelRelease('3.0.0')],meta=channelMetadata('3.0.0'),migration=True,target='3.0.0')
add('future-game-same-mod-new-build','available',rels=[channelRelease()],meta=channelMetadata(package={**current,'buildId':'20261204-000001-12345678'}),migration=True,target='2.4.0')
add('future-game-same-package','unknown',rels=[channelRelease()],meta=channelMetadata(package=current))
add('future-game-older-mod','unknown',rels=[channelRelease()],meta=channelMetadata(package={**current,'version':'0.5.5-beta5','buildId':'20261204-000001-12345678'}))
add('future-game-same-time-different-build','unknown',rels=[channelRelease()],meta=channelMetadata(package={**current,'buildId':'20261203-000001-abcdef12','installerRevisionNumber':99}))
add('older-game-newer-mod-no-notice','unknown',rels=[legacyRelease()],meta={**legacyMetadata,'package':{**legacyCurrent,'version':'99.0.0'}})
add('new-contract-notice','available',rels=[channelRelease('2.3.0')],meta=channelMetadata('2.3.0',2),migration=True,target='2.3.0')
add('new-contract-same-package','unknown',rels=[channelRelease('2.3.0')],meta=channelMetadata('2.3.0',2,package=current))
add('bad-contract-zero','unavailable',rels=[channelRelease()],meta=channelMetadata(contract=0))
add('bad-contract-family','unavailable',rels=[channelRelease()],meta=channelMetadata(runtimeContract='other-2.4.0-v1'))
add('bad-contract-game','unavailable',rels=[channelRelease()],meta=channelMetadata(runtimeContract='ksm-2.3.0-enhanced-skin-v1'))
add('bad-game-leading-zero','unavailable',rels=[channelRelease('02.4.0')],meta=channelMetadata('02.4.0'))
add('bad-game-component-count','unavailable',rels=[channelRelease('2.4')],meta=channelMetadata('2.4'))
add('future-unknown-schema','unavailable',rels=[channelRelease()],meta=channelMetadata(schemaVersion=2))
add('future-game-name-mismatch','unavailable',rels=[channelRelease()],meta=channelMetadata(supportedGame='2.5.0'))
r=channelRelease();r['assets'][0]['browser_download_url']='https://evil.example/update-info-ksm-2.4.0.json';add('future-untrusted-asset','unavailable',rels=[r],meta=channelMetadata())
r=channelRelease();r['assets']=r['assets'][:1];add('future-missing-zip','unavailable',rels=[r],meta=channelMetadata())
r=channelRelease();r['draft']=True;add('future-draft-ignored','unknown',rels=[r],meta=channelMetadata())
r=channelRelease();r['html_url']='https://github.com/other/repo/releases/tag/future';add('future-untrusted-release','unknown',rels=[r],meta=channelMetadata())
add('old-malformed-mixed-future','available',rels=[legacyRelease('old-broken'),channelRelease()],metadataByTag={'old-broken':{'schemaVersion':99},'future':channelMetadata()},migration=True,target='2.4.0',ignoredTag='old-broken')
add('mixed-current-and-future','available',rels=[channelRelease(),release()],metadataByTag={'future':channelMetadata(),'v0.5.6-Beta6':metadata()},migration=True,target='2.4.0')
add('mixed-future-and-newer-compatible','available',rels=[channelRelease(),release()],metadataByTag={'future':channelMetadata(),'v0.5.6-Beta6':metadata(package={**current,'version':'0.6.0'})},target='2.3.0')
add('mixed-future-and-high-old-base','available',rels=[channelRelease(),legacyRelease()],metadataByTag={'future':channelMetadata(),'v0.5.5-Beta5':{**legacyMetadata,'package':{**legacyCurrent,'version':'99.0.0'}}},migration=True,target='2.4.0')
add('numeric-game-order','available',rels=[channelRelease('2.10.0','later'),channelRelease('2.4.0','earlier')],metadataByTag={'later':channelMetadata('2.10.0'),'earlier':channelMetadata('2.4.0')},migration=True,target='2.10.0')
add('numeric-contract-order','available',rels=[channelRelease('2.3.0','later-contract'),channelRelease('2.3.0','earlier-contract')],metadataByTag={'later-contract':channelMetadata('2.3.0',10),'earlier-contract':channelMetadata('2.3.0',2)},migration=True,target='2.3.0',expectedTag='later-contract')
r=release('combined');r['assets']+=channelRelease('2.4.0','combined')['assets'][:1]
add('multiple-channels-one-release','available',rels=[r],metadataByAsset={'update-info-ksm-2.3.0.json':metadata(),'update-info-ksm-2.4.0.json':channelMetadata()},migration=True,target='2.4.0')
requests=[]
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def do_GET(self):
  name,kind,*rest=self.path.strip('/').split('/');c=cases[name];requests.append(self.path)
  if c.get('delay'):time.sleep(c['delay'])
  if c.get('redirect'):
   self.send_response(302);self.send_header('Location',c['redirect']);self.end_headers();return
  status=c.get('http',200);self.send_response(status);self.send_header('Content-Type','application/json');self.end_headers()
  if kind=='releases':body=json.dumps(c.get('page2',[]) if 'page2' in c and len([x for x in requests if x==self.path])>1 else c['releases'])
  else:body=c.get('raw',json.dumps(c.get('metadataByAsset',{}).get(rest[1] if len(rest)>1 else '',c.get('metadataByTag',{}).get(rest[0],c['metadata']))))
  if c.get('huge'):body='x'*(2*1024*1024+100)
  try:self.wfile.write(body.encode())
  except (BrokenPipeError,ConnectionResetError,ConnectionAbortedError):pass
class Server(ThreadingHTTPServer):
 def handle_error(self,*args):pass # Deliberate timeout/cancellation disconnects; assertions remain active.
server=Server(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start();results=[]
try:
 for name,c in cases.items():
  src=work/(name+'.input.json');dst=work/(name+'.result.json');src.write_text(json.dumps({'current':c.get('currentOverride',current),'cancel':c.get('cancel',False)}));endpoint=f'http://127.0.0.1:{server.server_port}/{name}'
  if c.get('offline'):endpoint='http://127.0.0.1:1/'+name
  p=subprocess.run([str(ROOT/'build/native-installer/OnlineUpdateTest.exe'),str(src),endpoint,str(dst)],capture_output=True,timeout=15);assert p.returncode==0,(name,p.stderr)
  result=json.loads(dst.read_text(encoding='utf-8-sig'));assert result['status']==c['expected'],(name,result,c['expected']);assert result['elapsedMs']<12000
  if result['status']=='available':
   assert result['url'].startswith(repo+'releases/tag/')
   assert result['supportedGame']==c.get('target','2.3.0'),(name,result)
   if 'expectedTag' in c:assert result['url']==repo+'releases/tag/'+c['expectedTag'],(name,result)
  assert result['requiresGameMigration']==c.get('migration',False),(name,result)
  if result['status']=='current':assert result['supportedGame']=='2.3.0',(name,result)
  if c.get('noMetadata'):assert not any(x.startswith('/'+name+'/metadata/') for x in requests),(name,requests)
  if 'ignoredTag' in c:assert not any(x.startswith('/'+name+'/metadata/'+c['ignoredTag']) for x in requests),(name,requests)
  results.append({'case':name,'status':'PASS','result':result});print(name+': PASS',flush=True)
 if args.legacy_binary:
  # Execute the actual retained 2.2 checker, not a simulated reimplementation.
  oldCases={
   'legacy-220-client-current':{'expected':'current','releases':[legacyRelease()],'metadata':legacyMetadata},
   'legacy-220-client-ignores-230':{'expected':'unknown','releases':[release()],'metadata':metadata()},
   'legacy-220-client-rejects-230-contract':{'expected':'unknown','releases':[legacyRelease()],'metadata':metadata(zipName=legacyMetadata['zipName'])},
   'legacy-220-client-mixed-current':{'expected':'current','releases':[release(),legacyRelease()],'metadata':legacyMetadata},
  }
  for name,c in oldCases.items():
   cases[name]=c
   src=work/(name+'.input.json');dst=work/(name+'.result.json');src.write_text(json.dumps({'current':legacyCurrent}))
   run=subprocess.run([str(args.legacy_binary),str(src),f'http://127.0.0.1:{server.server_port}/{name}',str(dst)],capture_output=True,timeout=15)
   assert run.returncode==0,(name,run.stderr)
   old_result=json.loads(dst.read_text(encoding='utf-8-sig'));assert old_result['status']==c['expected'],(name,old_result,c['expected'])
   results.append({'case':name,'status':'PASS','result':old_result});print(name+': PASS',flush=True)
 result={'status':'PASS','checks':len(results),'results':results,'transport':'Actual WinHTTP to loopback mock server','supportedGame':'2.3.0','runtimeContract':'ksm-2.3.0-enhanced-skin-v1','legacy220BinaryTested':bool(args.legacy_binary),'testBinarySha256':hashlib.sha256((ROOT/'build/native-installer/OnlineUpdateTest.exe').read_bytes()).hexdigest(),'publicNetworkUsed':False,'fixture':str(work)}
except Exception as e:result={'status':'FAIL','checks':len(results),'error':str(e),'fixture':str(work)};raise
finally:
 server.shutdown();server.server_close();(ROOT/'build/online-update-results.json').write_text(json.dumps(result,indent=2)+'\n')
