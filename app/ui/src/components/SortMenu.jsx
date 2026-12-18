import { useId } from 'react';
import { SORTS } from '../library';
import Select from './Select';
export default function SortMenu({ value, onChange }) {
  const id = useId();
  return <div className="sort-menu"><label htmlFor={id}>Ordenar</label>
    <Select id={id} value={value} onChange={onChange} options={SORTS} ariaLabel="Ordenar jogos" />
  </div>;
}
