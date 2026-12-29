// Portions Copyright 2025 The Chromium Authors
// Use of these portions is governed by the BSD-style license in the
// Chromium LICENSE file (licenses/Chromium.txt in HuaZhu Browser).

#ifndef CHROME_BROWSER_UI_HUAZHU_BROWSER_WINDOW_WIDGET_H_
#define CHROME_BROWSER_UI_HUAZHU_BROWSER_WINDOW_WIDGET_H_

#include <map>
#include <memory>
#include <optional>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/ui/browser_window.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"
#include "ui/views/controls/webview/unhandled_keyboard_event_handler.h"
#include "ui/views/view_observer.h"
#include "ui/views/widget/widget.h"
#include "ui/views/widget/widget_observer.h"

class BrowserWindowInterface;
class DevtoolsUIController;
class ExtensionsContainer;
class ExtensionsContainerViews;
class WebUIToolbarExtensionsContainer;
class FindBarOwner;
class WidgetExclusiveAccessContext;
class WidgetModalDialogHost;

namespace enterprise_data_protection {
class DataProtectionUIController;
}

namespace content {
enum class KeyboardEventProcessingResult;
}

namespace views {
class WidgetDelegate;
}

namespace huazhu {

class BrowserPageView;
class BrowserToolbar;

class BrowserWindowWidget : public BrowserWindow,
                            public ui::AcceleratorProvider,
                            private ui::AcceleratorTarget,
                            private views::ViewObserver,
                            private views::WidgetObserver {
 public:
  DECLARE_USER_DATA(BrowserWindowWidget);

  explicit BrowserWindowWidget(BrowserWindowInterface& browser);
  BrowserWindowWidget(const BrowserWindowWidget&) = delete;
  BrowserWindowWidget& operator=(const BrowserWindowWidget&) = delete;
  ~BrowserWindowWidget() override;

  views::Widget& widget() { return widget_; }
  const views::Widget& widget() const { return widget_; }
  BrowserPageView& page() const;
  base::WeakPtr<BrowserWindowWidget> GetWeakPtr();
  void Show() override;
  void ShowInactive() override;
  void Hide() override;
  void Close() override;
  void Activate() override;
  void Deactivate() override;
  void Maximize() override;
  void Minimize() override;
  void Restore() override;
  bool IsActive() const override;
  bool IsVisible() const override;
  bool IsOnCurrentWorkspace() const override;
  bool IsVisibleOnScreen() const override;
  bool IsMaximized() const override;
  bool IsMinimized() const override;
  bool IsFullscreen() const override;
  gfx::NativeWindow GetNativeWindow() const override;
  gfx::Rect GetBounds() const override;
  gfx::Rect GetRestoredBounds() const override;
  ui::mojom::WindowShowState GetRestoredState() const override;
  ui::mojom::WindowShowState GetWindowShowState() const override;
  void SetBounds(const gfx::Rect& bounds) override;
  void FlashFrame(bool flash) override;
  ui::ZOrderLevel GetZOrderLevel() const override;
  void SetZOrderLevel(ui::ZOrderLevel order) override;
  std::string GetWorkspace() const override;
  bool IsVisibleOnAllWorkspaces() const override;
  bool GetCanResize() override;
  void SetResizableFromWebApi(std::optional<bool> resizable) override;
  ui::NativeTheme* GetNativeTheme() override;
  const ui::ThemeProvider* GetThemeProvider() const override;
  const ui::ColorProvider* GetColorProvider() const override;
  std::vector<StatusBubble*> GetStatusBubbles() override;
  void UpdateTitleBar() override;
  void SetFocusToLocationBar(bool is_user_initiated) override;
  void SetTopControlsShownRatio(content::WebContents* contents, float ratio) override;
  bool DoBrowserControlsShrinkRendererSize(
      const content::WebContents* contents) const override;
  int GetTopControlsHeight() const override;
  void SetTopControlsGestureScrollInProgress(bool in_progress) override;
  void UpdateLoadingAnimations(bool is_visible) override;
  autofill::AutofillBubbleHandler* GetAutofillBubbleHandler() override;
  LocationBar* GetLocationBar() const override;
  PinnedToolbarActions* GetPinnedToolbarActions() override;
  void UpdateReloadStopState(bool is_loading, bool force) override;
  void UpdateToolbar(content::WebContents* contents) override;
  bool UpdateToolbarSecurityState() override;
  void UpdateCustomTabBarVisibility(bool visible, bool animate) override;
  void ResetToolbarTabState(content::WebContents* contents) override;
  void FocusToolbar() override;
  void ToolbarSizeChanged(bool is_animating) override;
  void TabDraggingStatusChanged(bool is_dragging) override;
  void LinkOpeningFromGesture(WindowOpenDisposition disposition) override;
  void FocusAppMenu() override;
  bool IsTabStripEditable() const override;
  void DisableTabStripEditingForTesting() override;
  bool IsToolbarVisible() const override;
  bool IsToolbarShowing() const override;
  bool IsLocationBarVisible() const override;
  void ShowUpdateChromeDialog() override;
  void ShowIntentPickerBubble(
      std::vector<apps::IntentPickerAppInfo> app_info,
      bool show_stay_in_browser,
      bool show_remember_selection,
      apps::IntentPickerBubbleType bubble_type,
      const std::optional<url::Origin>& initiating_origin,
      IntentPickerResponse callback) override;
  void ShowBookmarkBubble(const GURL& url, bool already_bookmarked) override;
  ShowTranslateBubbleResult ShowTranslateBubble(
      content::WebContents* contents,
      translate::TranslateStep step,
      const std::string& source_language,
      const std::string& target_language,
      translate::TranslateErrors error_type,
      bool is_user_gesture) override;
  DownloadBubbleUIController* GetDownloadBubbleUIController() override;
  void ShowAppMenu() override;
  void PreHandleDragUpdate(const content::DropData& drop_data,
                           const gfx::PointF& point) override;
  void PreHandleDragExit() override;
  void HandleDragEnded() override;
  void ShowAvatarBubbleFromAvatarButton(bool is_source_accelerator) override;
  void ShowHatsDialog(
      const std::string& site_id,
      const std::optional<std::string>& hats_histogram_name,
      std::optional<uint64_t> hats_survey_ukm_id,
      base::OnceClosure success_callback,
      base::OnceClosure failure_callback,
      const SurveyBitsData& product_specific_bits_data,
      const SurveyStringData& product_specific_string_data) override;
  void CreateTabSearchBubble() override;
  void CloseTabSearchBubble() override;
  void ShowIncognitoClearBrowsingDataDialog() override;
  void ShowIncognitoHistoryDisclaimerDialog() override;
  bool IsUnframedModeEnabled() const override;
  void ShowChromeLabs() override;
  void OnActiveTabChanged(content::WebContents* old_contents,
                          content::WebContents* new_contents,
                          int index,
                          int reason) override;
  void OnTabDetached(content::WebContents* contents, bool was_active) override;
  gfx::Size GetContentsSize() const override;
  void SetContentsSize(const gfx::Size& size) override;
  std::unique_ptr<FindBar> CreateFindBar() override;
  void ConfirmBrowserCloseWithPendingDownloads(
      int download_count,
      DownloadCloseType dialog_type,
      base::OnceCallback<void(bool)> callback) override;
  void ShowEmojiPanel() override;
  std::unique_ptr<content::EyeDropper> OpenEyeDropper(
      content::RenderFrameHost* frame,
      content::EyeDropperListener* listener) override;
  void ShowCaretBrowsingDialog() override;
  ui::AcceleratorProvider* GetAcceleratorProvider() override;
  ExclusiveAccessContext* GetExclusiveAccessContext() override;
  web_modal::WebContentsModalDialogHost* GetWebContentsModalDialogHost() override;
  web_modal::WebContentsModalDialogHost* GetWebContentsModalDialogHostFor(
      content::WebContents* web_contents) override;
  BrowserView* AsBrowserView() override;
  bool GetAcceleratorForCommandId(int command_id,
                                  ui::Accelerator* accelerator) const override;
  content::KeyboardEventProcessingResult PreHandleKeyboardEvent(
      const input::NativeWebKeyboardEvent& event) override;
  bool HandleKeyboardEvent(const input::NativeWebKeyboardEvent& event) override;

 protected:
  void DeleteBrowserWindow() override;

 private:
  void RegisterAccelerators();
  int GetCommandId(const ui::Accelerator& accelerator) const;
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;
  bool CanHandleAccelerators() const override;
  void OnViewBoundsChanged(views::View* view) override;
  void OnWidgetBoundsChanged(views::Widget* widget,
                             const gfx::Rect& bounds) override;
  void OnViewIsDeleting(views::View* view) override;
  void OnViewHierarchyWillBeDeleted(views::View* view) override;
  void OnWindowCloseRequested(views::Widget::ClosedReason reason);
  void PaintAsActiveChanged();
  void OnFullscreenChanged(bool fullscreen);
  void TearDownBrowserElements();
  gfx::Rect GetPageBoundsInScreen() const;

  const raw_ptr<BrowserWindowInterface> browser_;
  bool tab_strip_editable_ = true;
  bool tab_dragging_ = false;
  std::unique_ptr<views::WidgetDelegate> delegate_;
  views::Widget widget_;
  std::map<ui::Accelerator, int> accelerators_;
  views::UnhandledKeyboardEventHandler unhandled_keyboard_event_handler_;
  base::WeakPtr<BrowserToolbar> toolbar_;
  raw_ptr<BrowserPageView> page_ = nullptr;
  std::unique_ptr<WidgetModalDialogHost> modal_dialog_host_;
  std::unique_ptr<WidgetExclusiveAccessContext> exclusive_access_;
  std::unique_ptr<DevtoolsUIController> devtools_;
  std::unique_ptr<FindBarOwner> find_bar_owner_;
  std::unique_ptr<enterprise_data_protection::DataProtectionUIController>
      data_protection_;
  base::ScopedObservation<views::View, views::ViewObserver> page_observation_{
      this};
  base::ScopedObservation<views::View, views::ViewObserver> viewport_observation_{
      this};
  base::CallbackListSubscription paint_as_active_subscription_;
  std::unique_ptr<WebUIToolbarExtensionsContainer> extensions_container_;
  std::unique_ptr<ui::ScopedUnownedUserData<ExtensionsContainer>>
      extensions_registration_;
  std::unique_ptr<ui::ScopedUnownedUserData<ExtensionsContainerViews>>
      extensions_views_registration_;
  ui::ScopedUnownedUserData<BrowserWindowWidget> registration_;
  base::WeakPtrFactory<BrowserWindowWidget> weak_factory_{this};
};

}  // namespace huazhu

#endif  // CHROME_BROWSER_UI_HUAZHU_BROWSER_WINDOW_WIDGET_H_
