import {strict as assert} from 'node:assert';
import {registerHooks} from 'node:module';
import {test} from 'node:test';
import {dateFromChromium, size, urlFor} from '../webui/shared/library.js';
import {normalizeProxy} from '../webui/settings/huazhu_settings_page.js';

// Only the browser-provided parts of the modules are replaced.
const stubs = {
  'chrome://resources/cr_components/most_visited/most_visited.mojom-webui.js':
    'export const browserProxyFactory = {getInstance: () => globalThis.visited};',
  './library.js':
    'export function startLibrary(bridge) {globalThis.library = bridge;}',
  './downloads.mojom-webui.js':
    'export const State = globalThis.states;' +
    'export class PageCallbackRouter {constructor() {return globalThis.router;}}' +
    'export class PageHandlerRemote {constructor() {return globalThis.downloads;}}' +
    'export const PageHandlerFactory = {getRemote: () => ({createPageHandler() {}})};',
  'chrome://resources/cr_components/history/history.mojom-webui.js':
    'export const PageHandler = {getRemote: () => globalThis.historyHandler};' +
    'export class PageCallbackRouter {constructor() {return globalThis.router;}}',
};

registerHooks({
  resolve(specifier, context, next) {
    if (Object.hasOwn(stubs, specifier)) {
      return {url: 'data:text/javascript,' + encodeURIComponent(stubs[specifier]),
              shortCircuit: true};
    }
    return next(specifier, context);
  },
});

test('时间以 Chromium 微秒为单位，文件大小按 1024 换算', () => {
  assert.equal(dateFromChromium(11644473600000000).getTime(), 0);
  assert.equal(dateFromChromium(11644473600005000).getTime(), 5);
  assert.equal(size(-1), '');
  assert.equal(size(0), '0 B');
  assert.equal(size(1536), '1.5 KB');
  assert.equal(size(2 ** 30), '1 GB');
});

test('历史链接保留网页地址，忽略内部地址、异常地址和用户信息', () => {
  assert.equal(urlFor('https://example.org/a?b=1').search, '?b=1');
  for (const url of ['chrome://settings/', 'data:,ok', 'https://reader@example.org/', '///']) {
    assert.equal(urlFor(url), null);
  }
});

test('手动代理支持多行和 IPv6，并校验协议、端口和路径', () => {
  assert.equal(normalizeProxy(' example.org:8080\nsocks5://[::1]:1080'),
               'http://example.org:8080,socks5://[::1]:1080');
  for (const input of ['', 'example.org:0', 'example.org:65536', 'file://example.org',
                       'https://reader@example.org', 'example.org/a', 'example.org?q=1']) {
    assert.throws(() => normalizeProxy(input));
  }
});

const nav = {
  dataset: {}, matches: () => false,
  replaceChildren(...items) { this.items = items; },
};
globalThis.document = {
  querySelector: () => nav,
  addEventListener() {},
  createElement: () => ({
    dataset: {}, classList: {add() {}}, setAttribute() {},
    append(...children) { this.children = children; },
    querySelector() { return this.children[0]; },
  }),
};
globalThis.devicePixelRatio = 1;
globalThis.Image = class { async decode() {} };
let render;
globalThis.visited = {
  handler: {updateMostVisitedInfo() {}},
  callbackRouter: {setMostVisitedInfo: {addListener(fn) { render = fn; }}},
};
const {selectSites, visitUrl} = await import('../webui/new_tab/huazhu_new_tab.js');

test('新标签页过滤登录链接、查询磁贴和同源重复项', () => {
  for (const url of ['/signin', '/%6Cogin/start', '/?code=', '/?session=', '/%ff']) {
    assert.equal(visitUrl('https://example.org' + url), null);
  }
  const sites = selectSites([
    {url: 'https://example.org/first#anchor', title: 'First'},
    {url: 'https://example.org/next'},
    {url: 'https://example.net/', isQueryTile: true},
    ...Array.from({length: 10}, (_, i) => ({url: 'https://' + i + '.example.org'})),
  ]);
  assert.equal(sites.length, 8);
  assert.equal(sites[0].url.href, 'https://example.org/first');
  assert.equal(sites[1].title, '0.example.org');
});

test('后到的图标不会覆盖较新的隐藏状态', async () => {
  const tiles = [{url: 'https://example.org/'}];
  const pending = render({tiles, visible: true});
  await render({tiles, visible: false});
  await pending;
  assert.deepEqual(nav.items, []);
  await render({tiles, visible: true});
  assert.equal(nav.items[0].href, tiles[0].url);
});

const pipe = {bindNewPipeAndPassRemote() {}, bindNewPipeAndPassReceiver() {}};
const events = {};
globalThis.router = {$: pipe};
for (const name of ['clearAll', 'insertItems', 'updateItem', 'removeItem']) {
  router[name] = {addListener(fn) { events[name] = fn; }};
}
globalThis.states = {kComplete: 2, kInProgress: 1, kPaused: 3};
const actions = [];
globalThis.downloads = {
  $: pipe, getDownloads: query => actions.push(query), show: id => actions.push(id),
};
const {canReveal} = await import('../webui/downloads/huazhu_downloads_bridge.js');
const downloadBridge = globalThis.library;
const file = {url: 'https://example.org/file', filePath: 'example.txt',
              state: states.kComplete, started: 5, percent: 100, total: 123};

test('仅定位已完成且仍存在的安全文件', () => {
  assert.equal(canReveal(file), true);
  assert.equal(canReveal(undefined), false);
  for (const change of [{isInsecure: true}, {isDangerous: true}, {fileExternallyRemoved: true},
                        {state: states.kInProgress}, {filePath: ''}]) {
    assert.equal(canReveal({...file, ...change}), false);
  }
});

test('同名下载按记录 ID 定位，状态变化后重新校验', () => {
  let current;
  downloadBridge.addEventListener('message', event => { current = event.data; });
  downloadBridge.postMessage({browserLibrary: 'downloads', query: 'file', id: 7});
  events.insertItems(0, [{...file, id: '1'}, {...file, id: '2'}]);
  assert.equal(current.id, 7);
  assert.equal(current.rows[1].url, file.url);
  assert.equal(current.rows[1].received, 123);
  assert.equal(dateFromChromium(current.rows[1].time).getTime(), 5000);
  const show = () => downloadBridge.postMessage({browserLibrary: 'reveal', id: '2'});
  show();
  events.updateItem(1, {...file, id: '2', fileExternallyRemoved: true});
  show();
  events.removeItem(1);
  show();
  events.insertItems(1, []);
  assert.equal(current.hasMore, false);
  events.clearAll();
  assert.deepEqual(current.rows, []);
  assert.deepEqual(actions, [['file'], '2']);
});

test('历史记录分页保留请求 ID，异常时结束加载', async () => {
  const calls = [];
  globalThis.historyHandler = {
    setPage() {},
    queryHistory(query, count) {
      calls.push([query, count]);
      return {results: {value: [{url: 'https://example.org/', time: 42}],
                        info: {finished: false}}};
    },
    queryHistoryContinuation() {
      calls.push('next');
      return {results: {value: [], info: {finished: true}}};
    },
  };
  await import('../webui/history/huazhu_history_bridge.js');
  const bridge = globalThis.library;
  let current;
  bridge.addEventListener('message', event => { current = event.data; });
  const history = {browserLibrary: 'history', query: 'example', page: 0, id: 21};
  await bridge.postMessage(history);
  assert.equal(current.id, 21);
  assert.equal(current.hasMore, true);
  assert.equal(dateFromChromium(current.rows[0].time).getTime(), 42);
  await bridge.postMessage({...history, page: 1, id: 22});
  assert.deepEqual(current, {id: 22, rows: [], hasMore: false});
  assert.deepEqual(calls, [['example', 50], 'next']);
  historyHandler.queryHistory = () => { throw new Error(); };
  await bridge.postMessage(history);
  assert.deepEqual(current, {id: 21, rows: [], hasMore: false});
});
