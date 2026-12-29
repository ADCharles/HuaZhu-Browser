import {PageCallbackRouter, PageHandlerFactory, PageHandlerRemote, State} from './downloads.mojom-webui.js';
import {startLibrary} from './library.js';

const handler = new PageHandlerRemote();
const router = new PageCallbackRouter();
let onMessage;
let request;
const entries = [];
let hasMore = false;

export function canReveal(row) {
  return row?.state === State.kComplete && !row.fileExternallyRemoved &&
      !row.isDangerous && !row.isInsecure && Boolean(row.filePath);
}

function publish() {
  if (!request) return;
  onMessage?.({data: {
    id: request.id,
    append: false,
    rows: entries.map(row => ({
      id: row.id,
      url: row.url,
      canReveal: canReveal(row),
      path: row.filePath,
      time: (row.started * 1000 + 11644473600000) * 1000,
      state: row.state === State.kComplete ? 1 :
        row.state === State.kCancelled ? 2 :
        row.state === State.kInterrupted ? 3 :
        row.state === State.kPaused ? 4 :
        row.state === State.kInProgress ? 0 : 5,
      received: row.percent >= 0 ? Number(row.total) * row.percent / 100 : -1,
    })),
    hasMore,
  }});
}
router.clearAll.addListener(() => {
  hasMore = false;
  entries.splice(0);
  publish();
});
router.insertItems.addListener((index, rows) => {
  hasMore = rows.length > 0;
  entries.splice(index, 0, ...rows);
  publish();
});
router.updateItem.addListener((index, row) => {
  entries[index] = row;
  publish();
});
router.removeItem.addListener(index => {
  entries.splice(index, 1);
  publish();
});
PageHandlerFactory.getRemote().createPageHandler(
    router.$.bindNewPipeAndPassRemote(), handler.$.bindNewPipeAndPassReceiver());

startLibrary({
  addEventListener(type, listener) {
    if (type === 'message') onMessage = listener;
  },
  postMessage(message) {
    if (message.browserLibrary === 'reveal') {
      const entry = entries.find(row => row.id === message.id);
      if (canReveal(entry))
        handler.show(entry.id);
    } else if (message.browserLibrary === 'downloads') {
      request = message;
      handler.getDownloads(message.query ? [message.query] : []);
    }
  },
});
