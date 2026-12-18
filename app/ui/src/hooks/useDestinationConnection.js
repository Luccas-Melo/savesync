import {useCallback,useEffect,useRef,useState} from 'react';
import {call} from '../lib';
export default function useDestinationConnection(info,ready){
 const key=JSON.stringify([info.transport,info.remote,info.rclonePath]);
 const configured=Boolean(ready&&(info.transport==='gdrive'||info.remote));
 const [state,setState]=useState({key:'',phase:'idle',message:''});const latest=useRef(0),pending=useRef(null),mounted=useRef(true);
 useEffect(()=>{mounted.current=true;return()=>{mounted.current=false;};},[]);
 const check=useCallback(()=>{
  if(!configured)return Promise.reject(Error('Escolha e salve um destino de sincronização.'));
  if(pending.current?.key===key)return pending.current.promise;
  const generation=++latest.current;
  setState({key,phase:'checking',message:''});
  const promise=call({cmd:'probe'},{timeoutMs:0}).then(reply=>{if(!reply?.ok)throw Error(reply?.message||reply?.error||'Destino indisponível');if(mounted.current&&latest.current===generation)setState({key,phase:'connected',message:reply.message||'Conexão verificada.',checkedAt:Date.now()});return reply.message||'Conexão verificada.';}).catch(error=>{if(mounted.current&&latest.current===generation)setState({key,phase:'error',message:error.message});throw error;}).finally(()=>{if(pending.current?.promise===promise)pending.current=null;});
  pending.current={key,promise};return promise;
 },[configured,key]);
 useEffect(()=>{if(configured)check().catch(()=>{});},[configured,check]);
 return {connection:state.key===key?state:{key,phase:configured?'checking':'idle',message:''},check};
}
