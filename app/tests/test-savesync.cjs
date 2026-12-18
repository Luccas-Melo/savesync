const fs = require('fs');
const path = require('path');
const assert = require('assert/strict');
const {spawnSync} = require('child_process');
const base=path.join(__dirname,'test-'+Date.now());
fs.mkdirSync(base,{recursive:true});
const exe=process.argv[2] || path.join(__dirname, '../build/savesync-cli.exe');
const remote=path.join(base,'cloud');
const save=path.join(base,'save com espaços');
const dataA=path.join(base,'device-a');
const dataB=path.join(base,'device-b');
const saveB=path.join(base,'save-b');
for(const p of [remote,save,dataA,dataB]) fs.mkdirSync(p,{recursive:true});
function config(data,dir,device) {fs.writeFileSync(path.join(data,'config.json'),JSON.stringify({device_id:device,interval_sec:120,transport:'folder',remote_path:remote,games:[{id:'test',name:'Teste Unicode',path:dir,auto:true}]}));}
config(dataA,save,'test-a');config(dataB,saveB,'test-b');
function run(data,args, expected=0) {
 const result=spawnSync(exe,args,{env:{...process.env,SAVESYNC_DATA_DIR:data},encoding:'utf8',timeout:30000,windowsHide:true});
 fs.appendFileSync(path.join(base,'commands.log'),JSON.stringify({args,status:result.status,stdout:result.stdout,stderr:result.stderr,error:result.error?.message})+'\n');
 assert.equal(result.status,expected,`${args.join(' ')}: ${result.stdout} ${result.stderr} ${result.error||''}`);
 return result.stdout;
}
function head(){return JSON.parse(fs.readFileSync(path.join(remote,'SaveSync_Data/Saves/backup/test/head.json'),'utf8'));}
const pass=[];
function test(name,fn){fn();pass.push(name);console.log('PASS:',name);}
try {
 test('upload inicial com nomes Unicode',()=>{
   fs.writeFileSync(path.join(save,'ação 🎮.sav'),'primeira revisão');
   run(dataA,['--sync']); assert.equal(head().revision,1);
 });
 test('segunda passada não cria revisão redundante',()=>{run(dataA,['--sync']);assert.equal(head().revision,1);});
 test('download para uma pasta ausente preserva nomes e conteúdo',()=>{
   run(dataB,['--sync']);assert.equal(fs.readFileSync(path.join(saveB,'ação 🎮.sav'),'utf8'),'primeira revisão');
 });
 test('mudança com timestamp preservado é enviada',()=>{
   const f=path.join(save,'ação 🎮.sav'); const stat=fs.statSync(f);
   fs.writeFileSync(f,'segunda revisão');fs.utimesSync(f,stat.atime,stat.mtime);
   fs.writeFileSync(path.join(save,'extra.sav'),'não pertence à revisão 1');
   run(dataA,['--sync']);assert.equal(head().revision,2);
 });
 test('histórico contém revisão anterior',()=>{assert.match(run(dataA,['--history','test']),/rev\s+1/);});
 test('restore repõe revisão exata e preserva cópia local',()=>{
   run(dataA,['--restore','test','1']);assert.equal(head().revision,3);
   assert.equal(fs.readFileSync(path.join(save,'ação 🎮.sav'),'utf8'),'primeira revisão');
   assert.equal(fs.existsSync(path.join(save,'extra.sav')),false);
   assert.ok(fs.readdirSync(base).some(n=>n.includes('.savesync-backup-')));
 });
 test('sync após restore não republica nem desfaz restauração',()=>{run(dataA,['--sync']);assert.equal(head().revision,3);});
 test('dispositivo antigo baixa revisão nova mesmo com timestamp anterior',()=>{
   run(dataB,['--sync']); assert.equal(fs.readFileSync(path.join(saveB,'ação 🎮.sav'),'utf8'),'primeira revisão');
   assert.equal(JSON.parse(fs.readFileSync(path.join(dataB,'state/test'),'utf8')).base_revision,3);
 });
 test('exclusão do último arquivo é sincronizada',()=>{
   fs.unlinkSync(path.join(save,'ação 🎮.sav'));run(dataA,['--sync']);assert.equal(head().revision,4);
   run(dataB,['--sync']);assert.deepEqual(fs.readdirSync(saveB),[]);
 });
 test('revisão inexistente retorna falha sem alterar estado',()=>{run(dataA,['--restore','test','9999'],1);assert.equal(head().revision,4);});
 test('falha de destino retorna exit code de erro',()=>{
   const f=path.join(base,'not-a-directory');fs.writeFileSync(f,'x');
   const c=JSON.parse(fs.readFileSync(path.join(dataA,'config.json'),'utf8'));c.remote_path=path.join(f,'cloud');
   fs.writeFileSync(path.join(dataA,'config.json'),JSON.stringify(c));
   run(dataA,['--sync'],1);
 });
  test('head inválido impede sobrescrever o backup remoto',()=>{
    config(dataA,save,'test-a');
    const hp=path.join(remote,'SaveSync_Data/Saves/backup/test/head.json'), old=fs.readFileSync(hp);
    const zip=fs.readFileSync(path.join(remote,'SaveSync_Data/Saves/backup/test/save.zip'));
    fs.writeFileSync(hp,'{invalid');
    run(dataA,['--sync-upload'],1);
    assert.deepEqual(fs.readFileSync(path.join(remote,'SaveSync_Data/Saves/backup/test/save.zip')),zip);
    fs.writeFileSync(hp,old);
  });
  test('ZIP corrompido falha sem substituir a pasta local',()=>{
    fs.writeFileSync(path.join(save,'keep.sav'),'preservar');
    const entry=JSON.parse(fs.readFileSync(path.join(remote,'SaveSync_Data/Saves/backup/test/history/index.json'),'utf8')).entries.find(e=>e.revision===1);
    const zipPath=path.join(remote,'SaveSync_Data/Saves/backup/test/history',`${entry.revision}-${entry.device}-${entry.stamp}.zip`);
    fs.writeFileSync(zipPath,'not a zip');
    run(dataA,['--restore','test','1'],1);
    assert.equal(fs.readFileSync(path.join(save,'keep.sav'),'utf8'),'preservar');
  });
} catch(e) {
 fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass,error:e.message},null,2));
 console.error(e.stack);console.error('Evidence:',base);process.exitCode=1;
} finally {
 console.log('Evidence:',base);
 if(!process.exitCode)fs.writeFileSync(path.join(base,'result.json'),JSON.stringify({pass},null,2));
}
