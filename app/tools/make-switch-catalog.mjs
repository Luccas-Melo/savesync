// Node.js: node make-switch-catalog.mjs US.en.json switch-catalog.tsv
// Input: https://github.com/blawar/titledb (MIT). Metadata only; no game data.
import fs from 'node:fs';
const [input,output]=process.argv.slice(2);
if(!input||!output)throw new Error('Provide TitleDB JSON input and TSV output');
const records=JSON.parse(fs.readFileSync(input,'utf8')),titles=new Map();
for(const value of Object.values(records)){
 const id=String(value.id||'').toUpperCase(),name=String(value.name||'').replace(/[\t\r\n\0]/g,' ').trim();
 if(!/^[0-9A-F]{16}$/.test(id)||!name||Buffer.byteLength(name)>=1024||/\bdemo\b/i.test(name))continue;
 const icon=String(value.iconUrl||'');
 const url=/^https:\/\/img-eshop\.cdn\.nintendo\.net\/i\/[a-f0-9]{64}\.(jpg|png)$/.test(icon)?icon:'';
 if(!titles.has(id)||(!titles.get(id).icon&&url))titles.set(id,{name,icon:url});
}
fs.writeFileSync(output,[...titles].sort(([a],[b])=>a.localeCompare(b)).map(([id,v])=>`${id}\t${v.name}\t${v.icon}\n`).join(''));
console.log(`${titles.size} titles written. Include TitleDB MIT license with distribution.`);
