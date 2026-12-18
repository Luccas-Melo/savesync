import Icon from './Icon';
import Accordion from './Accordion';
import {formatBytes} from '../lib';
const stages={checking:'Conferindo os saves',compressing:'Preparando o backup',uploading:'Enviando save',downloading:'Baixando save',publishing:'Publicando a revisão',restoring:'Restaurando revisão'};
const results={0:'Falhou',1:'Concluído',2:'Baixado',3:'Já sincronizado',4:'Não processado',5:'Requer escolha'};
export default function AgentActivity({activity,showRecent=false}){
 const job=activity?.active;
 if(!job&&!showRecent)return null;
 return <div className="agent-activity">
 {job&&<div className="agent-live" aria-label="Atividade atual do agente"><div className="agent-stage"><Icon name="spinner" size={20}/><div><strong>{job.name}</strong><span>{job.retrying?'Aguardando nova tentativa de conexão':stages[job.stage]||'Processando save'} · {Math.floor((job.elapsedMs||0)/1000)} s</span></div></div>
 {job.transferActive&&job.bytesTotal>0?<><progress className="sync-total-progress" value={Math.min(job.bytesDone,job.bytesTotal)} max={job.bytesTotal} aria-label="Transferência do arquivo ZIP"/><div className="agent-byte-summary"><span>{formatBytes(job.bytesDone)} de {formatBytes(job.bytesTotal)} · {Math.floor(job.bytesDone/job.bytesTotal*100)}%</span>{job.bytesPerSecond>0&&<span>{formatBytes(job.bytesPerSecond)}/s · média</span>}</div><p className="field-hint">Progresso do ZIP atual. A publicação ainda precisa ser concluída e verificada.</p></>:<p className="field-hint">{job.transferActive?'Transferência em andamento; tamanho ainda indisponível.':'Aguarde a conclusão desta etapa.'}</p>}
 {job.retries>0&&<p className="field-hint">{job.retries} {job.retries===1?'tentativa de reconexão':'tentativas de reconexão'}{job.retrying&&job.waitMs>0?' · aguardando até '+Math.ceil(job.waitMs/1000)+' s':''}</p>}
 </div>}
 {showRecent&&activity?.recent?.length>0&&<Accordion className="agent-recent" title={"Últimas atividades do agente ("+activity.recent.length+")"}><ul className="sync-queue">{activity.recent.map(item=><li key={activity.agent+'-'+item.sequence}><Icon name={item.result===0||item.result===5?'alert':'check'} size={20}/><div><strong>{item.name}</strong><span>{item.kind==='restore'?'Restauração':'Sincronização'} · {Math.floor((item.elapsedMs||0)/1000)} s</span></div><span>{results[item.result]||'Finalizado'}</span></li>)}</ul><p className="field-hint">Até oito operações deste agente, incluindo sincronizações automáticas e ações da bandeja. Esta lista é reiniciada ao encerrar o agente.</p></Accordion>}
 </div>;
}
