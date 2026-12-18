#pragma once

/// @file
/// @brief Base imperative view class bridging stateful C++20 objects to fine-grained HuxerUI Scope recomposition.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/view.h> and link HuxerUI::MVC. Each HxView stores authoritative property
/// values in plain C++ members so reads, writes, and RequestFocus() calls remain safe before RunApplication() and
/// before mount. When embedded via AsView(), each HxView owns an isolated huxerui::Scope and a lazily bound revision
/// State so mutating one leaf only recomposes that leaf.

#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <huxerui/animation.h>
#include <huxerui/color.h>
#include <huxerui/event.h>
#include <huxerui/geometry.h>
#include <huxerui/modifier.h>
#include <huxerui/paint.h>
#include <huxerui/presentation.h>
#include <huxerui/resource.h>
#include <huxerui/semantics.h>
#include <huxerui/state.h>
#include <huxerui/view.h>

#include <huxerui/mvc/object.h>

namespace huxerui::mvc {

/// @brief Controls how an HxView participates in layout, painting, and input handling.
enum class HxVisibility {
  /// Participates normally in layout, painting, and interaction.
  Visible,
  /// Keeps its measured layout space while painting fully transparent and rejecting interaction.
  Hidden,
  /// Omitted from parent container layout so it occupies zero space and inserts no spacing gap.
  Collapsed,
};

/// @brief Base class for every imperative UI element in Lib-MVC.
///
/// Enforces a strict single-parent tree invariant: an HxView can belong to at most one parent view at a time.
/// Common layout, visual, accessibility, and event properties are stored on HxView and applied inside its own
/// huxerui::Scope so updating a single view never invalidates its siblings or ancestors unless visibility changes
/// between Collapsed and non-Collapsed.
/// @code{.cpp}
/// auto label = HxMake<HxLabel>("Ready");
/// label->SetPadding(12.0F);
/// label->SetBackground(Color::Rgb(240, 244, 255));
/// label->SetCornerRadius(CornerRadii{8.0F});
/// @endcode
class HxView : public HxObject {
public:
  HxView(const HxView&) = delete;
  HxView& operator=(const HxView&) = delete;
  HxView(HxView&&) = delete;
  HxView& operator=(HxView&&) = delete;
  ~HxView() override = default;

  /// @brief Returns the globally unique, immutable identifier assigned to this view instance.
  ///
  /// Parent containers automatically attach this identifier as a stable reconciliation Key so sibling insertions,
  /// removals, and reorderings preserve focus, IME sessions, and scroll positions.
  /// @return Non-zero view identifier unique for the lifetime of the process.
  std::uint64_t Id() const noexcept {
    return id_;
  }

  /// @brief Returns a weak handle to this view's current parent view, or empty if unattached.
  /// @return Non-owning weak reference to the parent view.
  HxWeak<HxView> Parent() const noexcept;

  /// @brief Reports whether this view is currently attached to a parent view.
  /// @return True when a live parent view owns this view.
  bool HasParent() const noexcept;

  /// @brief Reports whether this view is an ancestor of candidate in the current tree.
  /// @param candidate View to test.
  /// @return True if this view appears on candidate's parent chain.
  bool IsAncestorOf(const HxView& candidate) const noexcept;

  /// @brief Detaches this view from its current parent view, if attached.
  void RemoveFromParent();

  /// @brief Sets the visibility mode for this view.
  ///
  /// Transitioning into or out of HxVisibility::Collapsed notifies the parent view so layout spacing updates cleanly.
  /// @param visibility Target visibility mode.
  void SetVisibility(HxVisibility visibility);

  /// @brief Returns the configured visibility mode.
  /// @return Current HxVisibility value.
  HxVisibility Visibility() const noexcept {
    return visibility_;
  }

  /// @brief Convenience setter toggling between HxVisibility::Visible and HxVisibility::Collapsed.
  /// @param visible True for Visible; false for Collapsed.
  void SetVisible(bool visible) {
    SetVisibility(visible ? HxVisibility::Visible : HxVisibility::Collapsed);
  }

  /// @brief Reports whether this view is in HxVisibility::Visible mode.
  /// @return True when Visibility() == HxVisibility::Visible.
  bool IsVisible() const noexcept {
    return visibility_ == HxVisibility::Visible;
  }

  /// @brief Enables or disables user interaction for this view and its descendants.
  /// @param enabled True to enable interaction; false to disable it.
  void SetEnabled(bool enabled);

  /// @brief Reports whether this view is locally enabled.
  /// @return Local enabled flag (an ancestor may still disable the subtree).
  bool IsEnabled() const noexcept {
    return enabled_;
  }

  /// @brief Explicitly overrides keyboard focus eligibility for this view.
  /// @param focusable True or false to force eligibility; std::nullopt restores the underlying control default.
  void SetFocusable(std::optional<bool> focusable);

  /// @brief Returns the explicit focusable override, if any.
  /// @return Optional boolean override.
  const std::optional<bool>& Focusable() const noexcept {
    return focusable_;
  }

  /// @brief Requests logical keyboard focus for this view.
  ///
  /// Safe to call before mount or before RunApplication(): when unmounted, the focus request is queued and flushed
  /// automatically inside Lifecycle setup once mounted.
  /// @param focus_visible Whether to display focus indication when focus succeeds.
  /// @return True if focus was acquired immediately; false if queued for mount or rejected.
  bool RequestFocus(bool focus_visible = false);

  /// @brief Sets content padding insets around this view's inner content.
  /// @param insets Edge insets, or std::nullopt to remove explicit padding.
  void SetPadding(std::optional<huxerui::EdgeInsets> insets);

  /// @brief Sets uniform content padding on all four edges.
  /// @param all Padding distance in logical pixels.
  void SetPadding(float all) {
    SetPadding(huxerui::EdgeInsets::All(all));
  }

  /// @brief Returns the configured padding override, if any.
  /// @return Optional edge insets.
  const std::optional<huxerui::EdgeInsets>& Padding() const noexcept {
    return padding_;
  }

  /// @brief Sets explicit width/height preferences and min/max size constraints.
  /// @param frame Frame constraints, or std::nullopt to clear explicit sizing.
  void SetFrame(std::optional<huxerui::Frame> frame);

  /// @brief Returns the configured Frame constraint, if any.
  /// @return Optional Frame value.
  const std::optional<huxerui::Frame>& Frame() const noexcept {
    return frame_;
  }

  /// @brief Assigns a proportional main-axis growth factor inside compatible parent layouts.
  /// @param factor Positive growth weight, zero to opt out, or std::nullopt to clear.
  void SetGrow(std::optional<float> factor);

  /// @brief Returns the configured main-axis growth factor, if any.
  /// @return Optional growth factor.
  const std::optional<float>& Grow() const noexcept {
    return grow_;
  }

  /// @brief Sets compression priority when a parent Row or Column lacks main-axis space.
  /// @param priority Relative priority (higher values shrink later), or std::nullopt to clear.
  void SetLayoutPriority(std::optional<float> priority);

  /// @brief Returns the configured layout compression priority, if any.
  /// @return Optional priority value.
  const std::optional<float>& LayoutPriority() const noexcept {
    return layout_priority_;
  }

  /// @brief Sets the background fill painted behind this view's content.
  /// @param fill Solid color, gradient, or image fill, or std::nullopt to clear.
  void SetBackground(std::optional<huxerui::VisualFill> fill);

  /// @brief Returns the configured background fill, if any.
  /// @return Optional VisualFill.
  const std::optional<huxerui::VisualFill>& Background() const noexcept {
    return background_;
  }

  /// @brief Sets the border painted inside this view's bounds and corner shape.
  /// @param border Border color and width, or std::nullopt to clear.
  void SetBorder(std::optional<huxerui::Border> border);

  /// @brief Returns the configured border, if any.
  /// @return Optional Border.
  const std::optional<huxerui::Border>& Border() const noexcept {
    return border_;
  }

  /// @brief Sets corner radii for background, border, clipping, and hit containment.
  /// @param radii Per-corner radii, or std::nullopt to clear.
  void SetCornerRadius(std::optional<huxerui::CornerRadii> radii);

  /// @brief Sets uniform corner radius on all four corners.
  /// @param radius Radius in logical pixels.
  void SetCornerRadius(float radius) {
    SetCornerRadius(huxerui::CornerRadii{radius});
  }

  /// @brief Returns the configured corner radii, if any.
  /// @return Optional CornerRadii.
  const std::optional<huxerui::CornerRadii>& CornerRadius() const noexcept {
    return corner_radius_;
  }

  /// @brief Sets an outer drop shadow painted behind this view.
  /// @param shadow Shadow configuration, or std::nullopt to clear.
  void SetShadow(std::optional<huxerui::Shadow> shadow);

  /// @brief Returns the configured drop shadow, if any.
  /// @return Optional Shadow.
  const std::optional<huxerui::Shadow>& Shadow() const noexcept {
    return shadow_;
  }

  /// @brief Sets an explicit opacity multiplier in [0, 1].
  /// @param opacity Opacity value, or std::nullopt to use the default full opacity.
  void SetOpacity(std::optional<float> opacity);

  /// @brief Returns the configured opacity override, if any.
  /// @return Optional opacity value.
  const std::optional<float>& Opacity() const noexcept {
    return opacity_;
  }

  /// @brief Controls whether descendants are clipped to this view's resolved bounds and corner shape.
  /// @param clip True to clip descendants; false otherwise.
  void SetClipChildren(bool clip);

  /// @brief Reports whether descendant clipping is enabled.
  /// @return True when ClipChildren is active.
  bool ClipsChildren() const noexcept {
    return clip_children_;
  }

  /// @brief Sets a localized tooltip message displayed on hover, focus, or long press.
  /// @param message Tooltip text, or std::nullopt to remove the tooltip.
  void SetTooltip(std::optional<huxerui::StringVariant> message);

  /// @brief Returns the configured tooltip message, if any.
  /// @return Optional tooltip StringVariant.
  const std::optional<huxerui::StringVariant>& Tooltip() const noexcept {
    return tooltip_;
  }

  /// @brief Sets the mouse/pen pointer cursor shown while hovering this view.
  /// @param cursor Portable cursor kind, or std::nullopt to inherit from ancestors.
  void SetPointerCursor(std::optional<huxerui::PointerCursorKind> cursor);

  /// @brief Returns the configured pointer cursor override, if any.
  /// @return Optional PointerCursorKind.
  const std::optional<huxerui::PointerCursorKind>& PointerCursor() const noexcept {
    return pointer_cursor_;
  }

  /// @brief Sets explicit accessibility semantics metadata on this view.
  /// @param semantics Semantics override, or std::nullopt to rely on component defaults.
  void SetSemantics(std::optional<huxerui::Semantics> semantics);

  /// @brief Returns the configured semantics override, if any.
  /// @return Optional Semantics value.
  const std::optional<huxerui::Semantics>& Semantics() const noexcept {
    return semantics_;
  }

  /// @brief Binds or replaces the semantic click activation handler.
  /// @param handler Callback invoked on activation, or empty to clear.
  void SetOnClick(std::function<void()> handler);

  /// @brief Binds a weak-receiver click activation handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnClick(Receiver&& receiver, Callable&& callable) {
    SetOnClick(std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))));
  }

  /// @brief Binds or replaces the keyboard focus change handler.
  /// @param handler Callback receiving true when focused and false when blurred, or empty to clear.
  void SetOnFocusChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver keyboard focus change handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnFocusChanged(Receiver&& receiver, Callable&& callable) {
    SetOnFocusChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

  /// @brief Binds or replaces the unhandled key-down event handler.
  /// @param handler Callback returning true to consume the key event, or empty to clear.
  void SetOnKeyDown(std::function<bool(const huxerui::KeyEvent&)> handler);

  /// @brief Binds a weak-receiver key-down event handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const KeyEvent&) -> bool.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnKeyDown(Receiver&& receiver, Callable&& callable) {
    SetOnKeyDown(std::function<bool(const huxerui::KeyEvent&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds or replaces the unhandled key-up event handler.
  /// @param handler Callback returning true to consume the key event, or empty to clear.
  void SetOnKeyUp(std::function<bool(const huxerui::KeyEvent&)> handler);

  /// @brief Binds a weak-receiver key-up event handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const KeyEvent&) -> bool.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnKeyUp(Receiver&& receiver, Callable&& callable) {
    SetOnKeyUp(std::function<bool(const huxerui::KeyEvent&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds or replaces the top-down key intercept handler.
  /// @param handler Callback returning true to intercept before focused children, or empty to clear.
  void SetOnKeyIntercept(std::function<bool(const huxerui::KeyEvent&)> handler);

  /// @brief Binds a weak-receiver key intercept handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const KeyEvent&) -> bool.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnKeyIntercept(Receiver&& receiver, Callable&& callable) {
    SetOnKeyIntercept(std::function<bool(const huxerui::KeyEvent&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds or replaces the hover event handler.
  /// @param handler Callback receiving pointer enter/move/leave updates, or empty to clear.
  void SetOnHover(std::function<void(const huxerui::HoverEvent&)> handler);

  /// @brief Binds a weak-receiver hover event handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const HoverEvent&).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnHover(Receiver&& receiver, Callable&& callable) {
    SetOnHover(std::function<void(const huxerui::HoverEvent&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds or replaces the raw pointer event handler.
  /// @param handler Callback receiving raw pointer lifecycle events, or empty to clear.
  void SetOnPointer(std::function<void(const huxerui::PointerEvent&)> handler);

  /// @brief Binds a weak-receiver raw pointer event handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const PointerEvent&).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnPointer(Receiver&& receiver, Callable&& callable) {
    SetOnPointer(std::function<void(const huxerui::PointerEvent&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds or replaces the context-menu request handler.
  /// @param handler Callback receiving the window-local request point, or empty to clear.
  void SetOnContextMenuRequested(std::function<void(huxerui::Point)> handler);

  /// @brief Binds a weak-receiver context-menu request handler.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, Point).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnContextMenuRequested(Receiver&& receiver, Callable&& callable) {
    SetOnContextMenuRequested(std::function<void(huxerui::Point)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Replaces custom modifiers attached through the Core / Lib-* modifier escape hatch.
  ///
  /// Accepts any pack of copyable HuxerUI ViewModifier values (such as Core Backdrop, AnimateTo, SharedElement, or
  /// third-party Lib-LiquidGlass / Lib-CSS / Lib-Interaction modifiers) without relying on internal HuxerUI APIs.
  /// @tparam Modifiers Modifier types satisfying huxerui::ViewModifier.
  /// @param modifiers Modifiers applied left-to-right after built-in HxView modifiers.
  /// @code{.cpp}
  /// card->SetModifiers(huxerui::Backdrop{huxerui::BackdropFilter::GaussianBlur(8.0F)});
  /// @endcode
  template <huxerui::ViewModifier... Modifiers>
  void SetModifiers(Modifiers&&... modifiers) {
    custom_modifiers_.clear();
    if constexpr (sizeof...(Modifiers) > 0) {
      AddModifiers(std::forward<Modifiers>(modifiers)...);
    } else {
      Invalidate();
    }
  }

  /// @brief Appends one or more custom ViewModifier values to the escape-hatch list.
  /// @tparam Modifiers Modifier types satisfying huxerui::ViewModifier.
  /// @param modifiers Modifiers appended in left-to-right order.
  template <huxerui::ViewModifier... Modifiers>
    requires(sizeof...(Modifiers) > 0)
  void AddModifiers(Modifiers&&... modifiers) {
    auto stored = std::make_tuple(std::decay_t<Modifiers>(std::forward<Modifiers>(modifiers))...);
    custom_modifiers_.push_back([tuple = std::move(stored)](huxerui::View view) -> huxerui::View {
      return std::apply(
          [&](const auto&... items) -> huxerui::View { return std::move(view).With(items...); },
          tuple
      );
    });
    Invalidate();
  }

  /// @brief Removes all custom modifiers registered via SetModifiers() or AddModifiers().
  void ClearModifiers();

  /// @brief Appends a typed HuxerUI event handler through the generic event escape hatch.
  /// @tparam EventKey Core or library event key derived from huxerui::Event<Signature>.
  /// @tparam Handler Callable convertible to std::function<typename EventKey::Signature>.
  /// @param handler Event callback attached to the composed View.
  template <class EventKey, class Handler>
  void AddEventHandler(Handler&& handler) {
    std::function<typename EventKey::Signature> stored(std::forward<Handler>(handler));
    custom_events_.push_back([fn = std::move(stored)](huxerui::View view) -> huxerui::View {
      return std::move(view).template On<EventKey>(fn);
    });
    Invalidate();
  }

  /// @brief Removes all custom event handlers registered via AddEventHandler().
  void ClearEventHandlers();

  /// @brief Reports whether this view is currently mounted in a live HuxerUI composition tree.
  /// @return True between mount Lifecycle setup and unmount Lifecycle cleanup.
  bool IsMounted() const noexcept {
    return mounted_;
  }

  /// @brief Returns the mounted HuxerUI ViewHandle bound to this view, if currently mounted.
  ///
  /// Suitable for anchoring Popup/Menu overlays, DialogOptions::initial_focus, or SceneTransitionHandle::RunFromView().
  /// @return Bound ViewHandle while mounted, or std::nullopt before mount or after unmount.
  std::optional<huxerui::ViewHandle> ViewHandle() const noexcept {
    return view_handle_;
  }

  /// @brief Produces a declarative HuxerUI View backed by this object's isolated recomposition Scope.
  ///
  /// The returned View carries .Key(Id()) and can be embedded directly inside any declarative HuxerUI tree.
  /// @return Declarative View referencing this HxView weakly.
  /// @throws std::logic_error If this view was not created with HxMake().
  huxerui::View AsView();

  /// @brief Returns the number of times this view's Scope has composed (useful for diagnostics and tests).
  /// @return Monotonic composition counter for this HxView instance.
  std::uint64_t ComposeCount() const noexcept {
    return compose_count_;
  }

protected:
  HxView();

  /// @brief Builds the underlying declarative HuxerUI View for this subclass from its C++ members.
  ///
  /// Common modifiers, ViewHandle, and events are applied automatically by HxView after BuildView() returns.
  /// @return Declarative HuxerUI View representing this node's own content.
  virtual huxerui::View BuildView() = 0;

  /// @brief Called outside composition immediately after this view finishes mounting.
  virtual void OnDidMount() {}

  /// @brief Called outside composition immediately before this view detaches on unmount.
  virtual void OnWillUnmount() {}

  /// @brief Detaches a direct child when child->RemoveFromParent() is invoked.
  ///
  /// Multi-child and single-child owners override this method to remove the child from their storage.
  /// @param child Direct child view requesting detachment.
  /// @return True if child was owned and removed; false otherwise.
  virtual bool DetachOwnedChild(const HxRef<HxView>& child);

  /// @brief Validates and records parent linkage for a newly attached direct child.
  /// @param child Non-null child view to attach.
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child already has a parent or attaching would form a cycle.
  void AttachChildOwnership(const HxRef<HxView>& child);

  /// @brief Clears parent linkage for a direct child being removed.
  /// @param child Child view whose parent pointer should be cleared.
  void ClearChildOwnership(const HxRef<HxView>& child) noexcept;

  /// @brief Marks this view's isolated Scope dirty so only this view recomposes on the next frame.
  ///
  /// Safe to call before mount, during unmounted lifetime, or after Runtime teardown (becomes a no-op when unmounted).
  void Invalidate();

  /// @brief Notifies this view's parent, if any, to recompose (used for Collapsed visibility transitions).
  void InvalidateParent();

private:
  huxerui::View Compose(std::uint64_t mount_token, huxerui::ViewHandle handle);
  void HandleDidMount(std::uint64_t mount_token);
  void HandleWillUnmount(std::uint64_t mount_token);

  friend huxerui::View RenderHxViewScope(HxWeak<HxView> weak_self);

  std::uint64_t id_ = 0;
  HxView* parent_raw_ = nullptr;
  std::weak_ptr<bool> parent_token_;
  std::uint64_t active_mount_token_ = 0;
  bool mounted_ = false;
  huxerui::State<std::uint64_t> revision_;
  std::optional<huxerui::ViewHandle> view_handle_;
  bool pending_focus_ = false;
  bool pending_focus_visible_ = false;
  std::uint64_t compose_count_ = 0;

  HxVisibility visibility_ = HxVisibility::Visible;
  bool enabled_ = true;
  std::optional<bool> focusable_;
  std::optional<float> opacity_;
  std::optional<huxerui::EdgeInsets> padding_;
  std::optional<huxerui::Frame> frame_;
  std::optional<float> grow_;
  std::optional<float> layout_priority_;
  std::optional<huxerui::VisualFill> background_;
  std::optional<huxerui::Border> border_;
  std::optional<huxerui::CornerRadii> corner_radius_;
  std::optional<huxerui::Shadow> shadow_;
  bool clip_children_ = false;
  std::optional<huxerui::StringVariant> tooltip_;
  std::optional<huxerui::PointerCursorKind> pointer_cursor_;
  std::optional<huxerui::Semantics> semantics_;

  std::function<void()> on_click_;
  std::function<void(bool)> on_focus_changed_;
  std::function<bool(const huxerui::KeyEvent&)> on_key_down_;
  std::function<bool(const huxerui::KeyEvent&)> on_key_up_;
  std::function<bool(const huxerui::KeyEvent&)> on_key_intercept_;
  std::function<void(const huxerui::HoverEvent&)> on_hover_;
  std::function<void(const huxerui::PointerEvent&)> on_pointer_;
  std::function<void(huxerui::Point)> on_context_menu_requested_;

  std::vector<std::function<huxerui::View(huxerui::View)>> custom_modifiers_;
  std::vector<std::function<huxerui::View(huxerui::View)>> custom_events_;
};

} // namespace huxerui::mvc
