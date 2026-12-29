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
  const view = downloads ? 'downloads' : 'history';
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
  const renderDownloads = downloads && createDownloadList(
      bridge, input, content, element, dateFormat, timeFormat);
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
    const details = element(url ? 'a' : 'div', '', 'details');
    if (details instanceof HTMLAnchorElement) {
      details.href = url.href;
      details.target = '_blank';
      details.rel = 'noopener';
      details.title = url.href;
    }
    const icon = element('span', '', 'favicon');
    icon.setAttribute('aria-hidden', 'true');
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    for (const [name, value] of Object.entries({
      width: 16, height: 16, viewBox: '0 0 16 16', fill: 'none',
      stroke: 'currentColor', 'stroke-width': 1.2,
    })) svg.setAttribute(name, value);
    const shapes = [['circle', {cx: 8, cy: 8, r: 6}],
         ['ellipse', {cx: 8, cy: 8, rx: 2.6, ry: 6}], ['path', {d: 'M2 8h12'}]];
    for (const [tag, attrs] of shapes) {
      const shape = document.createElementNS(svg.namespaceURI, tag);
      for (const [name, value] of Object.entries(attrs)) shape.setAttribute(name, value);
      svg.append(shape);
    }
    icon.append(svg);
    if (url) {
      const image = element('img');
      image.alt = '';
      image.width = image.height = 16;
      image.addEventListener('load', () => icon.replaceChildren(image), {once: true});
      image.src = 'chrome://favicon2/?allowGoogleServerFallback=0&fallbackToHost=1&forceEmptyDefaultFavicon=1&size=16&scaleFactor=' +
        devicePixelRatio + 'x&pageUrl=' + encodeURIComponent(url.href);
    }
    details.append(icon);
    details.append(element('span', row.title || url?.host || row.url, 'name'));
    details.append(element('span', url?.hostname, 'secondary'));
    item.append(details);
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
      fragment.append(element('p', input.value.trim() ? '没有匹配的记录' : '暂无浏览记录'));
    }
    if (append) content.append(fragment);
    else content.replaceChildren(fragment);
    content.setAttribute('aria-busy', 'false');
  }
  bridge.addEventListener('message', ({data}) => {
    if (data?.id !== revision || !Array.isArray(data.rows)) return;
    pending = false;
    const append = data.append ?? page !== 0;
    if (renderDownloads) renderDownloads(data, append);
    else render(data.rows, append);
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

function downloadText(value) {
  if (typeof value !== 'string' || /(?:chrome|chromium)\b|(?:chrome[-\w]*|file|javascript|data):/i.test(value)) return '';
  return value.replace(/[\u0000-\u001f\u202a-\u202e\u2066-\u2069]/g, ' ').trim();
}

function downloadProgress(row) {
  const total = Number(row.total ?? -1);
  const received = Number(row.receivedBytes ?? row.received ?? -1);
  const known = total > 0 && Number.isFinite(total);
  const hasBytes = received >= 0 && Number.isFinite(received);
  const active = row.state === 0 || row.state === 4;
  const percent = known && hasBytes ? Math.floor(received * 100 / total) : row.percent;
  const value = active && known && Number.isFinite(percent) && percent >= 0
      ? Math.min(100, percent) : null;
  const text = downloadText(row.progressStatusText);
  let amount = '';
  let speed = '';
  if (row.state === 1) {
    amount = hasBytes ? size(received) : known ? size(total) : '';
  } else if (active || row.state === 3 || row.state === 2) {
    if (hasBytes) {
      amount = known ? size(received) + ' / ' + size(total) : '已下载 ' + size(received);
      // The old Mojo interface only has a localized status. Never recover
      // byte counts from it or from a rounded percentage.
      if (row.state === 0) {
        const rate = text.match(/\d[\d.,\s]*[a-z字节]+(?:\/(?:s|秒)|每秒)/i);
        const remaining = text.match(/(?:剩余|还需|还剩|约需)[^，,·]+/);
        speed = [rate?.[0], remaining?.[0]].filter(Boolean).join(' · ');
      }
    } else if (active) {
      amount = text || (known ? '共 ' + size(total) : '');
    }
  }
  return {value, amount, speed};
}

function createDownloadList(bridge, input, content, element, dateFormat, timeFormat) {
  const template = document.querySelector('#download-card');
  const folder = document.querySelector('#downloads-folder');
  const undo = document.querySelector('#undo-removal');
  const status = document.querySelector('#download-status');
  const dialog = document.querySelector('#keep-dialog');
  const labels = ['下载中', '已完成', '已取消', '下载失败', '已暂停', '已阻止',
                  '正在扫描', '需要安全扫描', '下载连接不安全', '文件存在风险'];
  const buttons = {
    pause: '暂停', resume: '继续', cancel: '取消', retry: '重新下载',
    open: '打开文件', reveal: '打开文件夹', remove: '移除记录',
    discard: '放弃', keep: '保留', scan: '开始扫描',
  };
  let cards = new Map();
  let decision;
  const send = (browserLibrary, id, event) => bridge.postMessage({browserLibrary, id}, event);
  if (!bridge) {
    status.textContent = '无法读取下载记录';
    input.disabled = true;
    content.setAttribute('aria-busy', 'false');
    return;
  }
  folder.hidden = !bridge.canOpenFolder;
  folder.addEventListener('click', () => send('folder'));
  undo.addEventListener('click', () => send('undo'));

  function closeDecision() {
    if (!decision) return;
    send('cancelKeep', decision.id);
    decision = null;
    dialog.close();
  }
  dialog.addEventListener('cancel', closeDecision);
  document.querySelector('#keep-back').addEventListener('click', closeDecision);
  document.querySelector('#keep-confirm').addEventListener('click', event => {
    if (!decision || !event.isTrusted) return;
    const accepted = send('keep', decision.id, event);
    if (accepted === false) {
      closeDecision();
      status.textContent = '下载状态已变化，请重新确认';
      return;
    }
    decision = null;
    dialog.close();
  });
  function act(card, action, event) {
    if (!event.isTrusted) return;
    const row = card.row;
    if (!row.actions) {
      if (action === 'reveal' && row.state === 1 && row.path) {
        bridge.postMessage({browserLibrary: 'reveal', query: row.path});
      }
      return;
    }
    if (action !== 'keep') {
      send(action, row.id, event);
      return;
    }
    if (send('beginKeep', row.id, event) !== true) return;
    decision = row;
    document.querySelector('#keep-file').textContent = card.name.textContent;
    document.querySelector('#keep-risk').textContent = row.decision === 'scan'
        ? '未经扫描的文件可能含有恶意软件。确定要跳过扫描并保留此文件吗？'
        : row.warning + '。请仅在确认文件来源和内容安全后保留。';
    dialog.showModal();
  }

  function buildCard() {
    const node = template.content.firstElementChild.cloneNode(true);
    const get = selector => node.querySelector(selector);
    return {
      node, name: get('.download-name'), meta: get('.download-meta'),
      meter: get('.download-meter'), fill: get('rect'), state: get('.download-state'),
      percent: get('.download-percent'), amount: get('.download-amount'),
      speed: get('.download-speed'), warning: get('.download-warning'),
      actions: get('.download-actions'),
    };
  }

  function update(card, row, date) {
    if (card.row === row) return;
    card.row = row;
    const name = downloadText(row.fileName) || downloadText(row.path?.split(/[\\/]/).pop()) || '下载文件';
    const source = downloadText(urlFor(row.url)?.hostname);
    const label = row.state === 1 && row.fileExternallyRemoved ? '文件已移除' :
        labels[row.state] || '无法读取下载状态';
    const {value, amount, speed} = downloadProgress(row);
    card.node.dataset.state = String(row.state);
    card.name.textContent = name;
    card.name.title = name;
    card.meta.textContent = [source, date && timeFormat.format(date)].filter(Boolean).join(' · ');
    card.state.textContent = label;
    card.percent.textContent = value === null ? '' :
        value === 0 && row.received > 0 ? '<1%' : value + '%';
    card.amount.textContent = amount;
    const exact = row.receivedBytes ?? row.received;
    card.amount.title = exact >= 0 ? exact + ' 字节' : '';
    card.speed.textContent = speed;
    card.warning.textContent = row.warning || (row.state === 3 ? downloadText(row.lastReasonText) : '');
    card.meter.hidden = ![0, 4, 6].includes(row.state);
    if (!card.meter.hidden) {
      card.meter.setAttribute('aria-label', name + ' 下载进度');
      card.meter.setAttribute('aria-valuetext', [label, card.percent.textContent, amount].filter(Boolean).join(' · '));
      if (value === null) card.meter.removeAttribute('aria-valuenow');
      else card.meter.setAttribute('aria-valuenow', String(value));
      const width = value !== null && row.received >= 0 && row.total > 0
          ? Math.min(100, row.received * 100 / row.total) : value ?? 0;
      card.fill.setAttribute('width', width + '%');
    }
    const actions = row.actions ?? (row.state === 1 && row.path && !row.fileExternallyRemoved &&
        !row.isDangerous && !row.isInsecure ? ['reveal'] : []);
    const signature = row.state + ':' + actions.join();
    if (card.signature === signature) return;
    card.signature = signature;
    const focused = card.actions.contains(document.activeElement);
    card.actions.replaceChildren();
    for (const action of actions) {
      const text = action === 'discard' && (row.state === 5 || row.state === 6) ? '删除' :
          action === 'keep' && row.decision === 'scan' ? '不扫描并保留' : buttons[action];
      const button = element('button', text);
      button.type = 'button';
      button.dataset.action = action;
      button.addEventListener('click', event => act(card, action, event));
      card.actions.append(button);
    }
    if (focused) card.actions.firstElementChild?.focus({preventScroll: true});
  }

  function dateFor(row) {
    const date = dateFromChromium(row.time);
    return Number.isFinite(date.getTime()) ? date : null;
  }
  function section(row) {
    if ([5, 7, 8, 9].includes(row.state)) return '需要处理';
    if ([0, 4, 6].includes(row.state)) return '进行中';
    const date = dateFor(row);
    return date ? dateFormat.format(date) : '更早的下载';
  }

  return function renderDownloads(data, append) {
    const {rows, changed, error} = data;
    undo.hidden = !data.canUndo || error;
    content.setAttribute('aria-busy', 'false');
    if (decision && (error || !rows.some(row =>
        row.id === decision.id && row.decision === decision.decision &&
        row.warning === decision.warning && row.fileName === decision.fileName &&
        row.path === decision.path && row.url === decision.url))) closeDecision();
    if (error) {
      const retry = element('button', '重新加载');
      retry.type = 'button';
      retry.addEventListener('click', () => location.reload());
      status.replaceChildren(element('span', '无法读取下载记录'), retry);
      folder.disabled = true;
      content.replaceChildren();
      cards.clear();
      return;
    }
    status.textContent = '';
    // A progress notification should not replace buttons, steal focus or
    // restart the unknown-length animation on every network tick.
    if (changed != null && cards.has(changed)) {
      const row = rows.find(item => item.id === changed);
      const card = cards.get(changed);
      if (row && section(row) === card.section) {
        update(card, row, dateFor(row));
        return;
      }
    }
    const next = append ? new Map(cards) : new Map();
    for (const row of rows) {
      const key = row.id ?? JSON.stringify([row.path, row.time, row.url]);
      const card = cards.get(key) ?? buildCard();
      update(card, row, dateFor(row));
      card.section = section(row);
      next.set(key, card);
    }
    cards = next;
    const focused = content.contains(document.activeElement) ? document.activeElement : null;
    const groups = new Map([['需要处理', []], ['进行中', []]]);
    for (const card of cards.values()) {
      if (!groups.has(card.section)) groups.set(card.section, []);
      groups.get(card.section).push(card.node);
    }
    const fragment = document.createDocumentFragment();
    for (const [title, items] of groups) {
      if (!items.length) continue;
      const group = element('section', '', 'record-group');
      const list = element('ul');
      list.append(...items);
      group.append(element('h2', title), list);
      fragment.append(group);
    }
    if (!cards.size) status.textContent = input.value.trim() ? '没有匹配的下载记录' : '暂无下载记录';
    content.replaceChildren(fragment);
    if (focused?.isConnected) focused.focus({preventScroll: true});
  };
}
