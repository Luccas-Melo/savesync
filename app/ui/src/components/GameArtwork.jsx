import { memo, useContext, useEffect, useMemo, useState } from 'react';
import Icon from './Icon';
import useGameInfo from '../hooks/useGameInfo';
import PreferencesContext from '../PreferencesContext';
import { isEmulatorEntry, usesEmulator } from '../library';
const STEAM = 'https://cdn.cloudflare.steamstatic.com/steam/apps';
// Session memoization complements WebView2's existing persistent HTTP cache.
const resolved = new Map();
function artworkSources(game, variant) {
  const list = [];
  if(game.allowRemote&&variant==='hero'&&game.steamId)list.push(`${STEAM}/${game.steamId}/library_hero.jpg`);
  if(game.allowRemote&&game.steamId)list.push(`${STEAM}/${game.steamId}/capsule_616x353.jpg`,`${STEAM}/${game.steamId}/header.jpg`);
  if(game.allowRemote&&game.metadataImage)list.push(game.metadataImage);
  if (game.coverUrl && (game.allowRemote || game.coverUrl.startsWith('https://art.local/'))) list.push(game.coverUrl);
  if (game.allowRemote && game.steamId) list.push(`${STEAM}/${game.steamId}/capsule_616x353.jpg`, `${STEAM}/${game.steamId}/header.jpg`);
  if (game.id) for (const ext of ['jpg', 'png', 'webp']) list.push(`https://art.local/${encodeURIComponent(game.id)}.${ext}`);
  return [...new Set(list)];
}
function ArtworkImage({ game, cacheKey, eager, className, variant, onExhausted }) {
  const list = useMemo(() => artworkSources(game, variant), [game, variant]);
  const remembered = resolved.get(cacheKey);
  const [index, setIndex] = useState(() => remembered === null ? list.length : Math.max(0, list.indexOf(remembered)));
  const [loaded, setLoaded] = useState(false),[portrait,setPortrait]=useState(false);
  useEffect(() => { if (index >= list.length) onExhausted(); }, [index, list.length, onExhausted]);
  const platform = game.platform || '';
  return <div className={`game-artwork ${className || ''}${loaded ? ' has-image' : ''}`}>
    <div className={`art-fallback${usesEmulator(game) ? ' emulator' : ''}`} aria-hidden="true">
      <span className="fallback-emblem"><Icon name={platform === 'PC' ? 'monitor' : 'gamepad'} size={34} strokeWidth={1.25} /></span>
      {platform && <span className="fallback-platform">{platform}</span>}
      {isEmulatorEntry(game) && game.system && <span className="fallback-system">{game.system}</span>}
      <span className="fallback-slots"><i /><i /><i /></span>
    </div>
    {index < list.length && portrait && <img className="art-backdrop" src={list[index]} alt="" aria-hidden="true"/>}
    {index < list.length && <img className={`art-img${loaded ? ' loaded' : ''}`} src={list[index]} alt="" style={{objectFit:isEmulatorEntry(game)||portrait||game.imageFit==='contain'?'contain':'cover',objectPosition:'center'}}
      loading={eager ? 'eager' : 'lazy'} decoding="async" draggable="false"
      onLoad={event => { setPortrait(event.currentTarget.naturalHeight>event.currentTarget.naturalWidth); resolved.set(cacheKey, list[index]); setLoaded(true); }}
      onError={() => { setLoaded(false); if (index + 1 >= list.length) resolved.delete(cacheKey); setIndex((previous) => previous + 1); }} />}
  </div>;
}
function GameArtwork({ game, eager = false, className = '', variant = 'cover' }) {
  const {metadataOnline = true} = useContext(PreferencesContext);
  const [needsMetadata, setNeedsMetadata] = useState(!game.steamId);
  const metadata = useGameInfo(game, needsMetadata);
  const image = (variant==='hero'?metadata.data?.background_image:metadata.data?.header_image) || metadata.data?.header_image || ''; 
  const enriched = useMemo(() => ({...game, allowRemote: metadataOnline, metadataImage: image, imageFit: metadata.data?.image_fit}), [game, image, metadata.data?.image_fit, metadataOnline]);
  const cacheKey = [game.id, game.steamId || '', game.coverUrl || '', variant, image, metadataOnline].join('|');
  return <ArtworkImage key={cacheKey} game={enriched} cacheKey={cacheKey} eager={eager} className={className} variant={variant} onExhausted={() => setNeedsMetadata(true)} />;
}
export default memo(GameArtwork);
