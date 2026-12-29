#include "browser_toolbar.h"
#include "browser_address.h"
#include "download_activity.h"

#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/single_thread_task_runner.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/autocomplete/autocomplete_classifier_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/extensions/extensions_container.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/toolbar/toolbar_action_view_model.h"
#include "chrome/browser/ui/toolbar/toolbar_actions_model.h"
#include "chrome/browser/ui/view_ids.h"
#include "components/omnibox/browser/autocomplete_classifier.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/url_constants.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/base/page_transition_types.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/view_utils.h"
#include "ui/views/widget/widget.h"
#include "url/gurl.h"

namespace huazhu {
namespace {

constexpr int kFirstItem = 100000;

constexpr std::string_view kPagePrefix = "huazhu://";

constexpr std::u16string_view InternalTitle(std::string_view host) {
  if (host == "newtab" || host == "new-tab-page" ||
      host == "new-tab-page-third-party") {
    return u"新标签页";
  }
  if (host == "settings") return u"设置";
  if (host == "history") return u"历史记录";
  if (host == "downloads") return u"下载记录";
  if (host == "extensions") return u"扩展程序";
  if (host == "bookmarks") return u"书签管理器";
  return {};
}

bool IsPrivateScheme(const GURL& url) {
  return url.SchemeIs(content::kChromeUIScheme) ||
         url.scheme().starts_with("chrome-") || url.SchemeIs("devtools");
}

GURL InternalPage(std::string_view input) {
  if (!base::StartsWith(input, kPagePrefix, base::CompareCase::INSENSITIVE_ASCII)) {
    return {};
  }
  auto normalized = std::string(kPagePrefix);
  normalized.append(input.substr(kPagePrefix.size()));
  return GURL(BrowserNavigationAddress(normalized));
}

std::u16string DisplayAddress(const GURL& url) {
  if (!url.is_valid()) return {};
  if (IsPrivateScheme(url)) {
    if (InternalTitle(url.host()) == u"新标签页") return {};
    return base::UTF8ToUTF16(BrowserDisplayAddress(url.spec()));
  }
  if (url.SchemeIs(content::kViewSourceScheme)) {
    const GURL inner(url.GetContent());
    return inner.SchemeIsHTTPOrHTTPS() ? u"view-source:" + DisplayAddress(inner)
                                       : std::u16string();
  }
  GURL::Replacements clean;
  clean.ClearUsername();
  clean.ClearPassword();
  return base::UTF8ToUTF16(url.ReplaceComponents(clean).spec());
}

std::u16string TabTitle(content::WebContents* contents) {
  const auto& url = contents->GetVisibleURL();
  if (url.SchemeIs("chrome-extension")) {
    const auto& title = contents->GetTitle();
    if (title.empty() || title.find(u"chrome-extension:") != std::u16string::npos) {
      return u"扩展程序";
    }
    return title;
  }
  if (IsPrivateScheme(url)) {
    const auto text = InternalTitle(url.host());
    return text.empty() ? u"华助浏览器" : std::u16string(text);
  }
  const auto& title = contents->GetTitle();
  if (url.SchemeIs(content::kViewSourceScheme) &&
      IsPrivateScheme(GURL(url.GetContent()))) return u"华助浏览器";
  return title.empty() ? u"新标签页" : title;
}

views::MdTextButton* Button(views::View* row,
                            std::u16string_view text,
                            base::RepeatingClosure action) {
  auto* button = row->AddChildView(
      std::make_unique<views::MdTextButton>(std::move(action), text));
  button->SetCornerRadius(8);
  button->SetMinSize(gfx::Size(32, 30));
  return button;
}

}  // namespace

std::u16string BrowserToolbar::WindowTitle(BrowserWindowInterface& browser) {
  auto* page = browser.GetTabStripModel()->GetActiveWebContents();
  return page ? TabTitle(page) : u"华助浏览器";
}

BrowserToolbar::BrowserToolbar(BrowserWindowInterface& browser)
    : browser_(browser.GetWeakPtr()), model_(browser.GetTabStripModel()) {
  SetID(VIEW_ID_TOOLBAR);
  SetOrientation(views::BoxLayout::Orientation::kVertical);
  SetInsideBorderInsets(gfx::Insets::VH(6, 8));
  SetBetweenChildSpacing(6);
  const auto command = [this](int id) {
    return base::BindRepeating(&BrowserToolbar::ExecuteCommand, GetWeakPtr(),
                               id, 0);
  };
  if (browser.GetType() == BrowserWindowInterface::TYPE_NORMAL) {
    auto* row = AddChildView(std::make_unique<views::BoxLayoutView>());
    row->SetBetweenChildSpacing(4);
    auto* scroll = row->AddChildView(std::make_unique<views::ScrollView>());
    scroll->SetVerticalScrollBarMode(views::ScrollView::ScrollBarMode::kDisabled);
    scroll->ClipHeightTo(42, 42);
    strip_ = scroll->SetContents(std::make_unique<views::BoxLayoutView>());
    strip_->SetBetweenChildSpacing(3);
    row->SetFlexForView(scroll, 1);
    Button(row, u"+", command(IDC_NEW_TAB))->SetTooltipText(u"新建标签页");
    Button(row, u"标签页",
           base::BindRepeating(&BrowserToolbar::ShowTabs, GetWeakPtr()));
  }

  auto* row = AddChildView(std::make_unique<views::BoxLayoutView>());
  row->SetBetweenChildSpacing(4);
  back_ = Button(row, u"←", command(IDC_BACK));
  back_->SetTooltipText(u"后退");
  forward_ = Button(row, u"→", command(IDC_FORWARD));
  forward_->SetTooltipText(u"前进");
  reload_ = Button(row, u"刷新", base::BindRepeating(
      [](BrowserToolbar* bar) {
        if (bar->model_ && bar->model_->GetActiveWebContents()) {
          bar->ExecuteCommand(bar->model_->GetActiveWebContents()->IsLoading()
                                  ? IDC_STOP : IDC_RELOAD, 0);
        }
      }, base::Unretained(this)));
  address_ = row->AddChildView(std::make_unique<views::Textfield>());
  address_->set_controller(this);
  address_->SetDefaultWidthInChars(28);
  address_->SetMinimumWidthInChars(4);
  address_->SetPlaceholderText(u"搜索或输入网址");
  address_->GetViewAccessibility().SetName(u"地址栏");
  row->SetFlexForView(address_, 1);
  downloads_button_ = Button(row, u"", command(IDC_SHOW_DOWNLOADS));
  downloads_button_->SetTooltipText(u"下载记录");
  downloads_button_->SetVisible(false);
  downloads_ = std::make_unique<DownloadActivity>(
      browser.GetProfile()->GetDownloadManager(),
      base::BindRepeating(&BrowserToolbar::Refresh, GetWeakPtr()));
  extensions_button_ = Button(row, u"扩展", base::BindRepeating(
      &BrowserToolbar::ToggleExtensions, GetWeakPtr()));
  menu_button_ = Button(row, u"菜单", base::BindRepeating(
      &BrowserToolbar::ShowAppMenu, GetWeakPtr()));
  model_->AddObserver(this);
  Refresh();
}

BrowserToolbar::~BrowserToolbar() {
  address_->set_controller(nullptr);
  CloseMenu();
}

base::WeakPtr<BrowserToolbar> BrowserToolbar::GetWeakPtr() {
  return weak_factory_.GetWeakPtr();
}

void BrowserToolbar::OnTabStripModelChanged(
    TabStripModel* model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  Refresh();
}

void BrowserToolbar::OnTabChangedAt(tabs::TabInterface* tab,
                                    TabChangeType change) {
  Refresh();
}

void BrowserToolbar::OnTabStripModelDestroyed(TabStripModel* model) {
  model_ = nullptr;
  CloseMenu();
}

void BrowserToolbar::Refresh() {
  if (pending_ || !model_) {
    return;
  }
  // A close button may still be dispatching its click while the model changes.
  pending_ = true;
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&BrowserToolbar::Update, GetWeakPtr()));
}

void BrowserToolbar::Update() {
  pending_ = false;
  if (!model_ || !browser_ || browser_->IsDeleteScheduled()) {
    return;
  }
  auto* page = model_->GetActiveWebContents();
  back_->SetEnabled(page && page->GetController().CanGoBack());
  forward_->SetEnabled(page && page->GetController().CanGoForward());
  reload_->SetEnabled(page != nullptr);
  downloads_button_->SetText(downloads_->label());
  downloads_button_->SetVisible(!downloads_->label().empty());
  reload_->SetText(page && page->IsLoading() ? u"停止" : u"刷新");
  const auto active = page ? model_->GetActiveTab()->GetHandle() : tabs::TabHandle();
  const bool switched = active != active_;
  active_ = active;
  const GURL url = page ? page->GetVisibleURL() : GURL();
  const auto address = DisplayAddress(url);
  if (switched || displayed_url_ != address) {
    displayed_url_ = address;
    address_->SetText(displayed_url_);
  }
  if (!strip_) {
    return;
  }
  std::vector<tabs::TabHandle> handles;
  for (int i = 0; i < model_->count(); ++i) {
    handles.push_back(model_->GetTabAtIndex(i)->GetHandle());
  }
  const bool rebuilt = handles != displayed_tabs_;
  if (rebuilt) {
    displayed_tabs_ = std::move(handles);
    strip_->RemoveAllChildViews();
    for (auto handle : displayed_tabs_) {
      auto* title = Button(strip_, u"", base::BindRepeating(
          &BrowserToolbar::SelectTab, GetWeakPtr(), handle, false));
      title->SetMaxSize(gfx::Size(192, 34));
      title->SetElideBehavior(gfx::ELIDE_TAIL);
      auto* close = Button(strip_, u"×", base::BindRepeating(
          &BrowserToolbar::SelectTab, GetWeakPtr(), handle, true));
      close->SetTooltipText(u"关闭标签页");
    }
  }
  for (int i = 0; i < model_->count(); ++i) {
    auto* title = views::AsViewClass<views::MdTextButton>(
        strip_->children()[2 * i]);
    const auto text = TabTitle(model_->GetWebContentsAt(i));
    title->SetText(text);
    title->SetTooltipText(text);
    title->SetBgColorIdOverride(i == model_->active_index()
                                    ? ui::kColorSysSurface
                                    : ui::kColorSysSurfaceContainerHigh);
  }
  if ((rebuilt || switched) && page && GetWidget()) {
    GetWidget()->LayoutRootViewIfNecessary();
    strip_->children()[2 * model_->active_index()]->ScrollViewToVisible();
  }
}

void BrowserToolbar::SelectTab(tabs::TabHandle handle, bool close) {
  auto* tab = handle.Get();
  if (!model_ || !browser_ || !tab ||
      tab->GetBrowserWindowInterface() != browser_.get()) {
    return;
  }
  const int index = model_->GetIndexOfTab(tab);
  if (!model_->ContainsIndex(index)) {
    return;
  }
  if (close) {
    model_->CloseWebContentsAt(index, CLOSE_USER_GESTURE | CLOSE_CREATE_HISTORICAL_TAB);
  } else {
    model_->ActivateTabAt(index);
  }
}

void BrowserToolbar::FocusAddress() {
  address_->RequestFocus();
  address_->SelectAll(false);
}

bool BrowserToolbar::HandleKeyEvent(views::Textfield* sender,
                                    const ui::KeyEvent& key) {
  if (key.type() != ui::EventType::kKeyPressed || sender->IsIMEComposing()) {
    return false;
  }
  if (key.key_code() == ui::VKEY_RETURN) {
    Navigate();
    return true;
  }
  if (key.key_code() == ui::VKEY_ESCAPE) {
    sender->SetText(displayed_url_);
    if (model_ && model_->GetActiveWebContents()) {
      model_->GetActiveWebContents()->Focus();
    }
    return true;
  }
  return false;
}

void BrowserToolbar::Navigate() {
  if (!model_ || !browser_ || address_->GetText().empty()) {
    return;
  }
  auto* page = model_->GetActiveWebContents();
  if (!page) return;
  const auto text = base::TrimWhitespace(address_->GetText(), base::TRIM_ALL);
  const std::string input = base::UTF16ToUTF8(text);
  GURL url;
  if (base::StartsWith(input, "huazhu:", base::CompareCase::INSENSITIVE_ASCII)) {
    url = InternalPage(input);
  } else {
    auto* classifier = AutocompleteClassifierFactory::GetForProfile(
        browser_->GetProfile());
    if (!classifier) return;
    AutocompleteMatch match;
    classifier->Classify(std::u16string(text), false, false,
                         metrics::OmniboxEventProto::BLANK, &match, nullptr);
    url = match.destination_url;
    if (IsPrivateScheme(url) || IsPrivateScheme(GURL(input)) ||
        url.SchemeIs("javascript") || url.SchemeIs("data") ||
        (url.SchemeIs(content::kViewSourceScheme) &&
         !GURL(url.GetContent()).SchemeIsHTTPOrHTTPS())) {
      url = GURL();
    }
  }
  if (!url.is_valid()) {
    address_->SetText(displayed_url_);
    return;
  }
  content::NavigationController::LoadURLParams params(url);
  params.transition_type = ui::PAGE_TRANSITION_TYPED;
  address_->SetText(displayed_url_);
  page->Focus();
  page->GetController().LoadURLWithParams(params);
}

void BrowserToolbar::BeginMenu() {
  runner_.reset();
  menu_ = std::make_unique<ui::SimpleMenuModel>(this);
  menu_tabs_.clear();
  menu_extensions_.clear();
}

void BrowserToolbar::OpenMenu(views::View* anchor) {
  runner_ = std::make_unique<views::MenuRunner>(menu_.get(),
                                                views::MenuRunner::CONTEXT_MENU);
  runner_->RunMenuAt(GetWidget(), nullptr, anchor->GetBoundsInScreen(),
                     views::MenuAnchorPosition::kTopRight,
                     ui::mojom::MenuSourceType::kNone);
}

void BrowserToolbar::CloseMenu() {
  if (runner_ && runner_->IsRunning()) {
    runner_->Cancel();
  }
}

void BrowserToolbar::ShowAppMenu() {
  BeginMenu();
  menu_->AddItem(IDC_NEW_TAB, u"新建标签页");
  menu_->AddItem(IDC_NEW_WINDOW, u"新建窗口");
  menu_->AddItem(IDC_NEW_INCOGNITO_WINDOW, u"新建无痕窗口");
  menu_->AddItem(IDC_RESTORE_TAB, u"重新打开关闭的标签页");
  menu_->AddItem(IDC_DUPLICATE_TAB, u"复制标签页");
  menu_->AddItem(IDC_BOOKMARK_THIS_TAB, u"添加书签");
  menu_->AddItem(IDC_SHOW_BOOKMARK_MANAGER, u"书签管理器");
  menu_->AddItem(IDC_SHOW_HISTORY, u"历史记录");
  menu_->AddItem(IDC_SHOW_DOWNLOADS, u"下载记录");
  menu_->AddItem(IDC_FIND, u"在页面中查找");
  menu_->AddItem(IDC_PRINT, u"打印");
  menu_->AddItem(IDC_FULLSCREEN, u"全屏");
  menu_->AddItem(IDC_DEV_TOOLS, u"开发者工具");
  menu_->AddItem(IDC_OPTIONS, u"设置");
  OpenMenu(menu_button_);
}

void BrowserToolbar::ShowTabs() {
  if (!model_ || model_->empty()) {
    return;
  }
  BeginMenu();
  for (int i = 0; i < model_->count(); ++i) {
    menu_tabs_.push_back(model_->GetTabAtIndex(i)->GetHandle());
    menu_->AddItem(kFirstItem + i, TabTitle(model_->GetWebContentsAt(i)));
  }
  OpenMenu(menu_button_);
}

void BrowserToolbar::ToggleExtensions() {
  if (!browser_) {
    return;
  }
  if (runner_ && runner_->IsRunning()) {
    CloseMenu();
    return;
  }
  BeginMenu();
  auto* actions = ToolbarActionsModel::Get(browser_->GetProfile());
  auto* container = ExtensionsContainer::From(*browser_);
  if (actions && container) {
    for (const auto& id : actions->action_ids()) {
      if (auto* action = container->GetActionForId(id)) {
        menu_->AddItem(kFirstItem + static_cast<int>(menu_extensions_.size()),
                       action->GetActionName());
        menu_extensions_.push_back(id);
      }
    }
  }
  menu_->AddItem(IDC_MANAGE_EXTENSIONS, u"管理扩展程序");
  OpenMenu(extensions_button_);
}

bool BrowserToolbar::IsCommandIdEnabled(int id) const {
  return browser_ && (id >= kFirstItem ||
                      chrome::IsCommandEnabled(browser_.get(), id));
}

void BrowserToolbar::ExecuteCommand(int id, int event_flags) {
  if (!browser_ || !model_ || !IsCommandIdEnabled(id)) {
    return;
  }
  if (id < kFirstItem) {
    chrome::ExecuteCommand(browser_.get(), id);
    return;
  }
  const size_t index = id - kFirstItem;
  if (index < menu_tabs_.size()) {
    SelectTab(menu_tabs_[index], false);
  } else if (index < menu_extensions_.size()) {
    if (auto* container = ExtensionsContainer::From(*browser_)) {
      container->ActivateActionAt(menu_extensions_[index],
                                  extensions_button_->GetBoundsInScreen());
    }
  }
}

BEGIN_METADATA(BrowserToolbar)
END_METADATA

}  // namespace huazhu
