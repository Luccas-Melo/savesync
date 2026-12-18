import {useEffect,useId,useRef,useState} from 'react';
import './Accordion.css';
export default function Accordion({title,children,defaultOpen=false,reveal=false,className=''}){
 const [open,setOpen]=useState(defaultOpen),[visited,setVisited]=useState(defaultOpen),id=useId(),button=useRef(null),panel=useRef(null);
 useEffect(()=>{if(reveal){setOpen(true);setVisited(true);}},[reveal]);
 const toggle=()=>{if(open&&panel.current?.contains(document.activeElement))button.current?.focus();setOpen(!open);setVisited(true);};
 return <section className={'ss-accordion '+className} data-open={open?'true':'false'}>
  <h3 className="ss-accordion-heading"><button ref={button} type="button" id={id+'-button'} aria-expanded={open} aria-controls={id} onClick={toggle}><span>{title}</span><svg viewBox="0 0 20 20" aria-hidden="true"><path d="m5 7.5 5 5 5-5"/></svg></button></h3>
  <div className="ss-accordion-grid" id={id} ref={panel} role="region" aria-labelledby={id+'-button'} aria-hidden={!open} inert={!open}><div className="ss-accordion-clip"><div className="ss-accordion-content">{visited&&children}</div></div></div>
 </section>;
}
