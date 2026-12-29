import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {test} from 'node:test';
import {runInNewContext} from 'node:vm';

const read = path => readFileSync(new URL('../webui/' + path, import.meta.url), 'utf8');
const html = read('downloads/huazhu_downloads.html');
const bridge = read('downloads/huazhu_downloads_bridge.js');
const library = read('shared/library.js');

const State = {
  kInProgress: 0, kCancelled: 1, kComplete: 2, kPaused: 3, kDangerous: 4,
  kInterrupted: 5, kInsecure: 6, kAsyncScanning: 7, kPromptForScanning: 8,
  kPromptForLocalPasswordScanning: 9,
};
const DangerType = {
  kNoApplicableDangerType: 0, kDangerousFile: 1, kDangerousContent: 3,
  kBlockedPasswordProtected: 10, kBlockedTooLarge: 11, kSensitiveContentBlock: 13,
  kBlockedScanFailed: 17, kForcedSaveToGdrive: 18,
};
const file = {
  id: '42', started: 1700000000, url: {url: 'https://example.org/a'},
  fileName: '资料.pdf', filePath: 'D:\\files\\资料.pdf', state: State.kInProgress,
  receivedBytes: 1536n, total: 4096n, percent: 37,
};

// The real page and bridge run together. Only the DOM and generated Mojo
// endpoints are local doubles, so no download, browser profile or file opens.
function mount() {
  const calls = [];
  const events = {};
  const activation = {isActive: true};
  let active;
  let timer;
  class Element {
    constructor() {
      this.children = [];
      this.handlers = {};
      this.attributes = {};
      this.dataset = {};
      this.textContent = '';
      this.value = '';
    }
    append(...children) { this.children.push(...children); }
    replaceChildren(...children) { this.children = children; }
    addEventListener(type, fn) { this.handlers[type] = fn; }
    setAttribute(key, value) { this.attributes[key] = value; }
    removeAttribute(key) { delete this.attributes[key]; }
    get firstElementChild() { return this.children[0]; }
    contains(node) { return node === this || this.children.some(child => child.contains(node)); }
    focus() { active = this; }
    click(isTrusted = true) {
      if (!this.disabled) this.handlers.click({isTrusted});
    }
    showModal() { this.open = true; }
    close() { this.open = false; }
    cloneNode() {
      const card = new Element();
      const parts = new Map();
      card.querySelector = name => {
        if (!parts.has(name)) {
          assert.ok(html.includes(name.startsWith('.') ? 'class="' + name.slice(1) + '"' : '<' + name),
                    'missing template element ' + name);
          parts.set(name, new Element());
          card.append(parts.get(name));
        }
        return parts.get(name);
      };
      return card;
    }
  }
  const nodes = new Map();
  const get = name => {
    if (name === '#history-end') return null;
    if (!nodes.has(name)) {
      if (name.startsWith('#')) assert.ok(html.includes('id="' + name.slice(1) + '"'), name);
      nodes.set(name, new Element());
    }
    return nodes.get(name);
  };
  const document = {
    documentElement: new Element(), querySelector: get, createElement: () => new Element(),
    createDocumentFragment: () => new Element(), get activeElement() { return active; },
  };
  get('#download-card').content = {firstElementChild: new Element()};
  get('#more').parentElement = new Element();
  const pipe = {bindNewPipeAndPassRemote() {}, bindNewPipeAndPassReceiver() {}};
  const router = {$: pipe};
  for (const name of ['clearAll', 'insertItems', 'updateItem', 'removeItem']) {
    router[name] = {addListener(fn) { events[name] = fn; }};
  }
  const handler = {$: pipe, onConnectionError: {addListener(fn) { events.disconnect = fn; }}};
  for (const method of ['getDownloads', 'show', 'openFileRequiringGesture',
       'openDownloadsFolderRequiringGesture', 'pause', 'resume', 'retryDownload', 'cancel',
       'remove', 'undo', 'discardDangerous', 'saveSuspiciousRequiringGesture',
       'recordOpenBypassWarningDialog', 'recordCancelBypassWarningDialog',
       'saveDangerousFromDialogRequiringGesture', 'deepScan', 'bypassDeepScanRequiringGesture']) {
    handler[method] = id => { calls.push([method, Array.isArray(id) ? [...id] : id]); };
  }
  const downloads = {
    State, DangerType,
    PageHandlerRemote: class {constructor() {return handler;}},
    PageCallbackRouter: class {constructor() {return router;}},
    PageHandlerFactory: {getRemote: () => ({createPageHandler() {}})},
  };
  const code = library + '\n' + bridge.replace(/^import .*$/gm, '');
  runInNewContext(code.replace(/^export /gm, ''), {
    document, window: {}, downloads, navigator: {userActivation: activation}, crypto, URL,
    location: new URL('chrome://downloads/'),
    matchMedia: () => ({matches: false, addEventListener() {}}),
    clearTimeout() {}, setTimeout(fn) { timer = fn; },
  });
  assert.deepEqual(calls.shift(), ['getDownloads', []]);
  const cards = () => get('#records').firstElementChild.children.flatMap(
      group => group.children[1].children);
  const field = (part, index = 0) => cards()[index].querySelector('.download-' + part);
  const button = (name, index) => field('actions', index).children.find(b => b.dataset.action === name);
  const update = (change, index = 0) => events.updateItem(index, {...file, ...change});
  function search(value) {
    get('input').value = value;
    get('input').handlers.input();
    timer();
  }
  return {get, cards, field, button, update, search, calls, events, activation, document};
}

test('真实字节优先，进度推送保留节点和焦点，未知长度与旧接口正确回退', () => {
  const ui = mount();
  ui.events.insertItems(0, [{...file, progressStatusText: '2 MB/s - 1 KB / 4 KB, 剩余 3 秒'}]);
  const meter = ui.field('meter');
  const pause = ui.button('pause');
  assert.equal(meter.attributes['aria-valuenow'], '37');
  assert.equal(ui.cards()[0].querySelector('rect').attributes.width, '37.5%');
  assert.equal(ui.field('amount').textContent, '1.5 KB / 4 KB');
  assert.match(ui.field('speed').textContent, /2 MB\/s/);
  assert.match(ui.field('meta').textContent, /example\.org/);
  pause.focus();
  ui.update({receivedBytes: 2048n, percent: 37});
  assert.equal(ui.button('pause'), pause);
  assert.equal(ui.document.activeElement, pause);
  assert.equal(meter.attributes['aria-valuenow'], '50');
  ui.update({receivedBytes: 4096n, percent: -1, total: 0n});
  assert.equal(meter.hidden, false);
  assert.equal(meter.attributes['aria-valuenow'], undefined);
  assert.equal(ui.field('amount').textContent, '已下载 4 KB');
  ui.update({receivedBytes: 9007199254740993n, percent: -1, total: -1n});
  assert.equal(ui.field('amount').title, '9007199254740993 字节');
  assert.equal(ui.field('percent').textContent, '');
  ui.update({receivedBytes: undefined, percent: -1, total: -1n, progressStatusText: '120 KB/s - 9 MB'});
  assert.equal(ui.field('amount').textContent, '120 KB/s - 9 MB');
  ui.update({receivedBytes: undefined, percent: 5, progressStatusText: '500 B/s - 225 B / 4 KB'});
  assert.match(ui.field('amount').textContent, /225 B/);
  assert.equal(ui.field('percent').textContent, '5%');
});

test('暂停、恢复、取消、中断重试和完成均按最新状态及 ID 操作', () => {
  const ui = mount();
  ui.events.insertItems(0, [file, {...file, id: '43', state: State.kComplete}]);
  const pause = ui.button('pause');
  pause.click();
  ui.update({state: State.kPaused, resume: true});
  assert.equal(ui.field('state').textContent, '已暂停');
  assert.equal(ui.field('meter').attributes['aria-valuenow'], '37');
  pause.click();
  ui.button('resume').click();
  ui.button('cancel').click();
  ui.update({state: State.kCancelled, retry: true});
  assert.equal(ui.field('meter').hidden, true);
  ui.button('retry').click();
  ui.update({state: State.kInterrupted, lastReasonText: '网络中断', resume: true});
  assert.equal(ui.field('warning').textContent, '网络中断');
  assert.equal(ui.button('retry'), undefined);
  ui.button('resume').click();
  ui.update({state: State.kInterrupted, retry: true, lastReasonText: 'chrome://downloads/'});
  assert.equal(ui.field('warning').textContent, '');
  ui.button('retry').click();
  ui.update({id: '43', state: State.kComplete, receivedBytes: 4096n, percent: -2}, 1);
  const reveal = ui.button('reveal', 1);
  ui.button('open', 1).click();
  reveal.click();
  assert.equal(ui.field('amount', 1).textContent, '4 KB');
  ui.update({id: '43', state: State.kComplete, fileExternallyRemoved: true}, 1);
  reveal.click();
  assert.equal(ui.button('open', 1), undefined);
  assert.equal(ui.field('state', 1).textContent, '文件已移除');
  ui.button('remove', 1).click();
  assert.deepEqual(ui.calls, [
    ['pause', '42'], ['resume', '42'], ['cancel', '42'], ['retryDownload', '42'],
    ['resume', '42'], ['retryDownload', '42'], ['openFileRequiringGesture', '43'],
    ['show', '43'], ['remove', '43'],
  ]);
});

test('下载目录走手势接口，只有实际移除普通记录后才可撤销', () => {
  const ui = mount();
  ui.events.insertItems(0, [{...file, state: State.kComplete}]);
  ui.get('#downloads-folder').click();
  ui.button('remove').click();
  assert.equal(ui.get('#undo-removal').hidden, true);
  ui.events.removeItem(0);
  assert.equal(ui.get('#undo-removal').hidden, false);
  ui.get('#undo-removal').click();
  assert.equal(ui.get('#undo-removal').hidden, true);
  assert.deepEqual(ui.calls, [
    ['openDownloadsFolderRequiringGesture', undefined], ['remove', '42'], ['undo', undefined],
  ]);
  ui.events.insertItems(0, [{...file, state: State.kInsecure}]);
  ui.button('discard').click();
  ui.events.removeItem(0);
  assert.equal(ui.get('#undo-removal').hidden, true);
});

test('需要安全决策的文件只能在真实激活下逐次确认，风险变化使旧确认失效', () => {
  const ui = mount();
  const danger = {state: State.kDangerous, dangerType: DangerType.kDangerousContent, isDangerous: true};
  ui.events.insertItems(0, [{...file, ...danger}]);
  const dialog = ui.get('#keep-dialog');
  assert.equal(ui.button('open'), undefined);
  ui.button('keep').click(false);
  ui.activation.isActive = false;
  ui.button('keep').click();
  ui.button('discard').click();
  assert.deepEqual(ui.calls, []);
  ui.activation.isActive = true;
  ui.button('keep').click();
  assert.equal(dialog.open, true);
  ui.get('#keep-confirm').click(false);
  ui.get('#keep-back').click();
  assert.deepEqual(ui.calls, [['recordOpenBypassWarningDialog', '42'], ['recordCancelBypassWarningDialog', '42']]);
  ui.button('keep').click();
  ui.update({...danger, receivedBytes: 2048n});
  ui.get('#keep-confirm').click();
  assert.deepEqual(ui.calls.at(-1), ['saveDangerousFromDialogRequiringGesture', '42']);
  ui.button('keep').click();
  ui.update({state: State.kInsecure, isInsecure: true});
  assert.equal(dialog.open, false);
  ui.get('#keep-confirm').click();
  assert.deepEqual(ui.calls.at(-1), ['recordCancelBypassWarningDialog', '42']);
  ui.button('keep').click();
  ui.get('#keep-confirm').click();
  assert.deepEqual(ui.calls.at(-1), ['saveSuspiciousRequiringGesture', '42']);
  ui.update({...danger, dangerType: DangerType.kDangerousFile});
  ui.button('discard').click();
  assert.deepEqual(ui.calls.at(-1), ['discardDangerous', '42']);
});

test('扫描须由用户启动，受限、密码、组织审核和未知风险没有放行入口', () => {
  const ui = mount();
  ui.events.insertItems(0, [{...file, state: State.kPromptForScanning}]);
  assert.deepEqual(ui.calls, []);
  ui.button('scan').click();
  ui.button('keep').click();
  assert.equal(ui.calls.length, 1);
  ui.get('#keep-confirm').click();
  assert.deepEqual(ui.calls, [['deepScan', '42'], ['bypassDeepScanRequiringGesture', '42']]);
  ui.update({state: State.kPromptForScanning, canBypassDeepScan: false});
  assert.equal(ui.button('keep'), undefined);
  ui.update({state: State.kAsyncScanning});
  assert.equal(ui.field('meter').hidden, false);
  assert.equal(ui.field('meter').attributes['aria-valuenow'], undefined);
  assert.equal(ui.button('keep'), undefined);
  for (const change of [
    {state: State.kPromptForLocalPasswordScanning},
    {state: State.kPromptForScanning, requiresPassword: true},
    {state: State.kPromptForScanning, isTopLevelEncryptedArchive: true},
    {state: State.kDangerous, dangerType: DangerType.kDangerousContent, isReviewable: true},
    ...[10, 11, 13, 17, 18, 99].map(dangerType => ({state: State.kDangerous, dangerType})),
  ]) {
    ui.update(change);
    assert.equal(ui.field('actions').children.length, 1);
    assert.equal(ui.button('discard').textContent, '删除');
    assert.ok(ui.field('warning').textContent);
  }
  assert.equal(ui.calls.length, 2);
});

test('加载更多时插入新任务，快速搜索只呈现最新查询，断开不伪装为空列表', () => {
  const ui = mount();
  ui.events.insertItems(0, Array.from({length: 20}, (_, i) => ({...file, id: String(i)})));
  ui.get('#more').click();
  ui.events.insertItems(0, [file]);
  assert.equal(ui.get('#more').disabled, true);
  ui.events.insertItems(21, [{...file, id: '21'}]);
  assert.equal(ui.cards().length, 22);
  assert.equal(ui.get('#more').parentElement.hidden, true);
  ui.search('a');
  ui.search('b');
  ui.events.clearAll();
  ui.events.insertItems(0, [{...file, fileName: 'old'}]);
  assert.deepEqual(ui.calls.at(-1), ['getDownloads', ['b']]);
  ui.events.clearAll();
  ui.events.insertItems(0, [{...file, fileName: '最新文件', url: 'chrome://downloads/'}]);
  assert.equal(ui.cards().length, 1);
  assert.equal(ui.field('name').textContent, '最新文件');
  assert.doesNotMatch(ui.field('meta').textContent, /chrome/i);
  ui.events.removeItem(0);
  assert.match(ui.get('#download-status').textContent, /没有匹配/);
  ui.events.disconnect();
  assert.equal(ui.get('#download-status').children[0].textContent, '无法读取下载记录');
});
