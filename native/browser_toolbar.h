#ifndef CHROME_BROWSER_UI_HUAZHU_BROWSER_TOOLBAR_H_
#define CHROME_BROWSER_UI_HUAZHU_BROWSER_TOOLBAR_H_

#include <memory>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/layout/box_layout_view.h"

class BrowserWindowInterface;

namespace views {
class MdTextButton;
class MenuRunner;
}

namespace huazhu {

class DownloadActivity;

class BrowserToolbar final : public views::BoxLayoutView,
                             private TabStripModelObserver,
                             private views::TextfieldController,
                             public ui::SimpleMenuModel::Delegate {
  METADATA_HEADER(BrowserToolbar, views::BoxLayoutView)

 public:
  explicit BrowserToolbar(BrowserWindowInterface& browser);
  ~BrowserToolbar() override;

  static std::u16string WindowTitle(BrowserWindowInterface& browser);

  base::WeakPtr<BrowserToolbar> GetWeakPtr();
  void Refresh();
  void FocusAddress();
  void ShowAppMenu();
  void ShowTabs();
  void ToggleExtensions();
  void CloseMenu();

 private:
  void Update();
  void SelectTab(tabs::TabHandle handle, bool close);
  void Navigate();
  void BeginMenu();
  void OpenMenu(views::View* anchor);
  void ExecuteCommand(int id, int event_flags) override;
  bool IsCommandIdEnabled(int id) const override;
  bool HandleKeyEvent(views::Textfield* sender, const ui::KeyEvent& key) override;
  void OnTabStripModelChanged(TabStripModel* model,
                              const TabStripModelChange& change,
                              const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab, TabChangeType change) override;
  void OnTabStripModelDestroyed(TabStripModel* model) override;

  const base::WeakPtr<BrowserWindowInterface> browser_;
  raw_ptr<TabStripModel> model_;
  raw_ptr<views::BoxLayoutView> strip_ = nullptr;
  raw_ptr<views::MdTextButton> back_ = nullptr;
  raw_ptr<views::MdTextButton> forward_ = nullptr;
  raw_ptr<views::MdTextButton> reload_ = nullptr;
  raw_ptr<views::MdTextButton> downloads_button_ = nullptr;
  std::unique_ptr<DownloadActivity> downloads_;
  raw_ptr<views::MdTextButton> menu_button_ = nullptr;
  raw_ptr<views::MdTextButton> extensions_button_ = nullptr;
  raw_ptr<views::Textfield> address_ = nullptr;
  std::vector<tabs::TabHandle> displayed_tabs_;
  tabs::TabHandle active_;
  std::u16string displayed_url_;
  bool pending_ = false;
  std::unique_ptr<ui::SimpleMenuModel> menu_;
  std::unique_ptr<views::MenuRunner> runner_;
  std::vector<tabs::TabHandle> menu_tabs_;
  std::vector<std::string> menu_extensions_;
  base::WeakPtrFactory<BrowserToolbar> weak_factory_{this};
};

}  // namespace huazhu

#endif  // CHROME_BROWSER_UI_HUAZHU_BROWSER_TOOLBAR_H_
