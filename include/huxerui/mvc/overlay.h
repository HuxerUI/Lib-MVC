#pragma once

/// @file
/// @brief Overlay presentation helpers bridging Core Dialog, BottomSheet, Toast, SnackBar, Popup, and Menu handles.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/overlay.h> and link HuxerUI::MVC. HxOverlayHost is captured automatically
/// inside HxViewController's composition scope so controllers can show alerts, modal sheets, passive toasts,
/// actionable snackbars, anchored popups, and context menus imperatively without calling composition-bound hooks.

#include <functional>
#include <optional>
#include <vector>

#include <huxerui/geometry.h>
#include <huxerui/layer.h>
#include <huxerui/presentation.h>
#include <huxerui/resource.h>
#include <huxerui/view.h>

#include <huxerui/mvc/object.h>

namespace huxerui::mvc {

class HxView;
class HxViewController;

/// @brief Selects how a modal HxViewController is presented over the current window.
enum class HxModalStyle {
  /// Presents the controller inside a centered modal Dialog layer.
  Dialog,
  /// Presents the controller inside a bottom-aligned modal BottomSheet layer.
  BottomSheet,
};

/// @brief Configures modal Dialog presentation of a custom HxView or HxViewController.
struct HxDialogPresentationOptions {
  /// Core Dialog dismissal, barrier, and initial-focus options.
  huxerui::DialogOptions dialog{};
  /// When true, wraps custom content in a themed card surface following the active ThemeSpec (background, radius,
  /// shadow, padding, and standard dialog width bounds). Set to false to supply an unstyled custom surface.
  bool themed_surface = true;
};

/// @brief Window-bound overlay dispatcher captured during an HxViewController's composition.
///
/// Most applications invoke overlay methods directly on HxViewController rather than using HxOverlayHost directly.
/// Operations return 0 (an invalid LayerId) when called before the owning controller has mounted or after unmount.
class HxOverlayHost final {
public:
  HxOverlayHost() = default;
  HxOverlayHost(const HxOverlayHost&) = default;
  HxOverlayHost(HxOverlayHost&&) noexcept = default;
  HxOverlayHost& operator=(const HxOverlayHost&) = default;
  HxOverlayHost& operator=(HxOverlayHost&&) noexcept = default;
  ~HxOverlayHost() = default;

  /// @brief Reports whether live window presentation handles are currently captured.
  /// @return True while mounted in a live window composition; false otherwise.
  bool IsAttached() const noexcept;

  /// @brief Displays a passive timed Toast message.
  /// @param message Localized or literal message text.
  /// @param options Toast duration options.
  /// @return LayerId of the presented Toast, or 0 if not attached.
  huxerui::LayerId ShowToast(huxerui::StringVariant message, huxerui::ToastOptions options = {}) const;

  /// @brief Displays a message-only SnackBar banner, replacing any active SnackBar.
  /// @param message Localized or literal message text.
  /// @param options SnackBar duration options.
  /// @return LayerId of the presented SnackBar, or 0 if not attached.
  huxerui::LayerId ShowSnackBar(huxerui::StringVariant message, huxerui::SnackBarOptions options = {}) const;

  /// @brief Displays an actionable SnackBar banner, replacing any active SnackBar.
  /// @param message Localized or literal message text.
  /// @param action Action button label.
  /// @param on_action Callback invoked when the user activates the action button.
  /// @param options SnackBar duration options.
  /// @return LayerId of the presented SnackBar, or 0 if not attached.
  huxerui::LayerId ShowSnackBar(huxerui::StringVariant message, huxerui::StringVariant action,
                                std::function<void()> on_action, huxerui::SnackBarOptions options = {}) const;

  /// @brief Displays a standard themed alert Dialog with one or two action buttons.
  /// @param title Dialog heading text.
  /// @param message Dialog body text.
  /// @param positive Primary action button label (may be empty for an informational alert).
  /// @param on_positive Callback invoked when the primary button is clicked.
  /// @param negative Optional secondary action button label; omit for a single-button alert.
  /// @param on_negative Callback invoked when the secondary button is clicked.
  /// @param options Core Dialog dismissal and focus options.
  /// @return LayerId of the presented Dialog, or 0 if not attached.
  huxerui::LayerId ShowAlert(huxerui::StringVariant title, huxerui::StringVariant message,
                             huxerui::StringVariant positive = {}, std::function<void()> on_positive = {},
                             std::optional<huxerui::StringVariant> negative = std::nullopt,
                             std::function<void()> on_negative = {}, huxerui::DialogOptions options = {}) const;

  /// @brief Presents an HxViewController inside a modal Dialog and wires its Dismiss() action.
  /// @param controller Non-null view controller to present.
  /// @param options Dialog dismissal, focus, and themed-surface options.
  /// @return LayerId of the presented Dialog, or 0 if not attached.
  /// @throws std::invalid_argument If controller is null.
  huxerui::LayerId PresentDialog(HxRef<HxViewController> controller, HxDialogPresentationOptions options = {}) const;

  /// @brief Presents an HxView inside a modal Dialog.
  /// @param content Non-null view to display inside the dialog.
  /// @param options Dialog dismissal, focus, and themed-surface options.
  /// @return LayerId of the presented Dialog, or 0 if not attached.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId PresentDialog(HxRef<HxView> content, HxDialogPresentationOptions options = {}) const;

  /// @brief Presents an HxViewController inside a modal BottomSheet and wires its Dismiss() action.
  /// @param controller Non-null view controller to present.
  /// @param options BottomSheet dismissal options.
  /// @return LayerId of the presented BottomSheet, or 0 if not attached.
  /// @throws std::invalid_argument If controller is null.
  huxerui::LayerId PresentBottomSheet(HxRef<HxViewController> controller,
                                      huxerui::BottomSheetOptions options = {}) const;

  /// @brief Presents an HxView inside a modal BottomSheet.
  /// @param content Non-null view to display inside the sheet.
  /// @param options BottomSheet dismissal options.
  /// @return LayerId of the presented BottomSheet, or 0 if not attached.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId PresentBottomSheet(HxRef<HxView> content, huxerui::BottomSheetOptions options = {}) const;

  /// @brief Displays an HxView Popup anchored to a mounted HxView.
  /// @param anchor Mounted anchor view supplying a live ViewHandle.
  /// @param content Non-null view displayed inside the popup.
  /// @param options Popup placement, offset, focus, and dismissal options.
  /// @return LayerId of the presented Popup, or 0 if not attached or anchor is unmounted.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId ShowPopup(const HxRef<HxView>& anchor, HxRef<HxView> content,
                             huxerui::PopupOptions options = {}) const;

  /// @brief Displays an HxView Popup positioned at a fixed window-local logical point.
  /// @param point Anchor position in window logical coordinates.
  /// @param content Non-null view displayed inside the popup.
  /// @param options Popup placement, offset, focus, and dismissal options.
  /// @return LayerId of the presented Popup, or 0 if not attached.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId ShowPopupAt(huxerui::Point point, HxRef<HxView> content, huxerui::PopupOptions options = {}) const;

  /// @brief Displays a semantic Menu anchored to a mounted HxView.
  /// @param anchor Mounted anchor view supplying a live ViewHandle.
  /// @param entries Ordered MenuItem and MenuSection entries.
  /// @param options Menu placement, width, and dismissal options.
  /// @return LayerId of the presented Menu, or 0 if not attached or anchor is unmounted.
  huxerui::LayerId ShowMenu(const HxRef<HxView>& anchor, std::vector<huxerui::MenuEntry> entries,
                            huxerui::MenuOptions options = {}) const;

  /// @brief Displays a semantic Menu positioned at a fixed window-local logical point.
  /// @param point Anchor position in window logical coordinates.
  /// @param entries Ordered MenuItem and MenuSection entries.
  /// @param options Menu placement, width, and dismissal options.
  /// @return LayerId of the presented Menu, or 0 if not attached.
  huxerui::LayerId ShowMenuAt(huxerui::Point point, std::vector<huxerui::MenuEntry> entries,
                              huxerui::MenuOptions options = {}) const;

  /// @brief Dismisses any overlay previously presented through this host by its LayerId.
  /// @param id LayerId returned by a Show*() or Present*() call.
  /// @return True if an active overlay matched id and began dismissal; false otherwise.
  bool Dismiss(huxerui::LayerId id) const;

private:
  void AttachHandles(huxerui::ToastHandle toast, huxerui::SnackBarHandle snack_bar, huxerui::DialogHandle dialog,
                     huxerui::BottomSheetHandle bottom_sheet, huxerui::PopupHandle popup,
                     huxerui::MenuHandle menu) noexcept;
  void Reset() noexcept;

  std::optional<huxerui::ToastHandle> toast_;
  std::optional<huxerui::SnackBarHandle> snack_bar_;
  std::optional<huxerui::DialogHandle> dialog_;
  std::optional<huxerui::BottomSheetHandle> bottom_sheet_;
  std::optional<huxerui::PopupHandle> popup_;
  std::optional<huxerui::MenuHandle> menu_;

  friend class HxViewController;
  friend huxerui::View RenderHxViewControllerScope(HxWeak<HxViewController> weak_self, bool include_page_transition);
};

} // namespace huxerui::mvc
