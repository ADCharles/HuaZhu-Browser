// eslint-disable-next-line no-restricted-imports -- These WebUI handlers use chrome.send.
import {sendWithPromise} from 'chrome://resources/js/cr.js';
import {startSettings} from './huazhu_settings_page.js';

const api = chrome.settingsPrivate;
const prefs = {
  language: 'intl.accept_languages',
  savePasswords: 'credentials_enable_service',
  autoSignIn: 'credentials_enable_autosignin',
  appearance: 'browser.theme.color_scheme2',
  proxy: 'proxy',
};

async function readSettings() {
  const entries = Object.entries(prefs);
  const values = await Promise.all(entries.map(([, key]) => api.getPref(key)));
  const result = Object.fromEntries(entries.map(([name], index) => [name, values[index]?.value]));
  result.locked = entries.filter(([, key], i) =>
    !values[i] || values[i].enforcement === 'ENFORCED').flatMap(([name]) =>
      name === 'proxy' ? ['proxyMode', 'proxyServer', 'proxyBypass'] : [name]);
  const {defaults, actives} = await sendWithPromise('getSearchEnginesList');
  result.engines = [...defaults, ...actives].filter(item => item.default || item.canBeDefault);
  result.engine = result.engines.find(item => item.default)?.id;
  const language = result.language?.split(',')[0] ?? '';
  result.language = /^zh-(tw|hk|mo)$/i.test(language) ? 'zh-TW' :
      /^zh/i.test(language) ? 'zh-CN' : 'en-US';
  result.proxyMode = result.proxy?.mode ?? 'system';
  if (!['system', 'direct', 'fixed_servers'].includes(result.proxyMode)) {
    result.proxyMode = undefined;
  }
  result.proxyServer = (result.proxy?.server ?? '').split(',').join('\n');
  result.proxyBypass = result.proxy?.bypass_list ?? '';
  return result;
}

async function saveSettings(values) {
  const updates = [];
  for (const [name, value] of Object.entries(values)) {
    if (name === 'language') {
      updates.push(api.setPref('intl.selected_languages', value));
    } else if (name === 'engine') {
      const {defaults, actives} = await sendWithPromise('getSearchEnginesList');
      if (![...defaults, ...actives].some(item => item.id === value && item.canBeDefault)) {
        return false;
      }
      chrome.send('setDefaultSearchEngine', [value, 1, null]);
    } else if (name === 'appearance') {
      if (!['0', '1', '2'].includes(value)) return false;
      updates.push(api.setPref(prefs.appearance, Number(value)));
    } else if (name === 'proxyMode') {
      const proxy = {mode: value};
      if (value === 'fixed_servers') {
        proxy.server = values.proxyServer;
        proxy.bypass_list = values.proxyBypass;
      }
      updates.push(api.setPref(prefs.proxy, proxy));
    } else if (name !== 'proxyServer' && Object.hasOwn(prefs, name)) {
      updates.push(api.setPref(prefs[name], value));
    }
  }
  return (await Promise.all(updates)).every(Boolean);
}

async function showSitePermissions() {
  const raw = new URLSearchParams(location.search).get('site');
  if (!raw || !location.pathname.startsWith('/content/siteDetails')) return;
  const url = new URL(raw);
  if (!['https:', 'http:', 'chrome-extension:'].includes(url.protocol) || !url.host) return;
  const origin = url.protocol + '//' + url.host;
  const card = document.querySelector('#site-permissions');
  const heading = document.createElement('h3');
  heading.textContent = '网站权限 · ' + origin;
  card.replaceChildren(heading);
  card.hidden = false;
  const labels = {'location':'位置', 'media-stream-camera':'摄像头',
    'media-stream-mic':'麦克风', 'notifications':'通知', 'clipboard':'剪贴板', 'sound':'声音'};
  const types = Object.keys(labels);
  const read = () => sendWithPromise('getOriginPermissions', origin, types);
  const permissions = await read();
  for (const [index, type] of types.entries()) {
    const row = document.createElement('label');
    row.className = 'setting-row';
    row.textContent = labels[type];
    const picker = document.createElement('select');
    picker.className = 'settings-picker';
    const sync = entry => {
      const names = {allow:'允许', block:'禁止', ask:'询问'};
      const current = names[entry.setting] || entry.setting;
      picker.replaceChildren(new Option(entry.source === 'default' ?
          '默认（' + current + '）' : '默认', 'default'),
          new Option('允许','allow'), new Option('禁止','block'));
      if (entry.setting === 'ask') picker.add(new Option('询问','ask'));
      picker.value = entry.source === 'default' ? 'default' : entry.setting;
      picker.disabled = !['default','preference','embargo'].includes(entry.source);
    };
    sync(permissions[index]);
    picker.onchange = async () => {
      picker.disabled = true;
      chrome.send('setOriginPermissions', [origin, type, picker.value]);
      sync((await read())[index]);
    };
    row.append(picker);
    card.append(row);
  }
}
void showSitePermissions().catch(() => {
  document.querySelector('#site-permissions').textContent = '无法读取网站权限，请重新打开此页面。';
});

let onMessage;
startSettings({
  addEventListener(type, listener) {
    if (type === 'message') onMessage = listener;
  },
  async postMessage({browserLibrary, values}) {
    if (browserLibrary === 'clearCookies') {
      try {
        await sendWithPromise('initializeClearBrowsingData');
        await sendWithPromise('clearBrowsingData', ['browser.clear_data.cookies'], 4);
        onMessage?.({data: {cookiesCleared: true}});
      } catch {
        onMessage?.({data: {cookiesCleared: false}});
      }
      return;
    }
    let ok = true;
    if (browserLibrary === 'saveSettings') {
      try {
        ok = await saveSettings(values);
      } catch {
        ok = false;
      }
    }
    try {
      const settings = await readSettings();
      onMessage?.({data: {settings, ok}});
    } catch {
      onMessage?.({data: {error: true}});
    }
  },
});
