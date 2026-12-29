import {PageCallbackRouter, PageHandler} from 'chrome://resources/cr_components/history/history.mojom-webui.js';
import {startLibrary} from './library.js';

const handler = PageHandler.getRemote();
const router = new PageCallbackRouter();
handler.setPage(router.$.bindNewPipeAndPassRemote());
let onMessage;
startLibrary({
  addEventListener(type, listener) {
    if (type === 'message') onMessage = listener;
  },
  async postMessage({browserLibrary, query, page, id}) {
    if (browserLibrary !== 'history') return;
    try {
      const {results} = await (page
        ? handler.queryHistoryContinuation()
        : handler.queryHistory(query, 50, null, true, true, []));
      onMessage?.({data: {
        id,
        rows: results.value.map(row => ({
          url: row.url,
          title: row.title,
          time: (row.time + 11644473600000) * 1000,
        })),
        hasMore: results.info?.finished === false,
      }});
    } catch {
      onMessage?.({data: {id, rows: [], hasMore: false}});
    }
  },
});
