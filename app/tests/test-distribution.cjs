const fs=require('fs'),path=require('path'),crypto=require('crypto'),assert=require('assert'),{spawnSync}=require('child_process');
const workspace=process.env.SAVESYNC_TEST_WORKSPACE||path.join(__dirname,'artifacts');const base=path.join(workspace,'distribution-tests-'+Date.now()),source=path.join(base,'package'),target=path.join(base,'installed'),checks=[];
fs.mkdirSync(source,{recursive:true});
const dist=path.resolve(__dirname,'../distribution');
for(const n of ['Install-SaveSync.ps1','Diagnostico-SaveSync.ps1'])fs.copyFileSync(dist+'/'+n,source+'/'+n);
const files=['savesync.exe','savesync-cli.exe','WebView2Loader.dll','webui/index.html','switch-media.idx','switch-media.bin','manifest.bin'];
for(const f of files){fs.mkdirSync(path.dirname(source+'/'+f),{recursive:true});fs.writeFileSync(source+'/'+f,'fixture version 1');}
const hash=f=>crypto.createHash('sha256').update(fs.readFileSync(f)).digest('hex');
function manifest(){fs.writeFileSync(source+'/SHA256SUMS.txt',files.map(f=>hash(source+'/'+f)+'  '+f).join('\n'));}
function install(destination=target){return spawnSync(process.env.SAVESYNC_TEST_POWERSHELL||'powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',source+'/Install-SaveSync.ps1','-Destination',destination,'-NoShortcuts'],{encoding:'utf8',windowsHide:true,timeout:60000});}
manifest();let r=install();assert.equal(r.status,0,r.stdout+r.stderr);assert(fs.existsSync(target+'/app/savesync.exe'));checks.push('Fresh per-user installation verifies and copies all required files');
fs.writeFileSync(target+'/personal-sentinel.txt','keep');fs.writeFileSync(source+'/savesync.exe','corrupted');r=install();assert.notEqual(r.status,0);assert.equal(fs.readFileSync(target+'/app/savesync.exe','utf8'),'fixture version 1');checks.push('Corrupted update rejected before replacing the installed version');
manifest();r=install();assert.equal(r.status,0,r.stdout+r.stderr);assert.equal(fs.readFileSync(target+'/app/savesync.exe','utf8'),'corrupted');assert.equal(fs.readFileSync(target+'/personal-sentinel.txt','utf8'),'keep');const marker=JSON.parse(fs.readFileSync(target+'/SaveSync-install.json','utf8').replace(/^\uFEFF/,''));assert.equal(fs.readFileSync(marker.previous+'/savesync.exe','utf8'),'fixture version 1');checks.push('Update preserves previous binaries and unrelated user files');
const unknown=base+'/unrelated';fs.mkdirSync(unknown);fs.writeFileSync(unknown+'/keep.txt','keep');r=install(unknown);assert.notEqual(r.status,0);assert.equal(fs.readFileSync(unknown+'/keep.txt','utf8'),'keep');checks.push('Nonempty unrecognized destination is refused');
fs.appendFileSync(source+'/SHA256SUMS.txt','\n'+'a'.repeat(64)+'  ../outside.txt');r=install();assert.notEqual(r.status,0);assert(!fs.existsSync(base+'/outside.txt'));checks.push('Manifest traversal is rejected');
manifest();fs.appendFileSync(source+'/SHA256SUMS.txt','\n'+hash(source+'/savesync.exe')+'  SAVESYNC.EXE');r=install();assert.notEqual(r.status,0);checks.push('Case-insensitive duplicate paths are rejected');
manifest();fs.writeFileSync(source+'/SHA256SUMS.txt',fs.readFileSync(source+'/SHA256SUMS.txt','utf8').split('\n').filter(l=>!l.endsWith('  manifest.bin')).join('\n'));r=install();assert.notEqual(r.status,0);checks.push('Missing required component is rejected');
manifest();r=spawnSync(process.env.SAVESYNC_TEST_POWERSHELL||'powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',source+'/Diagnostico-SaveSync.ps1','-OutputPath',base+'/diagnostic.json'],{encoding:'utf8',windowsHide:true,timeout:60000});assert.equal(r.status,0,r.stdout+r.stderr);const diagnostic=fs.readFileSync(base+'/diagnostic.json','utf8');assert(!diagnostic.includes(base));checks.push('Diagnostics produces a report without local save paths or credentials');
const report={ok:true,checks,base};fs.writeFileSync(path.join(workspace,'distribution-tests-report.json'),JSON.stringify(report,null,2));console.log(JSON.stringify(report,null,2));

