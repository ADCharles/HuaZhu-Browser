export function normalizeProxy(value) {
  return value.trim().split(/[\n,]+/).map(raw => {
    const text = raw.trim();
    const url = new URL(text.includes('://') ? text : 'http://' + text);
    if (!['http:', 'https:', 'socks4:', 'socks5:'].includes(url.protocol) ||
        !url.hostname || url.username || url.password ||
        (url.pathname && url.pathname !== '/') || /[\s,;=?#@\\]/.test(text) ||
        url.port === '0') {
      throw new Error('无效的代理地址');
    }
    return url.protocol + '//' + url.host;
  }).join(',');
}

export function startSettings(bridge) {
  const fields = [...document.querySelectorAll('select[name], input[name], textarea[name]')];
  const sections = [...document.querySelectorAll('#settings section')];
  const status = document.querySelector('#status');
  const cookieDialog = document.querySelector('#cookie-confirm');
  const clearCookies = document.querySelector('#clear-cookies');
  const search = document.querySelector('#search');
  const nav = document.querySelector('.section-nav');
  const proxyMode = document.querySelector('[name="proxyMode"]');
  const proxyAddress = document.querySelector('#proxy-address');
  const proxyServer = document.querySelector('#proxy-server');
  let proxyAvailable = false;
  const route = location.pathname.replace(/^\/+|\/+$/g, '');
  const routeSection = {
    privacy: 'privacy', help: 'about', search: 'search-engine', languages: 'language',
    'content/siteDetails': 'privacy',
    content: 'privacy',
  }[route];
  const scheme = matchMedia('(prefers-color-scheme: dark)');
  const applyTheme = () => { document.documentElement.dataset.theme = scheme.matches ? 'dark' : 'light'; };
  applyTheme();
  scheme.addEventListener('change', applyTheme);
  const bypass = document.querySelector('#proxy-bypass');
  function renderProxy() {
    proxyAddress.hidden = proxyMode.value !== 'fixed_servers';
    proxyServer.placeholder = 'https://proxy.example.com:443';
  }

  function enableFields(enabled) {
    for (const field of fields) field.disabled = !enabled;
    clearCookies.disabled = !enabled;
    proxyAddress.querySelector('button').disabled = !enabled;
  }

  enableFields(false);
  bridge.addEventListener('message', ({data}) => {
    if (data?.error) {
      delete document.body.dataset.saving;
      status.textContent = '暂时无法读取设置，请刷新后重试。';
      return;
    }
    if (data?.settings) {
      const engine = document.querySelector('#engine-picker');
      engine.replaceChildren(...data.settings.engines.map(item =>
        new Option(item.name, item.id)));
      proxyAvailable = typeof data.settings.proxyMode === 'string';
      nav.querySelector('a[href="#proxy"]').hidden = !proxyAvailable;
      for (const field of fields) {
        if (field.type === 'checkbox') field.checked = data.settings[field.name] === true;
        else field.value = data.settings[field.name] ?? '';
      }
      renderProxy();
      enableFields(true);
      engine.disabled = engine.options.length < 2;
      for (const field of fields) {
        if (data.settings.locked.includes(field.name)) field.disabled = true;
      }
      proxyAddress.querySelector('button').disabled = proxyMode.disabled;
      delete document.body.dataset.saving;
      renderSections();
      status.textContent = data.ok ? '' : '保存失败，请检查设置后重试。';
    }
    if (typeof data?.cookiesCleared === 'boolean') {
      clearCookies.disabled = false;
      status.textContent = data.cookiesCleared ? '已清除网站 Cookie。' : '清除失败，请重试。';
    }
  });
  function saveSettings(values) {
    document.body.dataset.saving = '';
    enableFields(false);
    bridge.postMessage({browserLibrary: 'saveSettings', values});
  }
  for (const field of fields) {
    if (field === proxyServer || field === bypass) continue;
    field.addEventListener('change', () => {
      if (field === proxyMode) {
        renderProxy();
        if (!proxyAddress.hidden) {
          proxyServer.focus();
          return;
        }
      }
      saveSettings({[field.name]: field.type === 'checkbox' ? field.checked : field.value});
    });
  }
  proxyAddress.addEventListener('submit', event => {
    event.preventDefault();
    try {
      const proxyServerValue = normalizeProxy(proxyServer.value);
      saveSettings({proxyMode: 'fixed_servers', proxyServer: proxyServerValue,
        proxyBypass: bypass.value.trim().replace(/\s*[,;]\s*/g, ';')});
    } catch {
      status.textContent = '请检查代理协议、主机名和端口。';
      proxyServer.focus();
    }
  });
  function renderSections() {
    const sectionId = location.hash.slice(1) || routeSection;
    const category = sections.some(section => section.id === sectionId) ? sectionId : 'all';
    const term = search.value.trim().toLocaleLowerCase();
    document.body.dataset.view = term ? 'search' : category;
    for (const link of nav.querySelectorAll('a')) {
      if (!term && link.hash === '#' + category) link.setAttribute('aria-current', 'location');
      else link.removeAttribute('aria-current');
    }
    for (const section of sections) {
      section.hidden = (section.id === 'proxy' && !proxyAvailable) || (term
        ? !section.textContent.toLocaleLowerCase().includes(term)
        : category !== 'all' && category !== section.id);
    }
    document.querySelector('#empty').hidden = sections.some((section) => !section.hidden);
  }
  document.querySelector('#about').addEventListener('click', event => {
    const link = event.target.closest('a[href]');
    if (!link || event.ctrlKey || event.metaKey || event.shiftKey) return;
    history.replaceState({...history.state, aboutReturn: {
      href: link.getAttribute('href'), top: link.getBoundingClientRect().top,
      query: search.value, y: window.scrollY,
    }}, '');
  });
  window.addEventListener('pageshow', () => {
    const saved = history.state?.aboutReturn;
    if (!saved) return;
    search.value = saved.query;
    renderSections();
    const link = [...document.querySelectorAll('#about a')].find(
        item => item.getAttribute('href') === saved.href);
    requestAnimationFrame(() => {
      link?.focus({preventScroll: true});
      window.scrollTo(0, link ? window.scrollY + link.getBoundingClientRect().top - saved.top : saved.y);
    });
  });
  search.addEventListener('input', renderSections);
  window.addEventListener('hashchange', renderSections);
  nav.addEventListener('click', (event) => {
    const link = event.target.closest('a');
    if (!link) return;
    event.preventDefault();
    search.value = '';
    history.replaceState({...history.state, aboutReturn: null}, '', link.hash);
    renderSections();
    window.scrollTo(0, 0);
  });
  clearCookies.addEventListener('click', () => {
    cookieDialog.returnValue = '';
    cookieDialog.showModal();
  });
  cookieDialog.addEventListener('close', () => {
    if (cookieDialog.returnValue !== 'clear') return;
    clearCookies.disabled = true;
    bridge.postMessage({browserLibrary: 'clearCookies'});
  });
  renderSections();
  bridge.postMessage({browserLibrary: 'readSettings'});
}
