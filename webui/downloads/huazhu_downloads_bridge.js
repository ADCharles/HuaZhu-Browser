import * as downloads from './downloads.mojom-webui.js';
import {startLibrary} from './library.js';

const {PageCallbackRouter, PageHandlerFactory, PageHandlerRemote, State, DangerType} = downloads;
const handler = new PageHandlerRemote();
const router = new PageCallbackRouter();
const entries = [];
const chunkSize = 20; // DownloadsListTracker::chunk_size_
let onMessage;
let request;
let queued;
let waiting = false;
let resetting = false;
let hasMore = false;
let disconnected = false;
let confirmation;
let removing;
let canUndo = false;

const blockedReasons = {
  kBlockedPasswordProtected: '加密文件无法完成安全扫描',
  kBlockedTooLarge: '文件超过允许扫描的大小',
  kBlockedScanFailed: '安全扫描失败，下载已被阻止',
  kSensitiveContentBlock: '文件含有受限制的敏感内容',
  kForcedSaveToGdrive: '组织要求将文件保存至指定的云端位置',
  kForcedSaveToOnedrive: '组织要求将文件保存至指定的云端位置',
};
const warnings = {
  kDangerousFile: '此类文件可能会损害设备',
  kUncommonContent: '很少有人下载此文件，无法确认它是否安全',
  kDeepScannedFailed: '未能完成此文件的安全扫描',
  kSensitiveContentWarning: '此文件可能含有敏感信息',
};
const severe = {
  kDangerousUrl: '下载链接已被标记为危险',
  kDangerousContent: '此文件可能含有恶意软件',
  kCookieTheft: '此文件可能窃取登录信息并危及账号安全',
  kDangerousHost: '此文件来自危险网站',
  kPotentiallyUnwanted: '此文件可能安装不需要的软件或更改设备设置',
  kDeepScannedOpenedDangerous: '安全扫描发现此文件存在危险',
};

const dangerNames = new Map(Object.entries(DangerType ?? {})
    .filter(([name]) => name.startsWith('k'))
    .map(([name, value]) => [value, name]));
function dangerName(row) {
  return dangerNames.get(row.dangerType);
}

function restriction(row) {
  const type = dangerName(row);
  if (blockedReasons[type]) return blockedReasons[type];
  if (row.isReviewable) return '此文件需要组织审核，无法直接保留';
  if (row.state === State.kPromptForLocalPasswordScanning ||
      (row.state === State.kPromptForScanning &&
       (row.requiresPassword || row.isEncryptedArchive || row.isTopLevelEncryptedArchive))) {
    return '加密文件需要密码才能完成安全扫描';
  }
  if (row.state === State.kPromptForScanning && row.canDeepScan === false) {
    return '此文件无法启动安全扫描';
  }
  return '';
}

export function canReveal(row) {
  return row?.state === State.kComplete && !row.fileExternallyRemoved &&
      !row.isDangerous && !row.isInsecure && !restriction(row) && Boolean(row.filePath);
}

function describe(row) {
  const type = dangerName(row);
  const blocked = restriction(row);
  if (blocked) return {state: 5, warning: blocked, actions: ['discard']};
  if (row.state === State.kAsyncScanning || type === 'kAsyncLocalPasswordScanning' ||
      type === 'kAsyncScanning') {
    return {state: 6, actions: ['discard']};
  }
  if (row.state === State.kPromptForScanning) {
    return {
      state: 7, warning: '请扫描此文件，确认是否含有恶意软件',
      decision: row.canBypassDeepScan === false ? null : 'scan',
      actions: row.canBypassDeepScan === false ? ['scan', 'discard'] : ['scan', 'discard', 'keep'],
    };
  }
  if (row.state === State.kInsecure ||
      (row.state === State.kDangerous && row.isInsecure)) {
    return {state: 8, warning: '连接不安全，文件在传输中可能被篡改',
            decision: 'suspicious', actions: ['discard', 'keep']};
  }
  if (row.state === State.kDangerous && (warnings[type] || severe[type])) {
    return {state: 9, warning: severe[type] || warnings[type],
            decision: severe[type] ? 'dangerous' : 'suspicious', actions: ['discard', 'keep']};
  }
  if (row.isDangerous || row.isInsecure || row.state === State.kDangerous) {
    return {state: 5, warning: '安全限制阻止了此下载', actions: ['discard']};
  }
  switch (row.state) {
    case State.kInProgress:
      return {state: 0, actions: ['pause', 'cancel']};
    case State.kPaused:
      return {state: 4, actions: row.resume ? ['resume', 'cancel'] : ['cancel']};
    case State.kComplete:
      return {state: 1, actions: canReveal(row) ? ['open', 'reveal', 'remove'] : ['remove']};
    case State.kCancelled:
      return {state: 2, actions: row.retry ? ['retry', 'remove'] : ['remove']};
    case State.kInterrupted:
      return {state: 3, actions: row.resume ? ['resume', 'remove'] :
        row.retry ? ['retry', 'remove'] : ['remove']};
    default:
      return {state: 5, warning: '无法确认此下载的状态', actions: ['discard']};
  }
}

function entry(row) {
  const total = Number(row.total ?? -1);
  // Mojo uses -1 for an unknown length and -2 when progress is not applicable.
  // Its integer percentage cannot recover the actual number of received bytes.
  const received = Number(row.receivedBytes ?? row.received ??
      (row.state === State.kComplete ? total : -1));
  return {
    id: row.id,
    url: typeof row.url === 'string' ? row.url : row.url?.url,
    path: row.filePath,
    fileName: row.fileName,
    time: (row.started * 1000 + 11644473600000) * 1000,
    total, received, percent: row.percent,
    receivedBytes: row.receivedBytes?.toString(),
    progressStatusText: row.progressStatusText,
    lastReasonText: row.lastReasonText,
    fileExternallyRemoved: row.fileExternallyRemoved,
    canReveal: canReveal(row),
    ...describe(row),
  };
}

function cancelConfirmation() {
  if (confirmation?.decision === 'dangerous' && !disconnected) {
    handler.recordCancelBypassWarningDialog(confirmation.id);
  }
  confirmation = null;
}

function publish(changed) {
  if (!request || waiting) return;
  if (confirmation && !entries.includes(confirmation)) cancelConfirmation();
  onMessage?.({data: {
    id: request.id, append: false, rows: entries.slice(), hasMore,
    changed, canUndo, error: disconnected,
  }});
}

function load(message) {
  if (waiting) {
    queued = message;
    return;
  }
  cancelConfirmation();
  const same = request?.query === message.query;
  resetting = Boolean(request) && !same;
  request = message;
  if (disconnected || (same && !message.page)) {
    publish();
    return;
  }
  waiting = true;
  handler.getDownloads(message.query ? [message.query] : []);
}

router.clearAll.addListener(() => {
  resetting = false;
  hasMore = false;
  removing = null;
  canUndo = false;
  entries.length = 0;
  publish();
});
router.insertItems.addListener((index, rows) => {
  if (resetting) return;
  // A live insertion at the head is not a reply to a pending next-page request.
  const reply = waiting && index === entries.length;
  entries.splice(index, 0, ...rows.map(entry));
  if (reply) {
    waiting = false;
    hasMore = rows.length >= chunkSize;
    if (queued) {
      const next = queued;
      queued = null;
      load(next);
      return;
    }
  }
  publish();
});
router.updateItem.addListener((index, row) => {
  if (resetting || entries[index]?.id !== row.id) return;
  const previous = entries[index];
  const next = entry(row);
  entries[index] = next;
  if (confirmation === previous && previous.decision === next.decision &&
      previous.warning === next.warning && previous.path === next.path &&
      previous.url === next.url && previous.fileName === next.fileName) {
    confirmation = next;
  }
  publish(next.id);
});
router.removeItem.addListener(index => {
  if (resetting || !entries[index]) return;
  const [removed] = entries.splice(index, 1);
  if (removed.id === removing && removed.actions.includes('remove')) {
    canUndo = true;
    removing = null;
  }
  publish();
});
handler.onConnectionError?.addListener(() => {
  disconnected = true;
  waiting = false;
  hasMore = false;
  cancelConfirmation();
  request = queued ?? request;
  publish();
});
PageHandlerFactory.getRemote().createPageHandler(
    router.$.bindNewPipeAndPassRemote(), handler.$.bindNewPipeAndPassReceiver());

function activate(action, id, event) {
  if (disconnected || resetting) return false;
  if (action === 'folder') return handler.openDownloadsFolderRequiringGesture();
  if (action === 'undo' && canUndo) {
    canUndo = false;
    handler.undo();
    publish();
    return;
  }
  const row = entries.find(item => item.id === id);
  if (!row) return false;
  if (action === 'cancelKeep') {
    if (confirmation?.id === id) cancelConfirmation();
    return;
  }
  if (!row.actions.includes(action === 'beginKeep' ? 'keep' : action)) return false;
  if (['beginKeep', 'keep', 'discard', 'scan'].includes(action) &&
      (!event?.isTrusted || !navigator.userActivation?.isActive)) return false;
  switch (action) {
    case 'beginKeep':
      if (!row.decision || confirmation) return false;
      if (row.decision === 'dangerous') handler.recordOpenBypassWarningDialog(id);
      confirmation = row;
      return true;
    case 'keep':
      if (row !== confirmation) return false;
      confirmation = null;
      if (row.decision === 'dangerous') return handler.saveDangerousFromDialogRequiringGesture(id);
      if (row.decision === 'suspicious') return handler.saveSuspiciousRequiringGesture(id);
      if (row.decision === 'scan') return handler.bypassDeepScanRequiringGesture(id);
      return false;
    case 'discard':
      canUndo = false;
      removing = null;
      return handler.discardDangerous(id);
    case 'scan': return handler.deepScan(id);
    case 'open': return handler.openFileRequiringGesture(id);
    case 'reveal': return handler.show(id);
    case 'pause': return handler.pause(id);
    case 'resume': return handler.resume(id);
    case 'retry': return handler.retryDownload(id);
    case 'cancel': return handler.cancel(id);
    case 'remove':
      removing = id;
      return handler.remove(id);
  }
}

startLibrary({
  canOpenFolder: true,
  addEventListener(type, listener) {
    if (type === 'message') onMessage = listener;
  },
  postMessage(message, event) {
    if (message.browserLibrary === 'downloads') return load(message);
    return activate(message.browserLibrary, message.id, event);
  },
});
