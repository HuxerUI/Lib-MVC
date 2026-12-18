#include <huxerui/mvc/overlay.h>

#include <stdexcept>

#include <huxerui/theme.h>
#include <huxerui/view.h>

#include <huxerui/mvc/view.h>
#include <huxerui/mvc/view_controller.h>

namespace huxerui::mvc {

namespace {

[[huxerui::composable]]
huxerui::View WrapThemedDialogSurface(huxerui::View content) {
  const huxerui::ThemeSpec& theme = huxerui::UseTheme();
  return huxerui::Stack{std::move(content)}.With(
      huxerui::Background{theme.colors.surface_container_high},
      huxerui::CornerRadius(theme.shapes.medium),
      huxerui::Shadow{huxerui::Color::Rgb(0, 0, 0, 0.24F), {}, theme.elevation.high, 0.0F},
      huxerui::Padding(theme.spacing.large),
      huxerui::Frame{.min_width = 280.0F, .max_width = 480.0F}
  );
}

} // namespace

void HxOverlayHost::AttachHandles(huxerui::ToastHandle toast, huxerui::SnackBarHandle snack_bar,
                                  huxerui::DialogHandle dialog, huxerui::BottomSheetHandle bottom_sheet,
                                  huxerui::PopupHandle popup, huxerui::MenuHandle menu) noexcept {
  toast_ = std::move(toast);
  snack_bar_ = std::move(snack_bar);
  dialog_ = std::move(dialog);
  bottom_sheet_ = std::move(bottom_sheet);
  popup_ = std::move(popup);
  menu_ = std::move(menu);
}

void HxOverlayHost::Reset() noexcept {
  toast_.reset();
  snack_bar_.reset();
  dialog_.reset();
  bottom_sheet_.reset();
  popup_.reset();
  menu_.reset();
}

bool HxOverlayHost::IsAttached() const noexcept {
  return dialog_.has_value();
}

huxerui::LayerId HxOverlayHost::ShowToast(huxerui::StringVariant message, huxerui::ToastOptions options) const {
  if (!toast_) {
    return 0;
  }
  return toast_->Show(std::move(message), options);
}

huxerui::LayerId HxOverlayHost::ShowSnackBar(huxerui::StringVariant message, huxerui::SnackBarOptions options) const {
  if (!snack_bar_) {
    return 0;
  }
  return snack_bar_->Show(std::move(message), options);
}

huxerui::LayerId HxOverlayHost::ShowSnackBar(huxerui::StringVariant message, huxerui::StringVariant action,
                                             std::function<void()> on_action, huxerui::SnackBarOptions options) const {
  if (!snack_bar_) {
    return 0;
  }
  return snack_bar_->Show(std::move(message), std::move(action), std::move(on_action), options);
}

huxerui::LayerId HxOverlayHost::ShowAlert(huxerui::StringVariant title, huxerui::StringVariant message,
                                          huxerui::StringVariant positive, std::function<void()> on_positive,
                                          std::optional<huxerui::StringVariant> negative,
                                          std::function<void()> on_negative, huxerui::DialogOptions options) const {
  if (!dialog_) {
    return 0;
  }
  if (negative.has_value()) {
    return dialog_->Show(std::move(title), std::move(message), std::move(positive), std::move(*negative),
                         std::move(on_positive), std::move(on_negative), std::move(options));
  }
  return dialog_->Show(std::move(title), std::move(message), std::move(positive), std::move(on_positive),
                       std::move(options));
}

huxerui::LayerId HxOverlayHost::PresentDialog(HxRef<HxViewController> controller,
                                              HxDialogPresentationOptions options) const {
  if (!controller) {
    throw std::invalid_argument("HuxerUI MVC PresentDialog controller must not be null");
  }
  if (!dialog_) {
    return 0;
  }
  const bool themed_surface = options.themed_surface;
  return dialog_->Show(
      [controller = std::move(controller), themed_surface](huxerui::DialogContext context) -> huxerui::View {
        controller->SetDismissAction([context]() { return context.Dismiss(); });
        huxerui::View content = controller->AsView();
        return themed_surface ? WrapThemedDialogSurface(std::move(content)) : std::move(content);
      },
      std::move(options.dialog)
  );
}

huxerui::LayerId HxOverlayHost::PresentDialog(HxRef<HxView> content, HxDialogPresentationOptions options) const {
  if (!content) {
    throw std::invalid_argument("HuxerUI MVC PresentDialog view must not be null");
  }
  if (!dialog_) {
    return 0;
  }
  const bool themed_surface = options.themed_surface;
  return dialog_->Show(
      [content = std::move(content), themed_surface]() -> huxerui::View {
        huxerui::View view = content->AsView();
        return themed_surface ? WrapThemedDialogSurface(std::move(view)) : std::move(view);
      },
      std::move(options.dialog)
  );
}

huxerui::LayerId HxOverlayHost::PresentBottomSheet(HxRef<HxViewController> controller,
                                                   huxerui::BottomSheetOptions options) const {
  if (!controller) {
    throw std::invalid_argument("HuxerUI MVC PresentBottomSheet controller must not be null");
  }
  if (!bottom_sheet_) {
    return 0;
  }
  return bottom_sheet_->Show(
      [controller = std::move(controller)](huxerui::BottomSheetContext context) -> huxerui::View {
        controller->SetDismissAction([context]() { return context.Dismiss(); });
        return controller->AsView();
      },
      std::move(options)
  );
}

huxerui::LayerId HxOverlayHost::PresentBottomSheet(HxRef<HxView> content,
                                                   huxerui::BottomSheetOptions options) const {
  if (!content) {
    throw std::invalid_argument("HuxerUI MVC PresentBottomSheet view must not be null");
  }
  if (!bottom_sheet_) {
    return 0;
  }
  return bottom_sheet_->Show([content = std::move(content)]() -> huxerui::View { return content->AsView(); },
                             std::move(options));
}

huxerui::LayerId HxOverlayHost::ShowPopup(const HxRef<HxView>& anchor, HxRef<HxView> content,
                                          huxerui::PopupOptions options) const {
  if (!content) {
    throw std::invalid_argument("HuxerUI MVC ShowPopup view must not be null");
  }
  if (!popup_ || !anchor || !anchor->ViewHandle()) {
    return 0;
  }
  return popup_->Show(*anchor->ViewHandle(),
                      [content = std::move(content)]() -> huxerui::View { return content->AsView(); },
                      std::move(options));
}

huxerui::LayerId HxOverlayHost::ShowPopupAt(huxerui::Point point, HxRef<HxView> content,
                                            huxerui::PopupOptions options) const {
  if (!content) {
    throw std::invalid_argument("HuxerUI MVC ShowPopupAt view must not be null");
  }
  if (!popup_) {
    return 0;
  }
  return popup_->ShowAt(point, [content = std::move(content)]() -> huxerui::View { return content->AsView(); },
                        std::move(options));
}

huxerui::LayerId HxOverlayHost::ShowMenu(const HxRef<HxView>& anchor, std::vector<huxerui::MenuEntry> entries,
                                         huxerui::MenuOptions options) const {
  if (!menu_ || !anchor || !anchor->ViewHandle()) {
    return 0;
  }
  return menu_->Show(*anchor->ViewHandle(), std::move(entries), std::move(options));
}

huxerui::LayerId HxOverlayHost::ShowMenuAt(huxerui::Point point, std::vector<huxerui::MenuEntry> entries,
                                           huxerui::MenuOptions options) const {
  if (!menu_) {
    return 0;
  }
  return menu_->ShowAt(point, std::move(entries), std::move(options));
}

bool HxOverlayHost::Dismiss(huxerui::LayerId id) const {
  if (id == 0) {
    return false;
  }
  if (dialog_ && dialog_->Dismiss(id)) {
    return true;
  }
  if (bottom_sheet_ && bottom_sheet_->Dismiss(id)) {
    return true;
  }
  if (popup_ && popup_->Dismiss(id)) {
    return true;
  }
  if (menu_ && menu_->Dismiss(id)) {
    return true;
  }
  if (toast_ && toast_->Dismiss(id)) {
    return true;
  }
  if (snack_bar_ && snack_bar_->Dismiss(id)) {
    return true;
  }
  return false;
}

} // namespace huxerui::mvc
