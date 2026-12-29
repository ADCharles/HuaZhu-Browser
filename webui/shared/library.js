const byteFormat = new Intl.NumberFormat('zh-CN', {maximumFractionDigits: 1});

export function dateFromChromium(micros) {
  return new Date(micros / 1000 - 11644473600000);
}
export function urlFor(value) {
  try {
    const url = new URL(value);
    return ['http:', 'https:'].includes(url.protocol) && !url.username && !url.password ? url : null;
  } catch {
    return null;
  }
}
export function size(bytes) {
  if (!(bytes >= 0)) return '';
  const unit = Math.max(0, Math.min(3, Math.floor(Math.log(Math.max(1, bytes)) / Math.log(1024))));
  return byteFormat.format(bytes / 1024 ** unit) + ' ' + ['B', 'KB', 'MB', 'GB'][unit];
}
export function startLibrary(bridge) {
  const downloads = location.host === 'downloads';
  const input = document.querySelector('input');
  const content = document.querySelector('#records');
  const scheme = matchMedia('(prefers-color-scheme: dark)');
  const applyTheme = () => {
    document.documentElement.dataset.theme = scheme.matches ? 'dark' : 'light';
  };
  applyTheme();
  scheme.addEventListener('change', applyTheme);

  const dateFormat = new Intl.DateTimeFormat('zh-CN', {dateStyle: 'full'});
  const timeFormat = new Intl.DateTimeFormat('zh-CN', {hour: '2-digit', minute: '2-digit', hourCycle: 'h23'});
  let revision = crypto.getRandomValues(new Uint32Array(1))[0];
  let timer;
  let page = 0;
  let pending = false;
  const more = document.querySelector('#more');
  const historyEnd = document.querySelector('#history-end');
  const historyObserver = historyEnd && new IntersectionObserver(([entry]) => {
    if (!entry.isIntersecting || pending) return;
    historyObserver.unobserve(historyEnd);
    page++;
    request();
  }, {rootMargin: '0px 0px 320px'});

  function request() {
    pending = true;
    if (more) more.disabled = true;
    bridge.postMessage({browserLibrary: view, query: input.value.trim(), id: ++revision, page});
  }
  function element(tag, value, classes) {
    const node = document.createElement(tag);
    if (value) node.textContent = value;
    if (classes) node.className = classes;
    return node;
  }
  function record(row, date) {
    const item = element('li');
    const time = element('time', timeFormat.format(date));
    time.dateTime = date.toISOString();
    item.append(time);
    const url = urlFor(row.url);
    const details = element(url && !downloads ? 'a' : 'div', '', 'details');
    if (details instanceof HTMLAnchorElement) {
      details.href = url.href;
      details.target = '_blank';
      details.rel = 'noopener';
      details.title = url.href;
    }
    const fileName = row.path?.split(/[\\/]/).pop();
    const icon = element('span', '', 'favicon');
    icon.setAttribute('aria-hidden', 'true');
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    for (const [name, value] of Object.entries({
      width: 16, height: 16, viewBox: '0 0 16 16', fill: 'none',
      stroke: 'currentColor', 'stroke-width': 1.2,
    })) svg.setAttribute(name, value);
    const shapes = downloads
      ? [['path', {d: 'M8 2v8m-3-3 3 3 3-3M3 11v3h10v-3'}]]
      : [['circle', {cx: 8, cy: 8, r: 6}],
         ['ellipse', {cx: 8, cy: 8, rx: 2.6, ry: 6}], ['path', {d: 'M2 8h12'}]];
    for (const [tag, attrs] of shapes) {
      const shape = document.createElementNS(svg.namespaceURI, tag);
      for (const [name, value] of Object.entries(attrs)) shape.setAttribute(name, value);
      svg.append(shape);
    }
    icon.append(svg);
    if (!downloads && url) {
      const image = element('img');
      image.alt = '';
      image.width = image.height = 16;
      image.addEventListener('load', () => icon.replaceChildren(image), {once: true});
      image.src = 'chrome://favicon2/?allowGoogleServerFallback=0&fallbackToHost=1&forceEmptyDefaultFavicon=1&size=16&scaleFactor=' +
        devicePixelRatio + 'x&pageUrl=' + encodeURIComponent(url.href);
    }
    details.append(icon);
    details.append(element('span', downloads ? fileName || '下载文件' : row.title || url?.host || row.url, 'name'));
    const state = ['下载中', '已完成', '已取消', '已中断', '已暂停', '待检查'][row.state];
    details.append(element('span', downloads
      ? [state, size(row.received), url?.hostname].filter(Boolean).join(' · ')
      : url?.hostname, 'secondary'));
    item.append(details);
    if (downloads && row.canReveal) {
      const open = element('button', '打开文件夹');
      open.type = 'button';
      open.addEventListener('click', () => bridge.postMessage({browserLibrary:'reveal', id:row.id}));
      item.append(open);
    }
    return item;
  }
  function render(rows, append) {
    const fragment = document.createDocumentFragment();
    const lastGroup = append ? content.querySelector('.record-group:last-child') : null;
    let lastDay = lastGroup?.dataset.day;
    let list = lastGroup?.lastElementChild;
    for (const row of rows) {
      const date = dateFromChromium(row.time);
      if (!Number.isFinite(date.valueOf())) continue;
      const day = dateFormat.format(date);
      if (day !== lastDay) {
        lastDay = day;
        list = element('ul');
        const group = element('section', '', 'record-group');
        group.dataset.day = day;
        group.append(element('h2', day), list);
        fragment.append(group);
      }
      list.append(record(row, date));
    }
    if (!append && !fragment.childElementCount) {
      fragment.append(element('p', input.value.trim() ? '没有匹配的记录' : downloads ? '暂无下载记录' : '暂无浏览记录'));
    }
    if (append) content.append(fragment);
    else content.replaceChildren(fragment);
    content.setAttribute('aria-busy', 'false');
  }
  bridge.addEventListener('message', ({data}) => {
    if (data?.id !== revision || !Array.isArray(data.rows)) return;
    pending = false;
    render(data.rows, data.append ?? page !== 0);
    if (more) {
      more.disabled = false;
      more.parentElement.hidden = !data.hasMore;
    }
    if (data.hasMore) historyObserver?.observe(historyEnd);
  });
  input.addEventListener('input', () => {
    clearTimeout(timer);
    revision++;
    page = 0;
    pending = true;
    historyObserver?.unobserve(historyEnd);
    if (more) more.disabled = true;
    content.setAttribute('aria-busy', 'true');
    timer = setTimeout(request, 120);
  });
  more?.addEventListener('click', () => {
    if (pending) return;
    page++;
    request();
  });
  request();
}
