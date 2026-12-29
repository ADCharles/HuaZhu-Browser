#ifndef CHROME_BROWSER_UI_HUAZHU_CONFIRMATION_STYLE_H_
#define CHROME_BROWSER_UI_HUAZHU_CONFIRMATION_STYLE_H_

#include "ui/base/ui_base_types.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/gfx/font_list.h"
#include "ui/views/bubble/bubble_frame_view.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/view_utils.h"
#include "ui/views/window/dialog_delegate.h"

namespace huazhu {

inline gfx::FontList ConfirmationFont(int size, gfx::Font::Weight weight) {
  return gfx::FontList({"Segoe UI", "Microsoft YaHei UI", "Microsoft YaHei"},
                       gfx::Font::NORMAL, size, weight);
}

inline void ConfigureConfirmation(views::DialogDelegate& dialog) {
  dialog.set_corner_radius(14);
  dialog.set_fixed_width(400);
  dialog.SetButtonStyle(ui::mojom::DialogButton::kCancel,
                        ui::ButtonStyle::kDefault);
  dialog.SetButtonStyle(ui::mojom::DialogButton::kOk,
                        ui::ButtonStyle::kProminent);
}

inline void StyleConfirmationText(views::View& view) {
  if (auto* label = views::AsViewClass<views::Label>(&view)) {
    label->SetFontList(ConfirmationFont(14, gfx::Font::Weight::NORMAL));
    label->SetLineHeight(22);
    return;
  }
  for (views::View* child : view.children()) {
    StyleConfirmationText(*child);
  }
}

inline void StyleConfirmation(views::DialogDelegate& dialog,
                              std::unique_ptr<views::View> title) {
  if (auto* frame = dialog.GetBubbleFrameView()) {
    frame->SetTitleView(std::move(title));
  }
  if (auto* body = dialog.GetContentsView()) {
    StyleConfirmationText(*body);
  }
  for (auto* button : {dialog.GetCancelButton(), dialog.GetOkButton()}) {
    if (!button) continue;
    button->SetCornerRadius(8);
    button->SetStrokeColorOverrideDeprecated(SK_ColorTRANSPARENT);
    if (auto* ring = views::FocusRing::Get(button)) {
      ring->SetHaloThickness(1);
      ring->SetHaloInset(-2);
      ring->SetColorId(ui::kColorSysOutline);
    }
    if (button == dialog.GetOkButton()) {
      button->SetBgColorOverrideDeprecated(SkColorSetRGB(35, 96, 194));
      button->SetEnabledTextColors(SK_ColorWHITE);
    } else {
      button->SetBgColorOverrideDeprecated(SK_ColorTRANSPARENT);
      button->SetEnabledTextColors(ui::kColorSysOnSurface);
    }
    button->SetFontList(ConfirmationFont(14, gfx::Font::Weight::MEDIUM));
    button->SetMinSize(gfx::Size(88, 36));
  }
}

inline std::unique_ptr<views::Label> ConfirmationTitle(std::u16string text) {
  auto label = std::make_unique<views::Label>(text);
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  label->SetMultiLine(true);
  label->SetAllowCharacterBreak(true);
  label->SetFontList(ConfirmationFont(17, gfx::Font::Weight::MEDIUM));
  label->SetLineHeight(26);
  return label;
}

}  // namespace huazhu
#endif
