import fs from 'node:fs';
const [input,destination]=process.argv.slice(2);if(!input||!destination)throw Error('Usage: node make-nintendo-media.mjs US.en.json output-directory');fs.mkdirSync(destination,{recursive:true});
const records=Object.values(JSON.parse(fs.readFileSync(input,'utf8'))),map=new Map();
const safeImage=value=>/^https:\/\/img-eshop\.cdn\.nintendo\.net\/i\/[a-f0-9]{64}\.(jpg|png)$/.test(value||'')?value:'';
for(const item of records){const id=String(item.id||'').toUpperCase();if(!/^[0-9A-F]{16}$/.test(id)||!item.name||item.isDemo)continue;if(!map.has(id)||!map.get(id).description)map.set(id,item);}
const chunks=[],index=[];let offset=0;
for(const [id,item] of [...map].sort(([a],[b])=>a.localeCompare(b))){
 const banner=safeImage(item.bannerUrl),screen=(item.screenshots||[]).map(safeImage).find(Boolean)||'',icon=safeImage(item.iconUrl);
 if(!banner&&!icon&&!item.description)continue;
 const date=String(item.releaseDate||'');
 const data={name:String(item.name).slice(0,500),short_description:String(item.description||item.intro||'').slice(0,6500),header_image:banner||screen||icon,background_image:screen||banner||icon,image_fit:banner||screen?'cover':'contain',developers:item.developer?[String(item.developer)]:[],publishers:item.publisher?[String(item.publisher)]:[],release_date:{date:/^\d{8}$/.test(date)?date.slice(6,8)+'/'+date.slice(4,6)+'/'+date.slice(0,4):''},genres:(item.category||[]).slice(0,12).map((description,i)=>({id:i,description:String(description)}))};
 const raw=Buffer.from(JSON.stringify(data));if(raw.length>40000)continue;chunks.push(raw);index.push(id+'\t'+offset+'\t'+raw.length+'\n');offset+=raw.length;
}
fs.writeFileSync(destination+'/switch-media.bin',Buffer.concat(chunks));fs.writeFileSync(destination+'/switch-media.idx',index.join(''));

console.log(JSON.stringify({records:index.length,bytes:offset}));
