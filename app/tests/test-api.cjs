const fs=require('fs'),path=require('path'),net=require('net'),assert=require('assert/strict');
const {spawn,spawnSync}=require('child_process');
const exe=path.join(__dirname, '../build/savesync-cli.exe');
const pipe='\\\\.\\pipe\\savesync';
const base=path.join(__dirname,'api-'+Date.now());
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
  fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass},null,2));
  fs.writeFileSync(path.join(__dirname,'latest-api.json'),JSON.stringify({base,data,save,remote},null,2));
 } catch(e){fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass,error:e.message},null,2));console.error(e.stack);process.exitCode=1;}
 finally {if(server){server.kill();await delay(300);}console.log('Evidence:',base);}
})();
