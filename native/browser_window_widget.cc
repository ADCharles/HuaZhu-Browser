// Portions Copyright 2025 The Chromium Authors
// Use of these portions is governed by the BSD-style license in the
// Chromium LICENSE file (licenses/Chromium.txt in HuaZhu Browser).

#include "browser_window_widget.h"

#include <shobjidl.h>
#include <wrl/client.h>

#include <utility>

#include "base/check.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/strings/string_number_conversions.h"
#include "base/i18n/rtl.h"
#include "base/memory/raw_ref.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/app_mode/app_mode_utils.h"
#include "chrome/browser/devtools/devtools_contents_resizing_strategy.h"
#include "chrome/browser/devtools/devtools_ui_controller.h"
#include "chrome/browser/enterprise/data_protection/data_protection_overlay_view.h"
#include "chrome/browser/enterprise/data_protection/data_protection_ui_controller.h"
#include "chrome/browser/enterprise/isolated_mode/isolated_mode_settings_service_factory.h"
#include "chrome/browser/picture_in_picture/picture_in_picture_window_manager.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/ui/accelerator_table.h"
#include "chrome/browser/ui/browser_active_state_manager/browser_active_state_manager.h"
#include "chrome/browser/ui/browser_command_controller.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_init_state.h"
#include "chrome/browser/ui/chrome_pages.h"
#include "chrome/browser/ui/browser_window/public/browser_window_features.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window_state.h"
#include "chrome/browser/ui/find_bar/find_bar.h"
#include "chrome/browser/ui/find_bar/find_bar_controller.h"
#include "browser_page_view.h"
#include "browser_toolbar.h"
#include "chrome/browser/ui/interaction/browser_elements.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/unload_controller.h"
#include "chrome/browser/ui/views/accessibility/caret_browsing_dialog_delegate.h"
#include "chrome/browser/ui/views/bookmarks/bookmark_bubble_view.h"
#include "chrome/browser/ui/views/incognito_clear_browsing_data_dialog_coordinator.h"
#include "chrome/browser/ui/views/intent_picker_bubble_view.h"
#include "chrome/browser/ui/views/translate/translate_bubble_controller.h"
#include "confirmation_style.h"
#include "components/constrained_window/constrained_window_views.h"
#include "ui/base/mojom/ui_base_types.mojom-shared.h"
#include "chrome/browser/ui/views/exclusive_access/widget_exclusive_access_context.h"
#include "chrome/browser/ui/views/extensions/extensions_container_views.h"
#include "chrome/browser/ui/views/eye_dropper/eye_dropper.h"
#include "chrome/browser/ui/views/find_bar_host.h"
#include "chrome/browser/ui/views/find_bar_owner.h"
#include "chrome/browser/ui/views/frame/scrim_view.h"
#include "chrome/browser/ui/views/fullscreen_control/fullscreen_control_host.h"
#include "chrome/browser/ui/views/interaction/browser_elements_views_impl.h"
#include "chrome/browser/ui/views/status_bubble_views.h"
#include "chrome/browser/ui/views/theme_profile_key.h"
#include "chrome/browser/ui/web_applications/app_browser_controller.h"
#include "chrome/browser/ui/web_modal/widget_modal_dialog_host.h"
#include "chrome/browser/ui/webui/webui_toolbar/webui_toolbar_extensions_container.h"
#include "chrome/browser/ui/window_sizer/window_sizer.h"
#include "components/input/native_web_keyboard_event.h"
#include "components/strings/grit/components_strings.h"
#include "content/public/browser/eye_dropper.h"
#include "content/public/browser/keyboard_event_processing_result.h"
#include "content/public/browser/web_contents.h"
#include "ui/aura/window.h"
#include "ui/aura/window_tree_host.h"
#include "ui/content_accelerators/accelerator_util.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/display/screen.h"
#include "ui/gfx/scrollbar_size.h"
#include "ui/gfx/win/hwnd_util.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/layout/flex_layout.h"
#include "ui/views/layout/layout_manager_base.h"
#include "ui/views/view.h"
#include "ui/views/view_tracker.h"
#include "ui/views/widget/native_widget_private.h"
#include "ui/views/widget/widget_delegate.h"
#include "ui/views/window/non_client_view.h"

namespace huazhu {
namespace {

class BrowserFindBarOwner final : public FindBarOwner {
 public:
  BrowserFindBarOwner(BrowserWindowInterface& browser, views::Widget& widget)
      : FindBarOwner(browser.GetUnownedUserDataHost()),
        browser_(browser),
        widget_(widget) {}

  views::Widget* GetOwnerWidget() override { return &*widget_; }
  views::Widget* GetWidgetForAnchoring() override { return &*widget_; }

  gfx::Rect GetFindBarBoundingBox() override {
    auto* elements = BrowserElementsViews::From(&*browser_);
    auto* page = elements->RetrieveView(kActiveContentsWebViewRetrievalId);
    if (!page) {
      return {};
    }
    gfx::Rect bounds = page->ConvertRectToWidget(page->GetLocalBounds());
    bounds.Inset(gfx::Insets::TLBR(0, 0, 0, gfx::scrollbar_size()));
    return page->GetMirroredRect(bounds);
  }

  gfx::Rect GetFindBarClippingBox() override {
    auto* contents = widget_->GetContentsView();
    return contents ? contents->ConvertRectToWidget(contents->GetLocalBounds())
                    : gfx::Rect();
  }

  bool IsOffTheRecord() const override {
    return browser_->GetProfile()->IsOffTheRecord();
  }

  std::u16string GetFindBarAccessibleWindowTitle() override {
    return l10n_util::GetStringFUTF16(
        IDS_FIND_IN_PAGE_ACCESSIBLE_TITLE,
        BrowserToolbar::WindowTitle(*browser_));
  }

  void OnFindBarVisibilityChanged(gfx::Rect visible_bounds) override {
    if (auto* controller = FindBarController::From(&*browser_)) {
      controller->OnFindBarVisibilityChanged();
    }
  }

  void CloseOverlappingBubbles() override {}

 private:
  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<views::Widget> widget_;
};

class BrowserViewportLayout final : public views::LayoutManagerBase {
 public:
  BrowserViewportLayout(views::View& page,
                        views::View& watermark,
                        views::View& devtools,
                        views::View& devtools_scrim,
                        views::View& page_scrim)
      : page_(page),
        watermark_(watermark),
        devtools_(devtools),
        devtools_scrim_(devtools_scrim), page_scrim_(page_scrim) {}

  bool ApplyStrategy(const DevToolsContentsResizingStrategy& strategy) {
    if (strategy_.Equals(strategy)) {
      return false;
    }
    strategy_.CopyFrom(strategy);
    InvalidateHost(/*mark_layouts_changed=*/true);
    return true;
  }

 private:
  views::ProposedLayout CalculateProposedLayout(
      const views::SizeBounds& size_bounds) const override {
    views::ProposedLayout layout;
    if (!size_bounds.is_fully_bounded()) {
      return layout;
    }
    layout.host_size = gfx::Size(size_bounds.width().value(),
                                size_bounds.height().value());
    const gfx::Rect full_bounds(layout.host_size);
    gfx::Rect page_bounds;
    gfx::Rect devtools_bounds;
    ApplyDevToolsContentsResizingStrategy(strategy_, full_bounds,
                                          &devtools_bounds, &page_bounds);
    auto mirror = [&full_bounds](gfx::Rect bounds) {
      if (base::i18n::IsRTL()) {
        bounds.set_x(full_bounds.width() - bounds.right());
      }
      return bounds;
    };
    layout.child_layouts.emplace_back(&*devtools_, devtools_->GetVisible(),
                                      mirror(devtools_bounds));
    layout.child_layouts.emplace_back(&*devtools_scrim_,
                                      devtools_scrim_->GetVisible(),
                                      mirror(devtools_bounds));
    layout.child_layouts.emplace_back(&*page_, page_->GetVisible(),
                                      mirror(page_bounds));
    layout.child_layouts.emplace_back(&*page_scrim_,
                                      page_scrim_->GetVisible(), mirror(page_bounds));
    layout.child_layouts.emplace_back(&*watermark_, watermark_->GetVisible(),
                                      full_bounds);
    return layout;
  }

  const raw_ref<views::View> page_;
  const raw_ref<views::View> watermark_;
  const raw_ref<views::View> devtools_;
  const raw_ref<views::View> devtools_scrim_;
  const raw_ref<views::View> page_scrim_;
  DevToolsContentsResizingStrategy strategy_;
};

class BrowserWidgetDelegate final : public views::WidgetDelegate {
 public:
  BrowserWidgetDelegate(BrowserWindowInterface& browser,
                        bool restore_bounds,
                        views::View* toolbar)
      : browser_(browser),
        restore_bounds_(restore_bounds),
        toolbar_(toolbar) {
    const auto& params = BrowserInitState::From(&browser)->create_params();
    SetCanResize(params.can_resize);
    SetCanMaximize(params.can_maximize);
    SetCanFullscreen(params.can_fullscreen);
    SetCanMinimize(true);
  }

  bool ShouldSaveWindowPlacement() const override {
    return !GetWidget()->IsFullscreen() &&
           chrome::ShouldSaveWindowPlacement(&*browser_);
  }

  std::string GetWindowName() const override {
    return chrome::GetWindowName(&*browser_);
  }

  void SaveWindowPlacement(const gfx::Rect& bounds,
                           ui::mojom::WindowShowState state) override {
    views::WidgetDelegate::SaveWindowPlacement(bounds, state);
    gfx::Rect saved_bounds = bounds;
    if (chrome::SavedBoundsAreContentBounds(&*browser_)) {
      gfx::Size size = GetWidget()->GetClientAreaBoundsInScreen().size();
      if (auto* toolbar = toolbar_.view(); toolbar && toolbar->GetVisible()) {
        size.Enlarge(0, -toolbar->height());
      }
      saved_bounds.set_size(size);
    }
    chrome::SaveWindowPlacement(&*browser_, saved_bounds, state);
  }

  bool GetSavedWindowPlacement(
      const views::Widget* widget,
      gfx::Rect* bounds,
      ui::mojom::WindowShowState* state) const override {
    if (!restore_bounds_) {
      return false;
    }
    chrome::GetSavedWindowBoundsAndShowState(&*browser_, bounds, state);
    if (browser_->GetType() == BrowserWindowInterface::TYPE_POPUP &&
        chrome::SavedBoundsAreContentBounds(&*browser_)) {
      // window.open() supplies an outer origin and a viewport size.
      if (auto* toolbar = toolbar_.view(); toolbar && toolbar->GetVisible()) {
        bounds->set_height(bounds->height() +
                           toolbar->GetPreferredSize().height());
      }
      gfx::Rect frame =
          widget->non_client_view()->GetWindowBoundsForClientBounds(*bounds);
      frame.set_origin(bounds->origin());
      if (frame.origin().IsOrigin() &&
          BrowserInitState::From(&*browser_)
                  ->create_params()
                  .initial_origin_specified !=
              BrowserWindowCreateParams::ValueSpecified::kSpecified) {
        frame.set_origin(WindowSizer::GetDefaultPopupOrigin(frame.size()));
      }
      frame.AdjustToFit(
          display::Screen::Get()->GetDisplayMatching(frame).work_area());
      *bounds = frame;
      *state = ui::mojom::WindowShowState::kNormal;
    }
    return true;
  }

  std::u16string GetWindowTitle() const override {
    return BrowserToolbar::WindowTitle(*browser_);
  }

 private:
  const raw_ref<BrowserWindowInterface> browser_;
  const bool restore_bounds_;
  views::ViewTracker toolbar_;
};

}  // namespace

DEFINE_USER_DATA(BrowserWindowWidget);

BrowserWindowWidget::BrowserWindowWidget(BrowserWindowInterface& browser)
    : browser_(&browser),
      registration_(browser.GetUnownedUserDataHost(), *this) {
  views::Widget::InitParams params(
      views::Widget::InitParams::CLIENT_OWNS_WIDGET,
      views::Widget::InitParams::TYPE_WINDOW);
  params.name = "HuazhuBrowserWindow";
  if (browser.GetType() == BrowserWindowInterface::TYPE_FLOATING) {
    params.z_order = ui::ZOrderLevel::kFloatingWindow;
    params.visible_on_all_workspaces = true;
  }
  const auto& config = BrowserInitState::From(&browser)->create_params();
  auto children = std::make_unique<views::View>();
  children->SetLayoutManager(std::make_unique<views::FlexLayout>())
      ->SetOrientation(views::LayoutOrientation::kVertical)
      .SetCrossAxisAlignment(views::LayoutAlignment::kStretch);
  if (IsToolbarVisible()) {
    auto* bar = children->AddChildView(std::make_unique<BrowserToolbar>(browser));
    toolbar_ = bar->GetWeakPtr();
  }
  const bool transparent =
      PictureInPictureWindowManager::IsTransparentDocumentPictureInPicture(
          config.pip_options);
  auto* viewport = children->AddChildView(std::make_unique<views::View>());
  viewport->SetProperty(
      views::kFlexBehaviorKey,
      views::FlexSpecification(views::MinimumFlexSizeRule::kScaleToZero,
                               views::MaximumFlexSizeRule::kUnbounded));
  auto* devtools_view = viewport->AddChildView(
      std::make_unique<views::WebView>(browser.GetProfile()));
  devtools_view->SetVisible(false);
  auto* devtools_scrim = viewport->AddChildView(std::make_unique<ScrimView>());
  devtools_scrim->SetVisible(false);
  page_ = viewport->AddChildView(std::make_unique<BrowserPageView>(
      browser.GetProfile(), *browser.GetTabStripModel(), transparent));
  auto* page_scrim = viewport->AddChildView(std::make_unique<ScrimView>());
  page_->SetModalScrim(page_scrim);
  auto* watermark = viewport->AddChildView(
      std::make_unique<enterprise_data_protection::DataProtectionOverlayView>());
  auto* layout = viewport->SetLayoutManager(
      std::make_unique<BrowserViewportLayout>(
          *page_, *watermark, *devtools_view, *devtools_scrim, *page_scrim));

  const bool restore_bounds = params.bounds.IsEmpty();
  auto delegate = std::make_unique<BrowserWidgetDelegate>(
      browser, restore_bounds, toolbar_.get());
  delegate->SetContentsView(std::move(children));
  params.delegate = delegate.get();
  delegate_ = std::move(delegate);
  if (restore_bounds) {
    chrome::GetSavedWindowBoundsAndShowState(&browser, &params.bounds,
                                            &params.show_state);
  }
  widget_.Init(std::move(params));
  devtools_ = std::make_unique<DevtoolsUIController>(
      &browser, std::vector<DevtoolsUIController::Surface>{{
                    page_, devtools_view, devtools_scrim,
                    base::BindRepeating(&BrowserViewportLayout::ApplyStrategy,
                                        base::Unretained(layout)),
                }});
  base::RepeatingCallback<void(bool)> set_allow_screenshots;
#if BUILDFLAG(ENTERPRISE_SCREENSHOT_PROTECTION)
  set_allow_screenshots = base::BindRepeating(
      &views::Widget::SetAllowScreenshots, base::Unretained(&widget_));
#endif
  using DataProtection = enterprise_data_protection::DataProtectionUIController;
  data_protection_ = std::make_unique<DataProtection>(
      browser,
      std::vector<DataProtection::Surface>{{
          page_, viewport,
          base::BindRepeating(
              &enterprise_data_protection::DataProtectionOverlayView::
                  SetWatermarkText,
              base::Unretained(watermark)),
      }},
      std::move(set_allow_screenshots));
  widget_.SetNativeWindowProperty(Profile::kProfileKey, browser.GetProfile());
  SetThemeProfileForWindow(widget_.GetNativeWindow(), browser.GetProfile());
  auto* elements =
      BrowserElements::From(&browser)->AsA<BrowserElementsViewsImpl>();
  elements->Init(page_);
  elements->AddRetrievalCallback(
      kActiveContentsWebViewRetrievalId,
      base::BindRepeating(
          [](const BrowserWindowWidget* window) -> views::WebView* {
            return &window->page();
          },
          base::Unretained(this)));
  modal_dialog_host_ = std::make_unique<WidgetModalDialogHost>(
      browser, widget_,
      base::BindRepeating(&BrowserWindowWidget::GetPageBoundsInScreen,
                          base::Unretained(this)));
  auto fullscreen_changed = base::BindRepeating(
      &BrowserWindowWidget::OnFullscreenChanged, base::Unretained(this));
  exclusive_access_ = std::make_unique<WidgetExclusiveAccessContext>(
      browser.GetProfile(), &browser, browser.GetTabStripModel(), &widget_,
      this, std::move(fullscreen_changed));
  page_observation_.Observe(page_);
  viewport_observation_.Observe(viewport);
  widget_.AddObserver(this);
  widget_.MakeCloseSynchronous(base::BindOnce(
      &BrowserWindowWidget::OnWindowCloseRequested, base::Unretained(this)));
  paint_as_active_subscription_ =
      widget_.RegisterPaintAsActiveChangedCallback(base::BindRepeating(
          &BrowserWindowWidget::PaintAsActiveChanged, base::Unretained(this)));
  RegisterAccelerators();

  if (toolbar_ && ToolbarActionsModel::Get(browser.GetProfile())) {
    extensions_container_ = std::make_unique<WebUIToolbarExtensionsContainer>(
        browser, &widget_,
        base::BindRepeating(&BrowserToolbar::ToggleExtensions, toolbar_),
        base::BindRepeating(&BrowserToolbar::CloseMenu, toolbar_));
    extensions_registration_ =
        std::make_unique<ui::ScopedUnownedUserData<ExtensionsContainer>>(
            browser.GetUnownedUserDataHost(), *extensions_container_);
    extensions_views_registration_ =
        std::make_unique<ui::ScopedUnownedUserData<ExtensionsContainerViews>>(
            browser.GetUnownedUserDataHost(), *extensions_container_);
  }
}

BrowserWindowWidget::~BrowserWindowWidget() {
  extensions_views_registration_.reset();
  extensions_registration_.reset();
  extensions_container_.reset();
  if (auto* focus_manager = widget_.GetFocusManager()) {
    focus_manager->UnregisterAccelerators(this);
  }
  TearDownBrowserElements();
  widget_.RemoveObserver(this);
  viewport_observation_.Reset();
  page_observation_.Reset();
}

BrowserPageView& BrowserWindowWidget::page() const {
  return *page_;
}

base::WeakPtr<BrowserWindowWidget> BrowserWindowWidget::GetWeakPtr() {
  return weak_factory_.GetWeakPtr();
}

void BrowserWindowWidget::Show() {
  if (widget_.IsVisible()) {
    widget_.Activate();
    return;
  }
  widget_.Show();
  if (page_ && page_->web_contents()) {
    page_->web_contents()->SetInitialFocus();
  }
}

void BrowserWindowWidget::ShowInactive() {
  if (!widget_.IsVisible()) {
    widget_.ShowInactive();
  }
}

void BrowserWindowWidget::Hide() {
  widget_.Hide();
}

void BrowserWindowWidget::Close() {
  widget_.Close();
}

void BrowserWindowWidget::Activate() {
  widget_.Activate();
}

void BrowserWindowWidget::Deactivate() {
  widget_.Deactivate();
}

void BrowserWindowWidget::Maximize() {
  widget_.Maximize();
}

void BrowserWindowWidget::Minimize() {
  widget_.Minimize();
}

void BrowserWindowWidget::Restore() {
  widget_.Restore();
}

bool BrowserWindowWidget::IsActive() const {
  return widget_.IsActive();
}

bool BrowserWindowWidget::IsVisible() const {
  return widget_.IsVisible();
}

bool BrowserWindowWidget::IsOnCurrentWorkspace() const {
  const auto native = GetNativeWindow();
  if (!native || !native->GetHost()) {
    return true;
  }
  auto* host = native->GetHost();
  if (const auto current = host->on_current_workspace(); current.has_value()) {
    return *current;
  }
  const HWND window = ::GetAncestor(host->GetAcceleratedWidget(), GA_ROOT);
  if (!window || !gfx::IsWindowCloaked(window)) {
    return true;
  }
  Microsoft::WRL::ComPtr<IVirtualDesktopManager> manager;
  if (FAILED(::CoCreateInstance(__uuidof(VirtualDesktopManager), nullptr,
                                CLSCTX_ALL, IID_PPV_ARGS(&manager)))) {
    return true;
  }
  return gfx::IsWindowOnCurrentVirtualDesktop(window, manager).value_or(true);
}

bool BrowserWindowWidget::IsVisibleOnScreen() const {
  return widget_.IsVisibleOnScreen();
}

bool BrowserWindowWidget::IsMaximized() const {
  return widget_.IsMaximized();
}

bool BrowserWindowWidget::IsMinimized() const {
  return widget_.IsMinimized();
}

bool BrowserWindowWidget::IsFullscreen() const {
  return widget_.IsFullscreen();
}

gfx::NativeWindow BrowserWindowWidget::GetNativeWindow() const {
  return widget_.GetNativeWindow();
}

gfx::Rect BrowserWindowWidget::GetBounds() const {
  return widget_.GetWindowBoundsInScreen();
}

gfx::Rect BrowserWindowWidget::GetRestoredBounds() const {
  return widget_.GetRestoredBounds();
}

ui::mojom::WindowShowState BrowserWindowWidget::GetRestoredState() const {
  auto state = ui::mojom::WindowShowState::kDefault;
  if (const auto* native = widget_.native_widget_private()) {
    gfx::Rect bounds;
    native->GetWindowPlacement(&bounds, &state);
  }
  return state;
}

ui::mojom::WindowShowState BrowserWindowWidget::GetWindowShowState() const {
  if (IsFullscreen()) {
    return ui::mojom::WindowShowState::kFullscreen;
  }
  if (IsMinimized()) {
    return ui::mojom::WindowShowState::kMinimized;
  }
  if (IsMaximized()) {
    return ui::mojom::WindowShowState::kMaximized;
  }
  return ui::mojom::WindowShowState::kDefault;
}

void BrowserWindowWidget::SetBounds(const gfx::Rect& bounds) {
  widget_.SetBounds(bounds);
}

void BrowserWindowWidget::FlashFrame(bool flash) {
  widget_.FlashFrame(flash);
}

ui::ZOrderLevel BrowserWindowWidget::GetZOrderLevel() const {
  return widget_.GetZOrderLevel();
}

void BrowserWindowWidget::SetZOrderLevel(ui::ZOrderLevel order) {
  widget_.SetZOrderLevel(order);
}

std::string BrowserWindowWidget::GetWorkspace() const {
  return widget_.GetWorkspace();
}

bool BrowserWindowWidget::IsVisibleOnAllWorkspaces() const {
  return widget_.IsVisibleOnAllWorkspaces();
}

bool BrowserWindowWidget::GetCanResize() {
  return delegate_->CanResize();
}

ui::NativeTheme* BrowserWindowWidget::GetNativeTheme() {
  return widget_.GetNativeTheme();
}

const ui::ThemeProvider* BrowserWindowWidget::GetThemeProvider() const {
  if (auto* app = web_app::AppBrowserController::From(browser_)) {
    return app->GetThemeProvider();
  }
  return &ThemeService::GetThemeProviderForProfile(browser_->GetProfile());
}

const ui::ColorProvider* BrowserWindowWidget::GetColorProvider() const {
  return widget_.GetColorProvider();
}

std::vector<StatusBubble*> BrowserWindowWidget::GetStatusBubbles() {
  if (page_ && page_->GetStatusBubble()) {
    return {page_->GetStatusBubble()};
  }
  return {};
}

void BrowserWindowWidget::UpdateTitleBar() {
  widget_.UpdateWindowTitle();
  widget_.UpdateWindowIcon();
}

void BrowserWindowWidget::SetTopControlsShownRatio(
    content::WebContents* contents, float ratio) {}

bool BrowserWindowWidget::DoBrowserControlsShrinkRendererSize(
    const content::WebContents* contents) const {
  return false;
}

int BrowserWindowWidget::GetTopControlsHeight() const {
  return 0;
}

void BrowserWindowWidget::SetTopControlsGestureScrollInProgress(
    bool in_progress) {}

void BrowserWindowWidget::UpdateLoadingAnimations(bool is_visible) {
  if (toolbar_) {
    toolbar_->Refresh();
  }
}

autofill::AutofillBubbleHandler*
BrowserWindowWidget::GetAutofillBubbleHandler() {
  return nullptr;
}

LocationBar* BrowserWindowWidget::GetLocationBar() const {
  return nullptr;
}

PinnedToolbarActions* BrowserWindowWidget::GetPinnedToolbarActions() {
  return nullptr;
}

void BrowserWindowWidget::UpdateReloadStopState(bool is_loading, bool force) {
  if (toolbar_) {
    toolbar_->Refresh();
  }
}

void BrowserWindowWidget::UpdateToolbar(content::WebContents* contents) {
  if (toolbar_) {
    toolbar_->Refresh();
  }
}

bool BrowserWindowWidget::UpdateToolbarSecurityState() {
  if (toolbar_) {
    toolbar_->Refresh();
  }
  return false;
}

void BrowserWindowWidget::UpdateCustomTabBarVisibility(bool visible,
                                                       bool animate) {}

void BrowserWindowWidget::ResetToolbarTabState(content::WebContents* contents) {
  if (toolbar_) {
    toolbar_->Refresh();
  }
}

void BrowserWindowWidget::FocusToolbar() {
  if (toolbar_) {
    toolbar_->FocusAddress();
  }
}

void BrowserWindowWidget::ToolbarSizeChanged(bool is_animating) {
  widget_.LayoutRootViewIfNecessary();
}

void BrowserWindowWidget::TabDraggingStatusChanged(bool is_dragging) {
  tab_dragging_ = is_dragging;
}

void BrowserWindowWidget::LinkOpeningFromGesture(
    WindowOpenDisposition disposition) {}

void BrowserWindowWidget::FocusAppMenu() {
  ShowAppMenu();
}

bool BrowserWindowWidget::IsTabStripEditable() const {
  return tab_strip_editable_ && !tab_dragging_;
}

void BrowserWindowWidget::DisableTabStripEditingForTesting() {
  tab_strip_editable_ = false;
}

bool BrowserWindowWidget::IsToolbarVisible() const {
  return browser_->GetType() == BrowserWindowInterface::TYPE_NORMAL ||
         browser_->GetType() == BrowserWindowInterface::TYPE_POPUP;
}

bool BrowserWindowWidget::IsToolbarShowing() const {
  return IsToolbarVisible() && !IsFullscreen() && IsVisible();
}

bool BrowserWindowWidget::IsLocationBarVisible() const {
  return IsToolbarShowing();
}

void BrowserWindowWidget::ShowUpdateChromeDialog() {
  chrome::ShowAboutChrome(browser_);
}

void BrowserWindowWidget::ShowIntentPickerBubble(
    std::vector<apps::IntentPickerAppInfo> app_info,
    bool show_stay_in_browser,
    bool show_remember_selection,
    apps::IntentPickerBubbleType bubble_type,
    const std::optional<url::Origin>& initiating_origin,
    IntentPickerResponse callback) {
  auto* contents = page_ ? page_->web_contents() : nullptr;
  if (!contents || !IsVisible()) {
    std::move(callback).Run({}, apps::PickerEntryType::kUnknown,
                            apps::IntentPickerCloseReason::DIALOG_DEACTIVATED,
                            false);
    return;
  }
  IntentPickerBubbleView::ShowBubble(
      views::BubbleAnchor(page_), std::nullopt, bubble_type, contents,
      std::move(app_info), show_stay_in_browser, show_remember_selection,
      initiating_origin, std::move(callback));
}

void BrowserWindowWidget::ShowBookmarkBubble(const GURL& url,
                                             bool already_bookmarked) {
  if (auto* contents = page_ ? page_->web_contents() : nullptr) {
    BookmarkBubbleView::ShowBubble(views::BubbleAnchor(page_), contents,
                                   nullptr, browser_, url, already_bookmarked);
  }
}

ShowTranslateBubbleResult BrowserWindowWidget::ShowTranslateBubble(
    content::WebContents* contents,
    translate::TranslateStep step,
    const std::string& source_language,
    const std::string& target_language,
    translate::TranslateErrors error_type,
    bool is_user_gesture) {
  if (!page_ || contents != page_->web_contents()) {
    return ShowTranslateBubbleResult::kWebContentsNotActive;
  }
  if (!is_user_gesture && contents->IsFocusedElementEditable()) {
    return ShowTranslateBubbleResult::kEditableFieldIsActive;
  }
  if (IsMinimized()) {
    return ShowTranslateBubbleResult::kBrowserWindowMinimized;
  }
  if (auto* controller = TranslateBubbleController::From(browser_)) {
    controller->ShowTranslateBubble(
        contents, views::BubbleAnchor(page_), std::nullopt, step,
        source_language, target_language, error_type,
        is_user_gesture ? TranslateBubbleView::USER_GESTURE
                        : TranslateBubbleView::AUTOMATIC);
    return ShowTranslateBubbleResult::kSuccess;
  }
  return ShowTranslateBubbleResult::kBrowserWindowNotValid;
}

DownloadBubbleUIController*
BrowserWindowWidget::GetDownloadBubbleUIController() {
  return nullptr;
}

void BrowserWindowWidget::ShowAppMenu() {
  if (toolbar_) {
    toolbar_->ShowAppMenu();
  }
}

void BrowserWindowWidget::PreHandleDragUpdate(
    const content::DropData& drop_data, const gfx::PointF& point) {}
void BrowserWindowWidget::PreHandleDragExit() {}
void BrowserWindowWidget::HandleDragEnded() {}

void BrowserWindowWidget::ShowAvatarBubbleFromAvatarButton(
    bool is_source_accelerator) {}

void BrowserWindowWidget::ShowHatsDialog(
    const std::string& site_id,
    const std::optional<std::string>& hats_histogram_name,
    std::optional<uint64_t> hats_survey_ukm_id,
    base::OnceClosure success_callback,
    base::OnceClosure failure_callback,
    const SurveyBitsData& product_specific_bits_data,
    const SurveyStringData& product_specific_string_data) {
  if (failure_callback) {
    std::move(failure_callback).Run();
  }
}

void BrowserWindowWidget::CreateTabSearchBubble() {
  if (toolbar_) {
    toolbar_->ShowTabs();
  }
}

void BrowserWindowWidget::CloseTabSearchBubble() {
  if (toolbar_) {
    toolbar_->CloseMenu();
  }
}

void BrowserWindowWidget::ShowIncognitoClearBrowsingDataDialog() {
  if (auto* dialog = IncognitoClearBrowsingDataDialogCoordinator::From(browser_);
      dialog && page_) {
    dialog->Show(IncognitoClearBrowsingDataDialog::Type::kDefaultBubble,
                 views::BubbleAnchor(page_));
  }
}

void BrowserWindowWidget::ShowIncognitoHistoryDisclaimerDialog() {
  if (auto* dialog = IncognitoClearBrowsingDataDialogCoordinator::From(browser_);
      dialog && page_) {
    dialog->Show(IncognitoClearBrowsingDataDialog::Type::kHistoryDisclaimerBubble,
                 views::BubbleAnchor(page_));
  }
}

bool BrowserWindowWidget::IsUnframedModeEnabled() const {
  return false;
}

void BrowserWindowWidget::ShowChromeLabs() {}

void BrowserWindowWidget::SetFocusToLocationBar(bool is_user_initiated) {
  if (toolbar_) {
    toolbar_->FocusAddress();
  }
}

void BrowserWindowWidget::OnActiveTabChanged(content::WebContents* old_contents,
                                              content::WebContents* new_contents,
                                              int index,
                                              int reason) {
  UpdateTitleBar();
}

void BrowserWindowWidget::OnTabDetached(content::WebContents* contents,
                                        bool was_active) {
  // BrowserPageView tracks detachment through TabStripModelObserver.
}

gfx::Size BrowserWindowWidget::GetContentsSize() const {
  return page_ ? page_->size() : gfx::Size();
}

void BrowserWindowWidget::SetContentsSize(const gfx::Size& size) {
  widget_.LayoutRootViewIfNecessary();
  const gfx::Size current = GetContentsSize();
  if (current != size && !current.IsEmpty()) {
    widget_.SetSize(GetBounds().size() + size - current);
  }
}

std::unique_ptr<FindBar> BrowserWindowWidget::CreateFindBar() {
  if (!find_bar_owner_) {
    find_bar_owner_ = std::make_unique<BrowserFindBarOwner>(*browser_, widget_);
  }
  return std::make_unique<FindBarHost>(find_bar_owner_.get());
}

void BrowserWindowWidget::ConfirmBrowserCloseWithPendingDownloads(
    int download_count,
    DownloadCloseType dialog_type,
    base::OnceCallback<void(bool)> callback) {
  if (auto* frame = widget_.non_client_view()) {
    frame->ResetWindowControls();
  }
  auto dialog = std::make_unique<views::DialogDelegate>();
  auto* contents = dialog.get();
  const auto title = u"还有 " + base::NumberToString16(download_count) +
                     u" 个文件正在下载";
  ConfigureConfirmation(*dialog);
  dialog->SetTitle(title);
  dialog->SetShowCloseButton(false);
  dialog->SetModalType(ui::mojom::ModalType::kWindow);
  dialog->SetDefaultButton(static_cast<int>(ui::mojom::DialogButton::kCancel));
  dialog->SetButtonLabel(ui::mojom::DialogButton::kOk, u"取消下载并关闭");
  dialog->SetButtonLabel(ui::mojom::DialogButton::kCancel, u"继续下载");
  auto message = std::make_unique<views::Label>(
      u"现在关闭浏览器会取消尚未完成的下载。");
  message->SetMultiLine(true);
  message->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  dialog->SetContentsView(std::move(message));
  auto [leave, stay] = base::SplitOnceCallback(std::move(callback));
  auto [cancel, close] = base::SplitOnceCallback(std::move(stay));
  dialog->SetAcceptCallback(base::BindOnce(std::move(leave), true));
  dialog->SetCancelCallback(base::BindOnce(std::move(cancel), false));
  dialog->SetCloseCallback(base::BindOnce(std::move(close), false));
  auto* prompt = constrained_window::CreateBrowserModalDialogViews(
      std::move(dialog), GetNativeWindow());
  StyleConfirmation(*contents, ConfirmationTitle(title));
  prompt->Show();
}

void BrowserWindowWidget::ShowEmojiPanel() {
  const auto widget = widget_.GetWeakPtr();
  if (auto* contents = page_ ? page_->web_contents() : nullptr) {
    if (!contents->ForSecurityDropFullscreen(display::kInvalidDisplayId)) {
      return;
    }
  }
  if (widget && !widget->IsClosed()) {
    widget->ShowEmojiPanel();
  }
}

std::unique_ptr<content::EyeDropper> BrowserWindowWidget::OpenEyeDropper(
    content::RenderFrameHost* frame,
    content::EyeDropperListener* listener) {
  return ShowEyeDropper(frame, listener);
}

void BrowserWindowWidget::ShowCaretBrowsingDialog() {
  CaretBrowsingDialogDelegate::Show(GetNativeWindow(),
                                   browser_->GetProfile()->GetPrefs());
}

ui::AcceleratorProvider* BrowserWindowWidget::GetAcceleratorProvider() {
  return this;
}

ExclusiveAccessContext* BrowserWindowWidget::GetExclusiveAccessContext() {
  return exclusive_access_.get();
}

web_modal::WebContentsModalDialogHost*
BrowserWindowWidget::GetWebContentsModalDialogHost() {
  return modal_dialog_host_.get();
}

web_modal::WebContentsModalDialogHost*
BrowserWindowWidget::GetWebContentsModalDialogHostFor(
    content::WebContents* web_contents) {
  return GetWebContentsModalDialogHost();
}

BrowserView* BrowserWindowWidget::AsBrowserView() {
  return nullptr;
}

void BrowserWindowWidget::DeleteBrowserWindow() {
  browser_->GetFeatures().TearDownPreBrowserWindowDestruction();
  delete this;
}

void BrowserWindowWidget::RegisterAccelerators() {
  const bool forced_app = IsRunningInForcedAppMode();
  const bool popup = browser_->GetType() == BrowserWindowInterface::TYPE_POPUP;
  auto* focus_manager = widget_.GetFocusManager();
  for (const auto& entry : GetAcceleratorList()) {
    if (forced_app && !IsCommandAllowedInAppMode(entry.command_id, popup)) {
      continue;
    }
    ui::Accelerator accelerator(entry.keycode, entry.modifiers);
    accelerators_[accelerator] = entry.command_id;
    focus_manager->RegisterAccelerator(
        accelerator, ui::AcceleratorManager::kNormalPriority, this);
  }
}

void BrowserWindowWidget::SetResizableFromWebApi(
    std::optional<bool> resizable) {
  CHECK(web_app::AppBrowserController::From(browser_));
  const auto& params = BrowserInitState::From(browser_)->create_params();
  const bool allow = resizable.value_or(true);
  delegate_->SetCanResize(allow && params.can_resize);
  delegate_->SetCanMaximize(allow && params.can_maximize);
  delegate_->SetCanFullscreen(allow && params.can_fullscreen);
}

bool BrowserWindowWidget::GetAcceleratorForCommandId(
    int command_id, ui::Accelerator* accelerator) const {
  for (const auto& [registered, id] : accelerators_) {
    if (id == command_id) {
      *accelerator = registered;
      return true;
    }
  }
  return false;
}

int BrowserWindowWidget::GetCommandId(const ui::Accelerator& accelerator) const {
  const auto entry = accelerators_.find(accelerator);
  if (entry == accelerators_.end() ||
      (accelerator.IsRepeat() && !IsCommandRepeatable(entry->second))) {
    return 0;
  }
  if (entry->second == IDC_NEW_INCOGNITO_WINDOW &&
      enterprise_isolated_mode::IsolatedModeReplacesIncognito(
          browser_->GetProfile())) {
    return IDC_NEW_ISOLATED_WINDOW;
  }
  return entry->second;
}

content::KeyboardEventProcessingResult BrowserWindowWidget::PreHandleKeyboardEvent(
    const input::NativeWebKeyboardEvent& event) {
  using Result = content::KeyboardEventProcessingResult;
  using Type = blink::WebInputEvent::Type;
  auto* focus_manager = widget_.GetFocusManager();
  if (!focus_manager ||
      (event.GetType() != Type::kRawKeyDown &&
       event.GetType() != Type::kKeyUp) ||
      focus_manager->shortcut_handling_suspended() ||
      browser_->GetType() == BrowserWindowInterface::TYPE_APP ||
      browser_->GetType() == BrowserWindowInterface::TYPE_APP_POPUP) {
    return Result::NOT_HANDLED;
  }

  const auto accelerator = ui::GetAcceleratorFromNativeWebKeyboardEvent(event);
  const int command_id = GetCommandId(accelerator);
  if (command_id &&
      !chrome::BrowserCommandController::From(browser_)
           ->IsReservedCommandOrKey(command_id, event)) {
    return Result::NOT_HANDLED_IS_SHORTCUT;
  }
  return focus_manager->ProcessAccelerator(accelerator)
             ? Result::HANDLED
             : Result::NOT_HANDLED;
}

bool BrowserWindowWidget::HandleKeyboardEvent(
    const input::NativeWebKeyboardEvent& event) {
  auto* focus_manager = widget_.GetFocusManager();
  return focus_manager &&
         unhandled_keyboard_event_handler_.HandleKeyboardEvent(event,
                                                              focus_manager);
}

bool BrowserWindowWidget::AcceleratorPressed(const ui::Accelerator& accelerator) {
  const int command_id = GetCommandId(accelerator);
  if (command_id == IDC_FOCUS_LOCATION || command_id == IDC_FOCUS_SEARCH) {
    FocusToolbar();
    return toolbar_ != nullptr;
  }
  return command_id &&
         chrome::ExecuteCommand(browser_, command_id, accelerator.time_stamp());
}

bool BrowserWindowWidget::CanHandleAccelerators() const {
  return widget_.IsActive();
}

void BrowserWindowWidget::OnViewBoundsChanged(views::View* view) {
  modal_dialog_host_->NotifyPositionRequiresUpdate();
  if (auto* controller = FindBarController::From(browser_);
      controller && controller->HasFindBar()) {
    controller->find_bar()->MoveWindowIfNecessary();
  }
}

void BrowserWindowWidget::OnWidgetBoundsChanged(views::Widget* widget,
                                               const gfx::Rect& bounds) {
  modal_dialog_host_->NotifyPositionRequiresUpdate();
}

void BrowserWindowWidget::OnViewIsDeleting(views::View* view) {
  CHECK_EQ(view, page_);
  devtools_.reset();
  data_protection_.reset();
  TearDownBrowserElements();
  page_observation_.Reset();
  page_ = nullptr;
  toolbar_.reset();
}

void BrowserWindowWidget::OnViewHierarchyWillBeDeleted(views::View* view) {
  if (viewport_observation_.IsObservingSource(view)) {
    devtools_.reset();
    data_protection_.reset();
    viewport_observation_.Reset();
  }
}

void BrowserWindowWidget::TearDownBrowserElements() {
  if (page_) {
    BrowserElementsViews::From(browser_)->TearDown();
  }
}

void BrowserWindowWidget::OnWindowCloseRequested(
    views::Widget::ClosedReason reason) {
  // Closing the last tab can synchronously ask the window to close again.
  widget_.MakeCloseSynchronous(base::BindOnce(
      &BrowserWindowWidget::OnWindowCloseRequested, base::Unretained(this)));
  auto* unload = UnloadController::From(browser_);
  if (browser_->IsDeleteScheduled() || !unload->HandleBeforeClose()) {
    return;
  }
  widget_.SaveWindowPlacementIfNeeded();
  if (!browser_->GetTabStripModel()->empty()) {
    widget_.Hide();
  }
  unload->OnWindowClosing();
}

void BrowserWindowWidget::PaintAsActiveChanged() {
  auto* active_state = BrowserActiveStateManager::From(browser_);
  if (widget_.ShouldPaintAsActive()) {
    active_state->DidBecomeActive();
  } else {
    active_state->DidBecomeInactive();
  }
}

void BrowserWindowWidget::OnFullscreenChanged(bool fullscreen) {
  if (toolbar_) {
    toolbar_->SetVisible(!fullscreen);
  }
  if (auto* control = FullscreenControlHost::From(browser_)) {
    if (fullscreen) {
      control->OnEnterFullscreen();
    } else {
      control->OnExitFullscreen();
    }
  }
}

gfx::Rect BrowserWindowWidget::GetPageBoundsInScreen() const {
  return page_ ? page_->GetBoundsInScreen() : gfx::Rect();
}

}  // namespace huazhu
