import {useEffect,useRef,useState} from 'react';
import {call,formatBytes,dayLabel,timeLabel} from '../lib';
import Icon from './Icon';
import Select from './Select';
import './ConflictComparison.css';
const labels={changed:'Conteúdo diferente',removed:'Só neste PC',added:'Só na nuvem'};
const date=value=>dayLabel(value)?`${dayLabel(value)} · ${timeLabel(value)}`:'Não informada';
export default function ConflictComparison({game,disabled,onRefresh}){
 const [state,setState]=useState({loading:false,data:null,error:''}),[filter,setFilter]=useState('all'),[query,setQuery]=useState('');const alive=useRef(true);
 useEffect(()=>{alive.current=true;return()=>{alive.current=false;};},[]);
 const compare=async()=>{setState({loading:true,data:null,error:''});try{const reply=await call({cmd:'conflict-compare',id:game.id},{timeoutMs:0});if(!reply?.ok||!Array.isArray(reply.files))throw Error(reply?.error||'Não foi possível comparar os arquivos.');if(alive.current)setState({loading:false,data:reply,error:''});}catch(e){if(alive.current)setState({loading:false,data:null,error:e.message});}};
 const data=state.data,rows=(data?.files||[]).filter(file=>(filter==='all'||file.change===filter)&&file.path.toLocaleLowerCase().includes(query.toLocaleLowerCase()));
 return <section className="conflict-comparison" aria-label="Comparação de arquivos" aria-busy={state.loading}>
 <div className="section-heading"><h3>Arquivos das duas versões</h3><button className="btn ghost" disabled={disabled||state.loading} onClick={compare}><Icon name={state.loading?'spinner':'refresh'} size={20}/>{state.loading?'Comparando…':data?'Atualizar arquivos':'Comparar arquivos'}</button></div>
 {!data&&!state.loading&&!state.error&&<p className="field-hint">Confira o conteúdo e o tamanho de cada arquivo antes de escolher uma versão. A consulta pode baixar o backup para comparação, sem substituir seus saves.</p>}
 {state.loading&&<p className="field-hint" role="status">Conferindo os arquivos deste PC e a revisão atual do destino…</p>}
 {state.error&&<p className="form-message error" role="alert">{state.error}</p>}
 {data&&<>
 <div className="comparison-versions"><div><strong>Neste PC</strong><span>{data.localDevice||'Dispositivo atual'}</span><span>{data.localFiles} arquivos · {formatBytes(data.localBytes)}</span></div><div><strong>{data.cloudExists?'Nuvem · v'+data.revision:'Sem revisão publicada'}</strong><span>{data.cloudDevice||'Dispositivo não informado'}</span><span>{data.targetFiles} arquivos · {formatBytes(data.targetBytes)}</span>{data.cloudPublishedAt&&<span>Publicada: {date(data.cloudPublishedAt)}</span>}</div></div>
 <p className="comparison-counts">{data.changed} {data.changed===1?'diferente':'diferentes'} · {data.removed} só neste PC · {data.added} só na nuvem · {data.unchanged} iguais</p>
 {data.revision!==(game.remoteRevision||0)&&<p className="form-message" role="status">A revisão mudou desde a abertura dos detalhes. Atualize as informações antes de escolher.{onRefresh&&<button className="btn ghost" disabled={disabled} onClick={()=>onRefresh(game)}>Atualizar informações</button>}</p>}
 {data.files.length>0?<><div className="comparison-filters"><label className="comparison-search"><span>Buscar arquivo</span><input type="search" value={query} onChange={e=>setQuery(e.target.value)} placeholder="Nome ou caminho do arquivo"/></label><Select ariaLabel="Filtrar arquivos comparados" value={filter} onChange={setFilter} options={[{value:'all',label:'Todas as diferenças'},{value:'changed',label:'Conteúdo diferente'},{value:'removed',label:'Só neste PC'},{value:'added',label:'Só na nuvem'}]}/></div>
 <div className="comparison-table-wrap" tabIndex={0} aria-label="Arquivos comparados"><table className="comparison-table"><thead><tr><th scope="col">Arquivo</th><th scope="col">Neste PC</th><th scope="col">Na nuvem</th></tr></thead><tbody>{rows.map(file=><tr key={file.path}><th scope="row"><span>{file.path}</span><small>{labels[file.change]}</small></th><td><span className="comparison-mobile-label">Neste PC</span>{file.localBytes===null?'Ausente':formatBytes(file.localBytes)}{file.localModifiedAt&&<small>Alterado: {date(file.localModifiedAt)}</small>}</td><td><span className="comparison-mobile-label">Na nuvem</span>{file.targetBytes===null?'Ausente':formatBytes(file.targetBytes)}</td></tr>)}</tbody></table>{!rows.length&&<p className="field-hint">Nenhum arquivo corresponde a este filtro.</p>}</div></>:<p className="field-hint">O conteúdo monitorado é igual nas duas versões.</p>}
 {data.truncated&&<p className="field-hint">Exibindo as primeiras 100 diferenças. Os totais consideram todos os arquivos; busca e filtro se aplicam aos itens exibidos.</p>}
 <p className="field-hint">A nuvem informa a data de publicação da revisão; datas por arquivo não estão registradas. Esta comparação retrata o momento da consulta. Se você editar os saves, atualize os arquivos antes de confirmar. A confirmação existente continua validando a revisão da nuvem.</p>
 </>}
 </section>;
}
