export function startExtensions(dispatch, onReply) {
  const search = document.querySelector('#search');
  const developer = document.querySelector('#developer');
  const items = document.querySelector('#items');
  const notice = document.querySelector('#notice');
  const card = document.querySelector('#card');
  const details = document.querySelector('#details');
  const pack = document.querySelector('#pack-dialog');
  const packDirectory = document.querySelector('#pack-directory');
  const packKey = document.querySelector('#pack-key');
  const packStatus = document.querySelector('#pack-status');
  const packSubmit = pack.querySelector('[value=pack]');
  let entries = [];
  let request = 0;
  let overwrite = false;

  function send(action, fields = {}) {
    void dispatch({action, request: ++request, ...fields});
  }

  function route() {
    const id = new URLSearchParams(location.search).get('id') || location.hash.slice(1);
    const item = entries.find(entry => entry.id === id);
    details.hidden = !item;
    document.querySelector('main').hidden = Boolean(item);
    document.querySelector('.page-header').hidden = Boolean(item);
    (item ? details : document.querySelector('main')).prepend(notice);
    document.title = item ? item.name + ' · 扩展程序' : '扩展程序';
    if (item) showDetails(item);
  }
  function navigate(id) {
    const url = new URL(location.href);
    url.hash = '';
    if (id && url.searchParams.get('id') === id) return;
    if (id) url.searchParams.set('id', id);
    else url.searchParams.delete('id');
    history.pushState({fromList:!!id}, '', url);
    route();
    window.scrollTo(0, 0);
  }
  details.querySelector('.back').onclick = () =>
      history.state?.fromList ? history.back() : navigate(null);
  window.addEventListener('popstate', route);
  window.addEventListener('hashchange', route);
  function showDetails(item) {
    const logo = details.querySelector('img');
    logo.hidden = !item.icon?.startsWith('data:image/');
    if (!logo.hidden) logo.src = item.icon;
    const uninstall = details.querySelector('.uninstall');
    uninstall.hidden = item.locked;
    uninstall.onclick = () => send('remove', {extension:item.id});
    details.querySelector('h2').textContent = item.name;
    details.querySelector('.details-version').textContent = item.version ? '版本 ' + item.version : '';
    details.querySelector('.description').textContent = item.description || '';
    details.querySelector('.source').textContent = item.id || '';
    details.dataset.extension = item.id;
    const controls = details.querySelector('.access-controls');
    controls.replaceChildren();
    {
      for (const [key, label] of [['enable', '启用扩展程序'], ['incognitoAccess', '允许在无痕窗口中运行'], ['fileAccess', '允许访问文件网址']]) {
        const access = key === 'enable' ? {isEnabled:true, isActive:item.enabled} : item[key];
        if (!access || (key !== 'enable' && !item.enabled)) continue;
        const row = document.createElement('label');
        row.className = 'toolbar-pin';
        const input = document.createElement('input');
        input.type = 'checkbox';
        input.setAttribute('role', 'switch');
        input.checked = access.isActive;
        input.disabled = item.locked || !access.isEnabled;
        input.onchange = () => {
          input.disabled = true;
          send(key, {extension:item.id, enabled:input.checked});
        };
        row.append(label, input);
        controls.append(row);
      }
      if (item.hostAccess && item.enabled) {
        const group = document.createElement('fieldset');
        const title = document.createElement('legend');
        title.textContent = '网站访问权限';
        group.append(title);
        for (const [value, name] of [['ON_CLICK','点击扩展图标时'],['ON_SPECIFIC_SITES','仅限指定网站'],['ON_ALL_SITES','扩展请求的所有网站']]) {

          const label = document.createElement('label');
          const radio = document.createElement('input');
          radio.type = 'radio';
          radio.name = 'site-access';
          radio.checked = item.hostAccess === value;
          radio.disabled = item.locked;
          radio.onchange = () => {
            if (value === 'ON_SPECIFIC_SITES' && item.hostAccess !== value) {
              group.querySelector('.site-entry').hidden = false;
              group.querySelector('input[type=url]').focus();
              return;
            }
            group.disabled = true;
            send('hostAccess', {extension:item.id, enabled:value});
          };
          label.append(radio, name);
          group.append(label);
        }
        const editor = document.createElement('div');
        editor.className = 'site-entry';
        editor.hidden = item.hostAccess !== 'ON_SPECIFIC_SITES';
        const field = document.createElement('input');
        field.type = 'url';
        field.placeholder = 'https://example.com';
        field.setAttribute('aria-label', '网站地址');
        const add = document.createElement('button');
        add.textContent = '添加网站';
        add.onclick = () => {
          try {
            const url = new URL(field.value.trim());
            if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password ||
                url.port || url.pathname !== '/' || url.search || url.hash) throw new Error();
            send('addSite', {extension:item.id, url:url.origin + '/*'});
          } catch {
            field.setCustomValidity('请输入以 http:// 或 https:// 开头的网站域名');
            field.reportValidity();
          }
        };
        field.oninput = () => field.setCustomValidity('');
        field.onkeydown = event => { if (event.key === 'Enter') add.click(); };
        editor.append(field, add);
        for (const host of item.allowedSites ?? []) {
          const site = document.createElement('div');
          const revoke = document.createElement('button');
          revoke.textContent = '移除';
          revoke.onclick = () => send('removeSite', {extension:item.id, url:host});
          site.append(host, revoke);
          editor.append(site);
        }
        group.append(editor);
        if (item.locked) group.disabled = true;
        controls.append(group);
      }
      for (const [label, list] of [['权限', item.permissions], ['请求访问的网站', item.hosts]]) {
        if (!list?.length) continue;
        const group = document.createElement('details');
        const title = document.createElement('summary');
        title.textContent = label;
        group.append(title);
        for (const text of list) {
          const line = document.createElement('p');
          line.textContent = text;
          group.append(line);
        }
        controls.append(group);
      }
    }
    const options = details.querySelector('.options');
    options.hidden = !item.hasOptions || !item.enabled;
    options.onclick = () => {
      send('options', {extension: item.id});
    };

  }

  function render() {
    const query = search.value.trim().toLocaleLowerCase();
    const matching = entries.filter(item =>
      [item.name, item.description, item.id].some(text => text?.toLocaleLowerCase().includes(query)));
    const cards = matching.map(item => {
      const node = card.content.firstElementChild.cloneNode(true);
      const icon = node.querySelector('.extension-icon');
      icon.hidden = !item.icon?.startsWith('data:image/');
      if (!icon.hidden) icon.src = item.icon;
      node.querySelector('h2').textContent = item.name;
      node.querySelector('.version').textContent = item.version || '';
      node.querySelector('.extension-description').textContent = item.description || '';
      const id = node.querySelector('.extension-id');
      id.hidden = !developer.checked || !item.id;
      id.textContent = item.id ? 'ID：' + item.id : '';
      node.querySelector('.details-button').onclick = () => navigate(item.id);
      const removeButton = node.querySelector('.remove');
      removeButton.hidden = item.locked;
      removeButton.onclick = () => {
        removeButton.disabled = true;
        send('remove', {extension:item.id});
      };
      const toggle = node.querySelector('.enabled');
      toggle.disabled = Boolean(item.locked);
      toggle.checked = Boolean(item.enabled);
      toggle.setAttribute('aria-label', item.name);
      toggle.onchange = () => {
        toggle.disabled = true;
        send('enable', {extension:item.id, enabled:toggle.checked});
      };
      const reload = node.querySelector('.reload');
      reload.hidden = !developer.checked || !item.unpacked || item.locked;
      reload.onclick = () => send('reload', {extension:item.id});
      return node;
    });
    items.replaceChildren(...cards);
    document.querySelector('.empty').hidden = matching.length !== 0;
  }

  const receive = data => {
    if (data.request && data.request !== request) return;
    if (data.pickedPath && pack.open) {
      (data.field === 'key' ? packKey : packDirectory).value = data.pickedPath;
      resetPackStatus();
    }
    if (pack.open && (data.packStatus || (packSubmit.disabled && data.error))) {
      packSubmit.disabled = false;
      if (data.packStatus === 'success') pack.close();
      else {
        overwrite = data.packStatus === 'warning';
        packStatus.textContent = data.message || data.error;
        packStatus.hidden = false;
        packSubmit.textContent = overwrite ? '覆盖并打包' : '打包';
        return;
      }
    }
    for (const button of items.querySelectorAll('.remove:disabled')) button.disabled = false;
    notice.textContent = data.error || data.message || '';
    notice.hidden = !notice.textContent;
    if (data.items) {
      entries = data.items;
      developer.checked = Boolean(data.developerMode);
      developer.disabled = Boolean(data.developerModeLocked);
      document.querySelector('#load').hidden = !developer.checked || data.canLoadUnpacked === false;
      document.querySelector('#pack').hidden = !developer.checked;
      render();
      route();
    }
  };

  search.addEventListener('input', render);
  developer.addEventListener('change', () => send('developerMode', {enabled:developer.checked}));
  document.querySelector('#load').onclick = () => send('loadDirectory');
  function resetPackStatus() {
    overwrite = false;
    packStatus.hidden = true;
    packSubmit.textContent = '打包';
  }
  document.querySelector('#pack').onclick = () => {
    pack.querySelector('form').reset();
    packSubmit.disabled = false;
    resetPackStatus();
    pack.showModal();
  };
  document.querySelector('#choose-directory').onclick = () => send('pickPackDirectory');
  document.querySelector('#choose-key').onclick = () => send('pickPackKey');
  packDirectory.oninput = packKey.oninput = resetPackStatus;
  pack.querySelector('form').addEventListener('submit', event => {
    if (event.submitter?.value !== 'pack') return;
    event.preventDefault();
    packSubmit.disabled = true;
    send('pack', {directory:packDirectory.value, key:packKey.value, overwrite});
  });
  onReply(receive);
  send('list');
}
