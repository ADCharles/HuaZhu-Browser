import {startExtensions} from './huazhu_extensions_page.js';

const colorScheme = matchMedia('(prefers-color-scheme: dark)');
const updateTheme = () => {
  document.documentElement.dataset.theme = colorScheme.matches ? 'dark' : 'light';
};
updateTheme();
colorScheme.addEventListener('change', updateTheme);

const api = chrome.developerPrivate;
let packFlags = 0;
let receive;
let pendingCommand = false;
let refreshTimer;
let optionsDialog;
function showOptionsFromUrl(extensions) {
  const id = new URLSearchParams(location.search).get('options');
  const extension = id && extensions.find(item =>
    item.id === id && item.state === 'ENABLED' && item.optionsPage && !item.optionsPage.openInTab);
  if (!extension || optionsDialog) return;
  const dialog = document.createElement('dialog');
  dialog.className = 'extension-options';
  dialog.setAttribute('aria-label', extension.name);

  const title = document.createElement('h2');
  title.textContent = extension.name;
  const guest = document.createElement('extensionoptions');
  guest.setAttribute('extension', id);
  guest.addEventListener('close', () => dialog.close());
  guest.addEventListener('preferredsizechanged', ({width, height}) => {
    guest.style.width = `${width}px`;
    guest.style.height = `${height}px`;
  });

  const actions = document.createElement('form');
  actions.method = 'dialog';
  actions.className = 'dialog-actions';
  const close = document.createElement('button');
  close.textContent = '关闭';
  actions.append(close);
  dialog.append(title, guest, actions);
  dialog.addEventListener('close', () => {
    dialog.remove();
    optionsDialog = undefined;
    const url = new URL(location.href);
    if (url.searchParams.get('options') === id) {
      url.searchParams.delete('options');
      history.replaceState(history.state, '', url);
    }
  }, {once: true});
  optionsDialog = dialog;
  document.body.append(dialog);
  dialog.showModal();
}

function refreshSoon() {
  clearTimeout(refreshTimer);
  refreshTimer = setTimeout(() => {
    if (!pendingCommand) void refresh();
  }, 50);
}

async function refresh(request, result = {}) {
  try {
    const [extensions, profile] = await Promise.all([
      api.getExtensionsInfo({includeDisabled: true, includeTerminated: true}),
      api.getProfileConfiguration(),

    ]);
    receive({
      request,
      ...result,

      developerMode: profile.inDeveloperMode,
      developerModeLocked: profile.isDeveloperModeControlledByPolicy,
      canLoadUnpacked: profile.canLoadUnpacked,
      items: extensions.map(item => ({
        id: item.id,
        name: item.name,
        description: item.description,
        version: item.version,
        icon: item.iconUrl,
        permissions: item.permissions.simplePermissions.flatMap(p => [p.message, ...p.submessages]),
        hostAccess: item.permissions.runtimeHostPermissions?.hostAccess,
        allowedSites: item.permissions.runtimeHostPermissions?.hosts.filter(h => h.granted).map(h => h.host) ?? [],
        hosts: item.permissions.runtimeHostPermissions?.hosts.map(h => h.host) ?? [],
        fileAccess: item.fileAccess,
        incognitoAccess: item.incognitoAccess,

        enabled: item.state === 'ENABLED',
        unpacked: item.location === 'UNPACKED',
        locked: !item.userMayModify || item.mustRemainInstalled,
        hasOptions: Boolean(item.optionsPage),
      })),
    });
    showOptionsFromUrl(extensions);
  } catch (error) {
    receive({request, error: error.message ?? String(error)});
  }
}

async function dispatch({action, request, extension, enabled, directory, key, overwrite, url}) {
  pendingCommand = true;
  let result = {};

  try {
    switch (action) {
      case 'developerMode':
        await api.updateProfileConfiguration({inDeveloperMode: enabled});
        break;
      case 'addSite':
        await api.addHostPermission(extension, url);
        await api.updateExtensionConfiguration({extensionId: extension, hostAccess:'ON_SPECIFIC_SITES'});
        break;
      case 'removeSite':
        await api.removeHostPermission(extension, url);
        break;
      case 'hostAccess':
        await api.updateExtensionConfiguration({extensionId: extension, hostAccess: enabled});
        break;
      case 'fileAccess':
      case 'incognitoAccess':
        await api.updateExtensionConfiguration({extensionId: extension, [action]: enabled});
        break;
      case 'enable':
        await chrome.management.setEnabled(extension, enabled);
        break;
      case 'remove':
        await chrome.management.uninstall(extension, {showConfirmDialog: true});
        break;
      case 'reload': {
        const error = await api.reload(extension, {failQuietly: true});
        if (error) throw new Error(error.error);
        break;
      }
      case 'options':
        await api.showOptions(extension);
        break;
      case 'loadDirectory': {
        const error = await api.loadUnpacked({failQuietly: true});
        if (error) throw new Error(error.error);
        break;
      }
      case 'pickPackDirectory':
        result = {field: 'directory', pickedPath: await api.choosePath('FOLDER', 'LOAD')};
        break;
      case 'pickPackKey':
        result = {field: 'key', pickedPath: await api.choosePath('FILE', 'PEM')};
        break;
      case 'pack': {
        const packed = await api.packDirectory(directory, key, overwrite ? packFlags : 0);
        packFlags = packed.override_flags;
        result = {packStatus: packed.status.toLowerCase(), message: packed.message};
        break;
      }
    }
  } catch (error) {
    const message = error.message ?? String(error);
    if (!['File selection was canceled.', 'User cancelled uninstall.',
           'User canceled uninstall.'].includes(message)) {
      result = {error: message};
    }
  } finally {
    try {
      await refresh(request, result);
    } finally {
      pendingCommand = false;
    }
  }
}

startExtensions(dispatch, handler => { receive = handler; });
api.onItemStateChanged.addListener(refreshSoon);
api.onProfileStateChanged.addListener(refreshSoon);
