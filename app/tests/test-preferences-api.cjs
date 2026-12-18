const fs=require('fs'),path=require('path'),net=require('net'),assert=require('assert/strict');
const {spawn,spawnSync}=require('child_process');
const exe=path.join(__dirname, '../build/savesync-cli.exe');
const pipe='\\\\.\\pipe\\savesync';
const base=path.join(__dirname,'preferences-api-'+Date.now());
const data=path.join(base,'data'),save=path.join(base,'save'),remote=path.join(base,'cloud');
for(const p of [data,save,remote])fs.mkdirSync(p,{recursive:true});
fs.writeFileSync(path.join(data,'config.json'),JSON.stringify({device_id:'api-test',interval_sec:120,remote_path:remote,games:[{id:'test',name:'API test',path:save,auto:true}]}));
const env={...process.env,SAVESYNC_DATA_DIR:data};
let server;const pass=[];
const delay=ms=>new Promise(r=>setTimeout(r,ms));
function request(payload){return new Promise((resolve,reject)=>{const s=net.connect(pipe);s.setTimeout(5000);s.once('connect',()=>s.write(JSON.stringify(payload)));s.once('data',b=>{s.destroy();try{resolve(JSON.parse(b.toString()));}catch(e){reject(e);}});s.once('error',reject);s.once('timeout',()=>{s.destroy();reject(Error('pipe timeout'));});});}
function cli(args){const r=spawnSync(exe,args,{env,encoding:'utf8',timeout:10000,windowsHide:true});assert.equal(r.status,0,r.stdout+r.stderr);return r.stdout;}
async function test(name,fn){await fn();pass.push(name);console.log('PASS:',name);}
(async()=>{
 try {
  let existing=false;try{await request({cmd:'ping'});existing=true;}catch{}
  if(existing)throw Error('Existing SaveSync pipe: refusing to alter another agent');
  fs.writeFileSync(path.join(save,'slot.sav'),'one');cli(['--sync-upload']);
  fs.writeFileSync(path.join(save,'slot.sav'),'two');fs.writeFileSync(path.join(save,'extra.sav'),'extra');cli(['--sync-upload']);
  server=spawn(exe,['--api'],{env,windowsHide:true,stdio:'ignore'});
  for(let i=0;i<50;i++){try{await request({cmd:'ping'});break;}catch{await delay(100);}}
  await request({cmd:'list',token:'initial-invalid-token'});
  const token=fs.readFileSync(path.join(data,'api-token.txt'),'utf8').trim();
  const call=p=>request({token,...p});
  await test('ping sem token e rejeição de token inválido',async()=>{assert.equal((await request({cmd:'ping'})).ok,true);assert.equal((await request({cmd:'list',token:'bad'})).ok,false);});
  await test('list autenticado e histórico real',async()=>{const r=await call({cmd:'list'});assert.equal(r.ok,true);assert.equal(r.games[0].status,'in sync');assert.equal((await call({cmd:'history',id:'test'})).entries[0].revision,1);});
  await test('restore aceita revisão numérica e substitui exatamente a pasta',async()=>{assert.equal((await call({cmd:'restore',id:'test',rev:1})).ok,true);assert.equal(fs.readFileSync(path.join(save,'slot.sav'),'utf8'),'one');assert.equal(fs.existsSync(path.join(save,'extra.sav')),false);});
  await test('restore inexistente comunica erro',async()=>{assert.equal((await call({cmd:'restore',id:'test',rev:999})).ok,false);});
  await test('auto-sync persiste preferência',async()=>{assert.equal((await call({cmd:'set-auto',id:'test',value:'false'})).auto,false);assert.equal(JSON.parse(fs.readFileSync(path.join(data,'config.json'),'utf8')).games[0].auto,false);});
  await test('configuração inválida não sobrescreve arquivo',async()=>{const old=fs.readFileSync(path.join(data,'config.json'),'utf8');assert.equal((await call({cmd:'configure',transport:'folder',remote,interval:0})).ok,false);assert.equal(fs.readFileSync(path.join(data,'config.json'),'utf8'),old);});
  await test('configuração válida e teste de destino',async()=>{assert.equal((await call({cmd:'configure',transport:'folder',remote,interval:30})).ok,true);assert.equal((await call({cmd:'list'})).interval,30);assert.equal((await call({cmd:'probe'})).ok,true);});
  await test('rclone ausente retorna falha de conexão e sync',async()=>{assert.equal((await call({cmd:'configure',transport:'rclone',remote:'test:SaveSync',rclonePath:path.join(base,'missing-rclone.exe'),interval:30})).ok,true);assert.equal((await call({cmd:'probe'})).ok,false);assert.equal((await call({cmd:'sync',id:'test',dir:'upload'})).ok,false);});
  await test('CLI api-call retorna exit code de erro quando API rejeita',async()=>{const r=spawnSync(exe,['--api-call','restore:test:999'],{env,encoding:'utf8',windowsHide:true,timeout:10000});assert.equal(r.status,1);});
  await call({cmd:'configure',transport:'folder',remote,interval:120});

  await test('Preferências exigem token e começam com valores seguros',async()=>{assert.equal((await request({cmd:'preferences',token:'bad'})).ok,false);const p=await call({cmd:'preferences'});assert.equal(p.notifyErrors,true);assert.equal(p.notifySuccess,false);assert.equal(p.metadataOnline,true);assert.equal(p.historyKeep,10);assert.equal(p.closeBehavior,'tray');});
  await test('Valores inválidos não mudam preferências',async()=>{const before=await call({cmd:'preferences'});for(const patch of [{historyKeep:0},{historyKeep:2.5},{historyDays:-1},{historyMiB:-1},{notifyErrors:'true'},{closeBehavior:'unknown'},{pauseMinutes:7}])assert.equal((await call({cmd:'set-preferences',...patch})).ok,false,JSON.stringify(patch));assert.deepEqual(await call({cmd:'preferences'}),before);});
  await test('Preferências persistem sem alterar configuração de jogos',async()=>{const config=fs.readFileSync(path.join(data,'config.json'));let p=await call({cmd:'set-preferences',notifyErrors:false,notifySuccess:true,startMinimized:true,metadataOnline:false,historyKeep:2,motion:'reduced',pauseMinutes:-1});assert.equal(p.ok,true);assert.equal(p.pauseUntil,-1);assert.equal(p.motion,'reduced');assert.deepEqual(fs.readFileSync(path.join(data,'config.json')),config);server.kill();await delay(500);server=spawn(exe,['--api'],{env,windowsHide:true,stdio:'ignore'});for(let i=0;i<50;i++){try{await request({cmd:'ping'});break;}catch{await delay(100);}}p=await call({cmd:'preferences'});assert.equal(p.notifyErrors,false);assert.equal(p.startMinimized,true);assert.equal(p.metadataOnline,false);assert.equal(p.pauseUntil,-1);assert.equal(p.historyKeep,2);});
  await test('Busca online desativada impede os dois endpoints de metadados',async()=>{assert.equal((await call({cmd:'game-info',id:'test'})).disabled,true);assert.equal((await call({cmd:'game-info',steamId:2215200})).disabled,true);});
  await test('Pausa não bloqueia sincronização manual; retenção remove só revisões antigas',async()=>{for(let i=0;i<5;i++){fs.writeFileSync(path.join(save,'slot.sav'),'retention '+i);assert.equal((await call({cmd:'sync',id:'test',dir:'upload'})).ok,true);}const h=await call({cmd:'history',id:'test'});assert.equal(h.entries.length,2);const dir=path.join(remote,'SaveSync_Data/Saves/backup/test/history');assert.equal(fs.readdirSync(dir).filter(n=>n.endsWith('.zip')).length,2);assert.ok(fs.existsSync(path.join(remote,'SaveSync_Data/Saves/test/save.zip')));});
  await test('Retenção por idade mantém revisões recentes',async()=>{await call({cmd:'set-preferences',historyKeep:32,historyDays:1});const dir=path.join(remote,'SaveSync_Data/Saves/backup/test/history'),index=path.join(dir,'index.json'),j=JSON.parse(fs.readFileSync(index));const old=j.entries.at(-1),oldName=old.revision+'-'+old.device+'-'+old.stamp+'.zip';old.stamp='20000101-000000';fs.renameSync(path.join(dir,oldName),path.join(dir,old.revision+'-'+old.device+'-'+old.stamp+'.zip'));fs.writeFileSync(index,JSON.stringify(j));fs.writeFileSync(path.join(save,'slot.sav'),'age retention');assert.equal((await call({cmd:'sync',id:'test',dir:'upload'})).ok,true);assert.ok(!(await call({cmd:'history',id:'test'})).entries.some(e=>e.stamp==='20000101-000000'));});
  await test('Limite de dados mantém ao menos uma revisão anterior',async()=>{await call({cmd:'set-preferences',historyDays:0,historyMiB:1});for(let i=0;i<3;i++){const bytes=Buffer.alloc(2*1024*1024,i+1);fs.writeFileSync(path.join(save,'large.sav'),bytes);assert.equal((await call({cmd:'sync',id:'test',dir:'upload'})).ok,true);}assert.equal((await call({cmd:'history',id:'test'})).entries.length,1);});
  await test('Pausa temporária usa prazo real e retoma sem modificar saves',async()=>{const now=Date.now()/1000,p=await call({cmd:'set-preferences',pauseMinutes:15});assert.ok(p.pauseUntil>now+890&&p.pauseUntil<=now+901);assert.equal((await call({cmd:'set-preferences',pauseMinutes:0})).pauseUntil,0);});
  await test('Iniciar minimizado e pausa impedem envio automático; retomar reativa',async()=>{await call({cmd:'set-preferences',startMinimized:true,pauseMinutes:-1,motion:'full'});server.kill();await delay(500);const cfg=JSON.parse(fs.readFileSync(path.join(data,'config.json')));cfg.remote_path=path.join(base,'paused-cloud');cfg.interval_sec=10;cfg.games[0].auto=true;fs.writeFileSync(path.join(data,'config.json'),JSON.stringify(cfg));server=spawn(path.join(__dirname,'../build/savesync.exe'),[],{env,windowsHide:true,stdio:'ignore'});for(let i=0;i<60;i++){try{await request({cmd:'ping'});break;}catch{await delay(100);}}const q=spawnSync('powershell.exe',['-NoProfile','-Command','(Get-Process -Id '+server.pid+').MainWindowHandle'],{encoding:'utf8',windowsHide:true});assert.equal(q.stdout.trim(),'0');await delay(11000);assert.equal(fs.existsSync(path.join(cfg.remote_path,'SaveSync_Data/Saves/test/save.zip')),false);await call({cmd:'set-preferences',pauseMinutes:0});await delay(11000);assert.ok(fs.existsSync(path.join(cfg.remote_path,'SaveSync_Data/Saves/test/save.zip')));});
  fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass},null,2));
  fs.writeFileSync(path.join(__dirname,'latest-preferences-api.json'),JSON.stringify({base,data,save,remote},null,2));
 } catch(e){fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass,error:e.message},null,2));console.error(e.stack);process.exitCode=1;}
 finally {if(server){server.kill();await delay(300);}console.log('Evidence:',base);}
})();
