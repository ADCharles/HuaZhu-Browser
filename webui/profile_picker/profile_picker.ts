import {addWebUiListener, sendWithPromise} from 'chrome://resources/js/cr.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';

interface Profile {
  profilePath: string;
  localProfileName: string;
  userName: string;
  needsSignin: boolean;
  avatarIcon: string;
}

const title = document.querySelector<HTMLHeadingElement>('#title')!;
const profiles = document.querySelector<HTMLUListElement>('#profiles')!;
const actions = document.querySelector<HTMLElement>('#actions')!;
const status = document.querySelector<HTMLElement>('#status')!;
const dialog = document.querySelector<HTMLDialogElement>('#dialog')!;
const dialogTitle = document.querySelector<HTMLHeadingElement>('#dialog-title')!;
const dialogBody = document.querySelector<HTMLElement>('#dialog-body')!;
const dialogActions = document.querySelector<HTMLFormElement>('#dialog-actions')!;

const flag = (name: string) => loadTimeData.getBoolean(name);
const restricted = flag('isGlicVersion');
const signinRequired = flag('isForceSigninEnabled');
let guestAllowed = flag('isGuestModeEnabled');
let profileList: Profile[] = [];
let activeRequest = false;
let draggedIndex: number|null = null;
let removal: {path: string, ready: boolean, cancelled: boolean}|null = null;

function button(label: string, run: () => void): HTMLButtonElement {
  const element = document.createElement('button');
  element.type = 'button';
  element.textContent = label;
  element.addEventListener('click', run);
  return element;
}

function request(command: string, args: unknown[] = []) {
  if (activeRequest) {
    return;
  }
  activeRequest = true;
  for (const element of document.querySelectorAll<HTMLButtonElement>('main button')) {
    element.disabled = true;
  }
  status.textContent = '正在打开…';
  chrome.send(command, args);
}

function restoreControls() {
  activeRequest = false;
  for (const element of document.querySelectorAll<HTMLButtonElement>('main button')) {
    element.disabled = false;
  }
  status.textContent = '';
}

function confirm(
    heading: string, message: string, confirmLabel = '确定',
    confirmAction?: () => void) {
  dialogTitle.textContent = heading;
  dialogBody.textContent = message;
  dialogActions.replaceChildren();
  if (confirmAction) {
    dialogActions.append(button('取消', () => dialog.close()));
  }
  dialogActions.append(button(confirmLabel, () => {
    dialog.close(confirmAction ? 'confirm' : '');
    confirmAction?.();
  }));
  if (!dialog.open) {
    dialog.showModal();
  }
}

function removeProfile(profile: Profile) {
  if (removal) {
    return;
  }
  const pending = {path: profile.profilePath, ready: false, cancelled: false};
  removal = pending;
  dialog.returnValue = '';
  dialog.addEventListener('close', () => {
    if (dialog.returnValue === 'confirm') {
      return;
    }
    pending.cancelled = true;
    if (pending.ready) {
      removal = null;
      chrome.send('closeProfileStatistics');
    }
  }, {once: true});
  confirm('删除浏览器资料', '正在读取本机数据…', '删除', () => {
    removal = null;
    chrome.send('removeProfile', [pending.path]);
  });
  const removeButton = dialogActions.lastElementChild as HTMLButtonElement;
  removeButton.disabled = true;
  chrome.send('getProfileStatistics', [pending.path]);
}

addWebUiListener('profile-statistics-received', (result: {
  profilePath: string,
  statistics: Record<string, number>,
}) => {
  if (!removal || removal.path !== result.profilePath) {
    return;
  }
  removal.ready = true;
  if (removal.cancelled) {
    removal = null;
    chrome.send('closeProfileStatistics');
    return;
  }
  const labels = Object.entries({
    BrowsingHistory: '历史记录',
    Bookmarks: '书签',
    Passwords: '密码',
    Autofill: '自动填充',
  });
  const statistics = labels
      .filter(([key]) => key in result.statistics)
      .map(([key, label]) => label + ' ' + result.statistics[key]);
  dialogBody.textContent = '将删除这份资料在本机的数据。' +
      (statistics.length ? ' ' + statistics.join('、') : '');
  const removeButton = dialogActions.lastElementChild as HTMLButtonElement;
  removeButton.disabled = false;
});

function profileItem(profile: Profile, index: number): HTMLLIElement {
  const row = document.createElement('li');
  row.className = 'profile';
  const select = button('', () => {
    request('launchSelectedProfile', [profile.profilePath]);
  });
  select.className = 'profile-choice';
  const avatar = document.createElement('img');
  avatar.width = 35;
  avatar.height = 35;
  avatar.alt = '';
  avatar.src = profile.avatarIcon;
  const name = document.createElement('span');
  name.textContent = profile.localProfileName;
  const detail = document.createElement('small');
  detail.textContent = profile.needsSignin ? '需要登录' : profile.userName;
  if (detail.textContent) {
    name.append(detail);
  }
  select.append(avatar, name);
  row.append(select);
  if (!restricted) {
    row.append(button('设置', () => {
      request('openManageProfileSettingsSubPage', [profile.profilePath]);
    }), button('删除', () => removeProfile(profile)));
  }
  if (!restricted && flag('profilesReorderingEnabled')) {
    row.draggable = true;
    row.addEventListener('dragstart', () => draggedIndex = index);
    row.addEventListener('dragend', () => draggedIndex = null);
    row.addEventListener('dragover', event => {
      if (draggedIndex !== null) {
        event.preventDefault();
      }
    });
    row.addEventListener('drop', event => {
      event.preventDefault();
      if (draggedIndex !== null && draggedIndex !== index) {
        const [moved] = profileList.splice(draggedIndex, 1);
        if (moved) {
          profileList.splice(index, 0, moved);
          chrome.send('updateProfileOrder', [draggedIndex, index]);
          renderProfiles();
        }
      }
      draggedIndex = null;
    });
  }
  return row;
}

function renderProfiles() {
  title.textContent = '选择浏览器资料';
  profiles.replaceChildren(...profileList.map(profileItem));
  status.textContent = profileList.length ? '' : '暂无浏览器资料';
  actions.replaceChildren();
  if (guestAllowed) {
    actions.append(button('访客浏览', () => request('launchGuestProfile')));
  }
  if (flag('isProfileCreationAllowed')) {
    actions.append(button('新建资料', () => location.assign('/new-profile')));
  }
  if (flag('isAskOnStartupAllowed')) {
    const label = document.createElement('label');
    const checkbox = document.createElement('input');
    checkbox.type = 'checkbox';
    checkbox.checked = flag('askOnStartup');
    checkbox.addEventListener('change', () => {
      loadTimeData.overrideValues({askOnStartup: checkbox.checked});
      chrome.send('askOnStartupChanged', [checkbox.checked]);
    });
    label.append(checkbox, '启动时询问');
    actions.append(label);
  }
  if (activeRequest) {
    for (const element of document.querySelectorAll<HTMLButtonElement>('main button')) {
      element.disabled = true;
    }
    status.textContent = '正在打开…';
  }
}

addWebUiListener('reset-picker-buttons', restoreControls);
addWebUiListener('load-signin-finished', (success: boolean) => {
  if (!success) {
    restoreControls();
  }
});
addWebUiListener(
    'display-signin-error-dialog',
    (heading: string, message: string, profilePath: string) => {
      restoreControls();
      if (profilePath) {
        confirm(heading, message, '重新登录', () => {
          request('launchSelectedProfile', [profilePath]);
        });
      } else {
        confirm(heading, message);
      }
    });
addWebUiListener('profiles-list-changed', (list: Profile[]) => {
  profileList = list;
  if (!isSubpage) {
    renderProfiles();
  }
});
addWebUiListener('profile-removed', (path: string) => {
  profileList = profileList.filter(profile => profile.profilePath !== path);
  if (!isSubpage) {
    renderProfiles();
  }
});
addWebUiListener('guest-mode-availability-updated', (enabled: boolean) => {
  guestAllowed = enabled;
  if (!isSubpage) {
    renderProfiles();
  }
});

const currentPage = location.pathname.replace(/\/$/, '');
const isSubpage = currentPage === '/profile-switch' || currentPage === '/new-profile';

if (currentPage === '/profile-switch') {
  title.textContent = '切换浏览器资料';
  const path = new URLSearchParams(location.search).get('profileSwitchPath');
  actions.append(button('取消', () => chrome.send('cancelProfileSwitch')));
  if (path) {
    void sendWithPromise<Profile>('getProfileState', path).then(profile => {
      status.textContent = profile.localProfileName;
      actions.append(button('切换', () => {
        request('confirmProfileSwitch', [profile.profilePath]);
      }));
    }).catch(() => {
      status.textContent = '找不到要切换的浏览器资料。';
    });
  } else {
    status.textContent = '找不到要切换的浏览器资料。';
  }
} else if (currentPage === '/new-profile') {
  title.textContent = '新建浏览器资料';
  actions.append(button('返回', () => location.assign('/')));
  if (flag('isProfileCreationAllowed')) {
    if (flag('isBrowserSigninAllowed') && flag('signInProfileCreationFlowSupported')) {
      actions.append(button('登录', () => request('selectNewAccount', [null])));
    }
    if (!signinRequired) {
      actions.append(button('创建本地资料', () => request('continueWithoutAccount', [null])));
    } else if (flag('isBrowserSigninAllowed')) {
      request('selectNewAccount', [null]);
    }
  }
} else {
  chrome.send('mainViewInitialize');
}
