import {useLayoutEffect,useRef} from 'react';
import './Checkbox.css';
export default function Checkbox({checked=false,indeterminate=false,onChange,children,label,className='',...props}){
 const input=useRef(null);useLayoutEffect(()=>{if(input.current)input.current.indeterminate=indeterminate;},[indeterminate]);
 return <label className={'ss-checkbox '+className} data-checked={checked||indeterminate?'true':'false'}>
  <input {...props} ref={input} type="checkbox" checked={checked} aria-label={label} onChange={event=>onChange?.(event.target.checked,event)}/>
  <span className="ss-checkbox-box" aria-hidden="true"><svg viewBox="0 0 20 20"><path d={indeterminate?'M5 10h10':'m4.5 10 3.5 3.5 7.5-7.5'}/></svg></span>
  {children&&<span className="ss-checkbox-label">{children}</span>}
 </label>;
}
