import {browserProxyFactory} from 'chrome://resources/cr_components/most_visited/most_visited.mojom-webui.js';

const nav = document.querySelector('nav');

export function visitUrl(value) {
  try {
    const url = new URL(value);
    if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password) {
      return null;
    }
    const path = decodeURIComponent(url.pathname);
    if (/^\/(login|signin|sso|oauth2?|passport)(\/|$)/i.test(path) ||
        [...url.searchParams.keys()].some(key =>
          /token|ticket|secret|session|verify|signature|^code$|password|samlresponse/i.test(key))) {
      return null;
    }
    url.hash = '';
    return url;
  } catch {
    return null;
  }
}

export function selectSites(tiles) {
  const seen = new Set();
  const result = [];
  for (const tile of tiles) {
    const url = visitUrl(tile.url);
    if (!url || seen.has(url.origin) || tile.isQueryTile) continue;
    seen.add(url.origin);
    result.push({url, title: tile.title || url.hostname});
    if (result.length === 8) break;
  }
  return result;
}

const {callbackRouter, handler} = browserProxyFactory.getInstance();
let revision = 0;
let displayed;
callbackRouter.setMostVisitedInfo.addListener(async ({tiles, visible}) => {
  const request = ++revision;
  const sites = visible ? selectSites(tiles) : [];
  const signature = JSON.stringify(sites);
  if (signature === displayed) return;
  const entries = [];
  for (const {url, title} of sites) {
    const link = document.createElement('a');
    link.href = url.href;
    const label = document.createElement('span');
    label.className = 'label';
    label.textContent = title;
    link.title = title;
    const icon = document.createElement('span');
    icon.className = 'icon site-icon';
    icon.setAttribute('aria-hidden', 'true');
    icon.dataset.initial = Array.from(url.hostname)[0].toUpperCase();
    link.append(icon, label);
    entries.push(link);
  }
  // Decode off-DOM so a slow favicon cannot replace a visible fallback.
  const images = new Map();
  const decoding = entries.map(async link => {
    const image = new Image(24, 24);
    image.alt = '';
    image.fetchPriority = 'high';
    image.src = 'chrome://favicon2/?forceEmptyDefaultFavicon=1&size=24&scaleFactor=' +
        Math.min(devicePixelRatio, 3) + 'x&pageUrl=' + encodeURIComponent(link.href);
    try {
      await image.decode();
      if (image.naturalWidth) images.set(link, image);
    } catch {
      // A site may have no icon in the local favicon database.
    }
  });
  if (entries.length) {
    let timeout;
    await Promise.race([Promise.all(decoding),
      new Promise(resolve => { timeout = setTimeout(resolve, 80); })]);
    clearTimeout(timeout);
  }
  if (request !== revision || (visible && nav.matches(':focus-within'))) return;
  for (const link of entries) {
    const icon = link.querySelector('.site-icon');
    const image = images.get(link);
    if (image) {
      icon.classList.add('has-favicon');
      icon.append(image);
    }
  }
  nav.replaceChildren(...entries);
  displayed = signature;
  nav.dataset.ready = '';
});
document.addEventListener('visibilitychange', () => {
  if (!document.hidden) handler.updateMostVisitedInfo();
});
handler.updateMostVisitedInfo();
