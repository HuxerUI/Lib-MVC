#pragma once

/// @file
/// @brief Multi-child container base class, imperative layout containers, split panes, scrolling, spacers, dividers, and declarative host view.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/layouts.h> and link HuxerUI::MVC. HxContainer enforces the strict
/// single-parent ownership invariant with keyed reconciliation, and all layout containers map directly to HuxerUI Core
/// native layouts (Column, Row, Stack, Flow, SplitLayout, ScrollView) without introducing an independent constraint
/// solver.

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include <huxerui/geometry.h>
#include <huxerui/layout.h>
#include <huxerui/modifier.h>
#include <huxerui/scroll.h>
#include <huxerui/view.h>

#include <huxerui/mvc/view.h>

namespace huxerui::mvc {

/// @brief Base class for imperative layout containers that own an ordered list of child views.
///
/// Enforces single-parent ownership: adding a child that already belongs to another view throws std::logic_error.
/// Call child->RemoveFromParent() or Adopt() when intentionally moving a child between containers.
/// @code{.cpp}
/// auto stack = HxMake<HxVStack>();
/// auto title = stack->Emplace<HxLabel>("Account");
/// auto save = stack->Emplace<HxButton>("Save");
/// @endcode
class HxContainer : public HxView {
public:
  HxContainer(const HxContainer&) = delete;
  HxContainer& operator=(const HxContainer&) = delete;
  HxContainer(HxContainer&&) = delete;
  HxContainer& operator=(HxContainer&&) = delete;
  ~HxContainer() override;

  /// @brief Appends a child view to the end of this container.
  /// @param child Non-null unattached child view.
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child already has a parent or would introduce a hierarchy cycle.
  void Add(HxRef<HxView> child);

  /// @brief Appends multiple child views in left-to-right order.
  /// @tparam First First child reference type convertible to HxRef<HxView>.
  /// @tparam Second Second child reference type convertible to HxRef<HxView>.
  /// @tparam Rest Remaining child reference types convertible to HxRef<HxView>.
  /// @param first First unattached child view to append.
  /// @param second Second unattached child view to append.
  /// @param rest Additional unattached child views to append in order.
  /// @throws std::invalid_argument If any child is null.
  /// @throws std::logic_error If any child already has a parent or would introduce a cycle.
  template <class First, class Second, class... Rest>
    requires(std::convertible_to<First, HxRef<HxView>> && std::convertible_to<Second, HxRef<HxView>> &&
             (std::convertible_to<Rest, HxRef<HxView>> && ...))
  void Add(First&& first, Second&& second, Rest&&... rest) {
    Add(HxRef<HxView>(std::forward<First>(first)));
    Add(HxRef<HxView>(std::forward<Second>(second)));
    (Add(HxRef<HxView>(std::forward<Rest>(rest))), ...);
  }

  /// @brief Constructs a new child view with HxMake<T>(...) and appends it to this container.
  /// @tparam T Concrete view class derived from HxView.
  /// @tparam Args Constructor argument types forwarded to T.
  /// @param args Arguments forwarded to T's constructor.
  /// @return Strong reference to the newly added child view.
  template <class T, class... Args>
    requires std::derived_from<T, HxView> && std::constructible_from<T, Args...>
  HxRef<T> Emplace(Args&&... args) {
    auto child = HxMake<T>(std::forward<Args>(args)...);
    Add(child);
    return child;
  }

  /// @brief Inserts a child view at the given zero-based index.
  /// @param index Insertion position in [0, ChildCount()].
  /// @param child Non-null unattached child view.
  /// @throws std::out_of_range If index > ChildCount().
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child already has a parent or would introduce a cycle.
  void Insert(std::size_t index, HxRef<HxView> child);

  /// @brief Detaches child from its previous parent, if any, and appends it to this container.
  /// @param child Non-null child view to move into this container.
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child is an ancestor of this container or already a direct child.
  void Adopt(HxRef<HxView> child);

  /// @brief Removes the specified direct child view if present.
  /// @param child Child view to detach.
  /// @return True if the child was found and removed; false otherwise.
  bool Remove(const HxRef<HxView>& child);

  /// @brief Removes the child view at the given zero-based index.
  /// @param index Position in [0, ChildCount()).
  /// @throws std::out_of_range If index >= ChildCount().
  void RemoveAt(std::size_t index);

  /// @brief Reorders a child from one zero-based position to another while preserving its mounted state.
  /// @param from Current zero-based child index.
  /// @param to Target zero-based child index.
  /// @throws std::out_of_range If from or to is outside [0, ChildCount()).
  void Move(std::size_t from, std::size_t to);

  /// @brief Removes and detaches all child views from this container.
  void Clear();

  /// @brief Returns the total number of owned direct child views (including Hidden and Collapsed children).
  /// @return Number of direct children.
  std::size_t ChildCount() const noexcept {
    return children_.size();
  }

  /// @brief Returns a read-only view of all owned direct children in declaration order.
  /// @return Borrowed reference to the internal child vector.
  const std::vector<HxRef<HxView>>& Children() const noexcept {
    return children_;
  }

  /// @brief Returns the child view at the specified index.
  /// @param index Zero-based index in [0, ChildCount()).
  /// @return Strong reference to the child at index.
  /// @throws std::out_of_range If index >= ChildCount().
  const HxRef<HxView>& ChildAt(std::size_t index) const;

protected:
  HxContainer() = default;

  /// @brief Converts all non-Collapsed direct children into keyed declarative Views in order.
  /// @return Vector of declarative child Views ready for Core layout containers.
  std::vector<huxerui::View> BuildChildViews() const;

  /// @brief Hook invoked after a child has been inserted into children_.
  /// @param index Zero-based position of the newly added child.
  /// @param child Newly attached child view.
  virtual void OnChildInserted(std::size_t index, const HxRef<HxView>& child);

  /// @brief Hook invoked after a child has been removed from children_.
  /// @param index Former zero-based position of the removed child.
  /// @param child Detached child view.
  virtual void OnChildRemoved(std::size_t index, const HxRef<HxView>& child);

  /// @brief Hook invoked after a child has been moved within children_.
  /// @param from Original index before Move().
  /// @param to Final index after Move().
  virtual void OnChildMoved(std::size_t from, std::size_t to);

  /// @brief Hook invoked after all children have been cleared.
  virtual void OnChildrenCleared();

  bool DetachOwnedChild(const HxRef<HxView>& child) override;

private:
  std::vector<HxRef<HxView>> children_;
};

/// @brief Vertical stack container backed by HuxerUI Core Column.
/// @code{.cpp}
/// auto column = HxMake<HxVStack>(8.0F);
/// column->SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);
/// column->Emplace<HxLabel>("Title");
/// column->Emplace<HxButton>("Action");
/// @endcode
class HxVStack : public HxContainer {
public:
  /// @brief Creates a vertical stack with an optional inter-child spacing gap.
  /// @param spacing Gap between adjacent visible children in logical pixels.
  explicit HxVStack(float spacing = 0.0F);

  /// @brief Sets the vertical gap between adjacent visible children.
  /// @param spacing Gap in logical pixels.
  void SetSpacing(float spacing);

  /// @brief Returns the configured vertical gap between children.
  /// @return Spacing in logical pixels.
  float Spacing() const noexcept {
    return spacing_;
  }

  /// @brief Sets vertical main-axis distribution of children.
  /// @param alignment Main-axis alignment mode.
  void SetMainAlignment(huxerui::MainAxisAlignment alignment);

  /// @brief Returns the configured main-axis alignment.
  /// @return Current MainAxisAlignment value.
  huxerui::MainAxisAlignment MainAlignment() const noexcept {
    return main_alignment_;
  }

  /// @brief Sets horizontal cross-axis alignment of children.
  /// @param alignment Cross-axis alignment mode.
  void SetCrossAlignment(huxerui::CrossAxisAlignment alignment);

  /// @brief Returns the configured cross-axis alignment.
  /// @return Current CrossAxisAlignment value.
  huxerui::CrossAxisAlignment CrossAlignment() const noexcept {
    return cross_alignment_;
  }

protected:
  huxerui::View BuildView() override;

private:
  float spacing_ = 0.0F;
  huxerui::MainAxisAlignment main_alignment_ = huxerui::MainAxisAlignment::Start;
  huxerui::CrossAxisAlignment cross_alignment_ = huxerui::CrossAxisAlignment::Start;
};

/// @brief Horizontal stack container backed by HuxerUI Core Row.
class HxHStack : public HxContainer {
public:
  /// @brief Creates a horizontal stack with an optional inter-child spacing gap.
  /// @param spacing Gap between adjacent visible children in logical pixels.
  explicit HxHStack(float spacing = 0.0F);

  /// @brief Sets the horizontal gap between adjacent visible children.
  /// @param spacing Gap in logical pixels.
  void SetSpacing(float spacing);

  /// @brief Returns the configured horizontal gap between children.
  /// @return Spacing in logical pixels.
  float Spacing() const noexcept {
    return spacing_;
  }

  /// @brief Sets horizontal main-axis distribution of children.
  /// @param alignment Main-axis alignment mode.
  void SetMainAlignment(huxerui::MainAxisAlignment alignment);

  /// @brief Returns the configured main-axis alignment.
  /// @return Current MainAxisAlignment value.
  huxerui::MainAxisAlignment MainAlignment() const noexcept {
    return main_alignment_;
  }

  /// @brief Sets vertical cross-axis alignment of children.
  /// @param alignment Cross-axis alignment mode.
  void SetCrossAlignment(huxerui::CrossAxisAlignment alignment);

  /// @brief Returns the configured cross-axis alignment.
  /// @return Current CrossAxisAlignment value.
  huxerui::CrossAxisAlignment CrossAlignment() const noexcept {
    return cross_alignment_;
  }

protected:
  huxerui::View BuildView() override;

private:
  float spacing_ = 0.0F;
  huxerui::MainAxisAlignment main_alignment_ = huxerui::MainAxisAlignment::Start;
  huxerui::CrossAxisAlignment cross_alignment_ = huxerui::CrossAxisAlignment::Start;
};

/// @brief Overlay stack container backed by HuxerUI Core Stack.
///
/// Places visible children on top of each other in declaration order within shared bounds.
class HxZStack : public HxContainer {
public:
  /// @brief Creates an overlay stack with the specified child alignment.
  /// @param horizontal Horizontal placement of children within the stack bounds.
  /// @param vertical Vertical placement of children within the stack bounds.
  HxZStack(huxerui::HorizontalAlignment horizontal = huxerui::HorizontalAlignment::Start,
           huxerui::VerticalAlignment vertical = huxerui::VerticalAlignment::Start);

  /// @brief Sets horizontal and vertical placement for children inside this stack.
  /// @param horizontal Horizontal alignment mode.
  /// @param vertical Vertical alignment mode.
  void SetAlignment(huxerui::HorizontalAlignment horizontal, huxerui::VerticalAlignment vertical);

  /// @brief Returns the configured horizontal child alignment.
  /// @return Current HorizontalAlignment value.
  huxerui::HorizontalAlignment HorizontalAlignment() const noexcept {
    return horizontal_alignment_;
  }

  /// @brief Returns the configured vertical child alignment.
  /// @return Current VerticalAlignment value.
  huxerui::VerticalAlignment VerticalAlignment() const noexcept {
    return vertical_alignment_;
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::HorizontalAlignment horizontal_alignment_ = huxerui::HorizontalAlignment::Start;
  huxerui::VerticalAlignment vertical_alignment_ = huxerui::VerticalAlignment::Start;
};

/// @brief Wrapping flow container backed by HuxerUI Core Flow.
class HxFlowView : public HxContainer {
public:
  /// @brief Creates a wrapping flow container with an optional item and line spacing gap.
  /// @param spacing Gap between items and wrapped lines in logical pixels.
  explicit HxFlowView(float spacing = 0.0F);

  /// @brief Sets the spacing between items and lines.
  /// @param spacing Gap in logical pixels.
  void SetSpacing(float spacing);

  /// @brief Returns the configured flow spacing.
  /// @return Spacing in logical pixels.
  float Spacing() const noexcept {
    return spacing_;
  }

  /// @brief Sets main-axis distribution within each wrapped line.
  /// @param alignment Main-axis alignment mode.
  void SetMainAlignment(huxerui::MainAxisAlignment alignment);

  /// @brief Returns the configured main-axis alignment.
  /// @return Current MainAxisAlignment value.
  huxerui::MainAxisAlignment MainAlignment() const noexcept {
    return main_alignment_;
  }

  /// @brief Sets cross-axis alignment of items within each wrapped line.
  /// @param alignment Cross-axis alignment mode.
  void SetCrossAlignment(huxerui::CrossAxisAlignment alignment);

  /// @brief Returns the configured cross-axis alignment.
  /// @return Current CrossAxisAlignment value.
  huxerui::CrossAxisAlignment CrossAlignment() const noexcept {
    return cross_alignment_;
  }

protected:
  huxerui::View BuildView() override;

private:
  float spacing_ = 0.0F;
  huxerui::MainAxisAlignment main_alignment_ = huxerui::MainAxisAlignment::Start;
  huxerui::CrossAxisAlignment cross_alignment_ = huxerui::CrossAxisAlignment::Start;
};

/// @brief Sizing configuration for one pane owned by HxSplitView.
struct HxSplitPaneConfig {
  /// Preferred and min/max size bounds applied directly to the split pane declaration.
  huxerui::Frame frame{};
  /// Proportional growth weight when distributing remaining space (zero selects preferred/natural sizing).
  huxerui::Grow grow{1.0F};

  bool operator==(const HxSplitPaneConfig&) const = default;
};

/// @brief Resizable multi-pane container backed by HuxerUI Core SplitLayout.
///
/// Internally manages each pane's Frame and Grow configuration and applies them directly to the SplitLayout child
/// declarations so interactive separator dragging updates pane sizes smoothly and writes back both Frame and Grow.
class HxSplitView : public HxContainer {
public:
  /// @brief Creates a split view along the requested resize axis.
  /// @param orientation Horizontal (side-by-side) or Vertical (top-to-bottom) pane arrangement.
  explicit HxSplitView(huxerui::Axis orientation = huxerui::Axis::Horizontal);

  /// @brief Sets the pane arrangement and separator resize axis.
  /// @param orientation Split axis.
  void SetOrientation(huxerui::Axis orientation);

  /// @brief Returns the configured split axis.
  /// @return Current Axis value.
  huxerui::Axis Orientation() const noexcept {
    return orientation_;
  }

  /// @brief Appends a child view together with its initial split pane sizing configuration.
  /// @param child Non-null unattached view to add as a pane.
  /// @param config Initial Frame and Grow sizing for this pane.
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child already has a parent or would introduce a hierarchy cycle.
  void AddPane(HxRef<HxView> child, HxSplitPaneConfig config = {});

  /// @brief Updates the sizing configuration of the pane at index.
  /// @param index Zero-based child index in [0, ChildCount()).
  /// @param config Updated Frame and Grow values.
  /// @throws std::out_of_range If index >= ChildCount().
  void SetPaneConfig(std::size_t index, HxSplitPaneConfig config);

  /// @brief Returns the current sizing configuration of the pane at index.
  /// @param index Zero-based child index in [0, ChildCount()).
  /// @return Reference to the pane's current Frame and Grow configuration.
  /// @throws std::out_of_range If index >= ChildCount().
  const HxSplitPaneConfig& PaneConfig(std::size_t index) const;

  /// @brief Binds an observer invoked after user separator dragging updates pane configurations.
  /// @param handler Callback notified after internal pane sizes have been updated, or empty to clear.
  void SetOnSplitChanged(std::function<void()> handler);

  /// @brief Binds a weak-receiver observer invoked after user separator dragging updates pane sizes.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnSplitChanged(Receiver&& receiver, Callable&& callable) {
    SetOnSplitChanged(
        std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;
  void OnChildInserted(std::size_t index, const HxRef<HxView>& child) override;
  void OnChildRemoved(std::size_t index, const HxRef<HxView>& child) override;
  void OnChildMoved(std::size_t from, std::size_t to) override;
  void OnChildrenCleared() override;

private:
  huxerui::Axis orientation_ = huxerui::Axis::Horizontal;
  std::vector<HxSplitPaneConfig> pane_configs_;
  std::function<void()> on_split_changed_;
};

/// @brief Scrollable single-child viewport backed by HuxerUI Core ScrollView and ScrollController.
///
/// Owns its ScrollController lazily inside composition so ScrollTo() and ScrollBy() are safe before mount and flush
/// automatically in Lifecycle setup once mounted.
class HxScrollView : public HxView {
public:
  /// @brief Creates a scroll view along the requested axis with optional initial content.
  /// @param axis Single-axis scrolling direction (defaults to Vertical).
  /// @param content Optional unattached content view.
  /// @throws std::logic_error If content already has a parent or would introduce a hierarchy cycle.
  explicit HxScrollView(huxerui::Axis axis = huxerui::Axis::Vertical, HxRef<HxView> content = {});

  ~HxScrollView() override;

  /// @brief Replaces the scrollable content view, detaching any previous content.
  /// @param content New unattached content view, or null to clear content.
  /// @throws std::logic_error If content already has a parent or would introduce a hierarchy cycle.
  void SetContent(HxRef<HxView> content);

  /// @brief Constructs a content view via HxMake<T>(...) and assigns it as this scroll view's content.
  /// @tparam T Concrete view type derived from HxView.
  /// @tparam Args Constructor argument types forwarded to T.
  /// @param args Arguments forwarded to T's constructor.
  /// @return Strong reference to the newly assigned content view.
  template <class T, class... Args>
    requires std::derived_from<T, HxView> && std::constructible_from<T, Args...>
  HxRef<T> EmplaceContent(Args&&... args) {
    auto view = HxMake<T>(std::forward<Args>(args)...);
    SetContent(view);
    return view;
  }

  /// @brief Returns the current scrollable content view, or null if unset.
  /// @return Strong reference to the content view.
  const HxRef<HxView>& Content() const noexcept {
    return content_;
  }

  /// @brief Selects single-axis scrolling along axis and disables two-axis mode.
  /// @param axis Scrolling axis.
  void SetAxis(huxerui::Axis axis);

  /// @brief Returns the configured primary scrolling axis.
  /// @return Current Axis value.
  huxerui::Axis Axis() const noexcept {
    return axis_;
  }

  /// @brief Enables or disables simultaneous horizontal and vertical scrolling.
  /// @param both_axes True to scroll along both axes; false to use single-axis mode.
  void SetScrollBothAxes(bool both_axes);

  /// @brief Reports whether two-axis scrolling is enabled.
  /// @return True when both axes scroll independently.
  bool ScrollsBothAxes() const noexcept {
    return both_axes_;
  }

  /// @brief Controls whether content minimum extent expands to fill the bounded viewport.
  /// @param fill_viewport True to enable Core ScrollView::FillViewport(); false otherwise.
  void SetFillViewport(bool fill_viewport);

  /// @brief Reports whether viewport filling is enabled.
  /// @return True when viewport filling is active.
  bool FillsViewport() const noexcept {
    return fill_viewport_;
  }

  /// @brief Controls whether a themed interactive ScrollBar modifier is attached.
  /// @param show True to display a scrollbar; false to omit it.
  void SetShowsScrollBar(bool show);

  /// @brief Reports whether a scrollbar is attached.
  /// @return True when scrollbar display is enabled.
  bool ShowsScrollBar() const noexcept {
    return shows_scroll_bar_;
  }

  /// @brief Overrides the scrollbar appearance, or clears the override to follow the active Theme.
  /// @param style Explicit ScrollBarStyle, or std::nullopt for Theme default.
  void SetScrollBarStyle(std::optional<huxerui::ScrollBarStyle> style);

  /// @brief Returns the configured scrollbar style override, if any.
  /// @return Optional ScrollBarStyle.
  const std::optional<huxerui::ScrollBarStyle>& ScrollBarStyle() const noexcept {
    return scroll_bar_style_;
  }

  /// @brief Overrides momentum and overscroll physics for this scroll view.
  /// @param physics Explicit ScrollPhysics, or std::nullopt for platform defaults.
  void SetScrollPhysics(std::optional<huxerui::ScrollPhysics> physics);

  /// @brief Returns the configured scroll physics override, if any.
  /// @return Optional ScrollPhysics.
  const std::optional<huxerui::ScrollPhysics>& ScrollPhysics() const noexcept {
    return scroll_physics_;
  }

  /// @brief Requests an absolute scroll offset along the primary axis (queued if called before mount).
  /// @param offset Target content offset in logical pixels.
  /// @return True if applied immediately to a connected controller; false if queued for mount or rejected.
  bool ScrollTo(float offset);

  /// @brief Requests an absolute scroll offset along the specified axis (for two-axis or single-axis scrolling).
  /// @param axis Target scrolling axis.
  /// @param offset Target content offset in logical pixels.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollTo(huxerui::Axis axis, float offset);

  /// @brief Requests a relative scroll offset delta along the primary axis (queued if called before mount).
  /// @param delta Signed offset change in logical pixels.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollBy(float delta);

  /// @brief Requests a relative scroll offset delta along the specified axis.
  /// @param axis Target scrolling axis.
  /// @param delta Signed offset change in logical pixels.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollBy(huxerui::Axis axis, float delta);

  /// @brief Returns the latest known scroll geometry metrics for the primary axis.
  /// @return Current ScrollMetrics snapshot.
  huxerui::ScrollMetrics Metrics() const;

  /// @brief Returns the latest known scroll geometry metrics for the specified axis.
  /// @param axis Target scrolling axis.
  /// @return Current ScrollMetrics snapshot.
  huxerui::ScrollMetrics Metrics(huxerui::Axis axis) const;

  /// @brief Returns the current clamped scroll offset along the primary axis.
  /// @return Offset in logical pixels.
  float Offset() const;

  /// @brief Returns the current clamped scroll offset along the specified axis.
  /// @param axis Target scrolling axis.
  /// @return Offset in logical pixels.
  float Offset(huxerui::Axis axis) const;

protected:
  huxerui::View BuildView() override;
  void OnDidMount() override;
  void OnWillUnmount() override;
  bool DetachOwnedChild(const HxRef<HxView>& child) override;

private:
  huxerui::ScrollController* ControllerFor(huxerui::Axis axis) noexcept;
  const huxerui::ScrollController* ControllerFor(huxerui::Axis axis) const noexcept;

  HxRef<HxView> content_;
  huxerui::Axis axis_ = huxerui::Axis::Vertical;
  bool both_axes_ = false;
  bool fill_viewport_ = false;
  bool shows_scroll_bar_ = true;
  std::optional<huxerui::ScrollBarStyle> scroll_bar_style_;
  std::optional<huxerui::ScrollPhysics> scroll_physics_;

  std::optional<huxerui::ScrollController> primary_controller_;
  std::optional<huxerui::ScrollController> secondary_horizontal_controller_;
  std::optional<float> pending_primary_offset_;
  std::optional<float> pending_horizontal_offset_;
  float last_primary_offset_ = 0.0F;
  float last_horizontal_offset_ = 0.0F;
};

/// @brief Flexible empty space consuming remaining main-axis space inside HxVStack and HxHStack.
class HxSpacer : public HxView {
public:
  HxSpacer() = default;

protected:
  huxerui::View BuildView() override;
};

/// @brief Themed horizontal or vertical divider line backed by HuxerUI Core Divider.
class HxDivider : public HxView {
public:
  /// @brief Creates a divider oriented along the specified axis.
  /// @param axis Horizontal (default) or Vertical (requires bounded height).
  explicit HxDivider(huxerui::Axis axis = huxerui::Axis::Horizontal);

  /// @brief Changes the divider orientation axis.
  /// @param axis Horizontal or Vertical axis.
  void SetAxis(huxerui::Axis axis);

  /// @brief Returns the divider orientation axis.
  /// @return Current Axis value.
  huxerui::Axis Axis() const noexcept {
    return axis_;
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::Axis axis_ = huxerui::Axis::Horizontal;
};

/// @brief Imperative host view embedding an arbitrary declarative HuxerUI View or ViewFactory.
///
/// Enables seamless bidirectional interoperability: declarative components (including custom composables or third-party
/// Lib-* views) can be mounted inside an imperative HxContainer tree and refreshed on demand.
/// @code{.cpp}
/// auto host = HxMake<HxHostView>([] { return huxerui::Text("Declarative island"); });
/// stack->Add(host);
/// @endcode
class HxHostView : public HxView {
public:
  HxHostView() = default;

  /// @brief Creates a host wrapping a fixed declarative HuxerUI View value.
  /// @param view Declarative View declaration to display.
  explicit HxHostView(huxerui::View view);

  /// @brief Creates a host invoking a declarative ViewFactory on each composition of this node.
  /// @param factory Callable returning a declarative huxerui::View.
  explicit HxHostView(std::function<huxerui::View()> factory);

  /// @brief Replaces the hosted content with a declarative View value.
  /// @param view New declarative View declaration.
  void SetView(huxerui::View view);

  /// @brief Replaces the hosted content with a declarative ViewFactory evaluated inside this host's Scope.
  /// @param factory Callable returning a declarative View, or empty to render nothing.
  void SetViewFactory(std::function<huxerui::View()> factory);

  /// @brief Triggers recomposition of this host's isolated Scope so its ViewFactory re-evaluates.
  void Refresh();

protected:
  huxerui::View BuildView() override;

private:
  huxerui::View static_view_;
  std::function<huxerui::View()> factory_;
};

} // namespace huxerui::mvc
