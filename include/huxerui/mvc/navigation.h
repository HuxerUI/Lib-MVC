#pragma once

/// @file
/// @brief Stack and multi-destination navigation controllers backed by Core NavigationStack, TopAppBar, and IndexedPages.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/navigation.h> and link HuxerUI::MVC. HxNavigationController manages a LIFO
/// page stack with automatic TopAppBar updates and predictive Back synchronization, while HxTabBarController hosts
/// peer destinations with retained tab state and responsive navigation chrome.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <huxerui/navigation.h>
#include <huxerui/resource.h>
#include <huxerui/state.h>
#include <huxerui/view.h>

#include <huxerui/mvc/view_controller.h>

namespace huxerui::mvc {

/// @brief Container controller managing a LIFO navigation stack of HxViewControllers.
///
/// Backed by Core's routed NavigationStack so platform Back keys and predictive swipe-back gestures automatically
/// pop the C++ controller stack and fire lifecycle transitions in order. Each pushed controller can customize its
/// TopAppBar through HxViewController::SetTitle() and HxViewController::SetNavigationItem().
/// @code{.cpp}
/// auto nav = HxMake<HxNavigationController>(HxMake<HomeController>());
/// nav->Push(HxMake<DetailController>());
/// @endcode
class HxNavigationController : public HxViewController {
public:
  /// @brief Creates a navigation controller with an optional initial root controller.
  /// @param root Optional unattached root view controller placed at depth 0.
  /// @throws std::logic_error If root already belongs to a parent controller.
  explicit HxNavigationController(HxRef<HxViewController> root = {});

  ~HxNavigationController() override;

  /// @brief Pushes a view controller onto the top of the navigation stack.
  ///
  /// If the stack is currently empty, controller becomes the root view controller.
  /// @param controller Non-null unattached view controller to push.
  /// @throws std::invalid_argument If controller is null.
  /// @throws std::logic_error If controller already belongs to a parent controller.
  void Push(HxRef<HxViewController> controller);

  /// @brief Pops the top view controller if the stack depth is greater than one.
  /// @return True if a controller was popped; false if the stack has one or zero controllers.
  bool Pop();

  /// @brief Pops all controllers above the root controller in a single transition.
  /// @return True if at least one controller was popped; false if already at the root or empty.
  bool PopToRoot();

  /// @brief Pops controllers above target until target becomes the top controller.
  /// @param target Controller currently present in this navigation stack.
  /// @return True if target was found and at least one controller above it was popped; false otherwise.
  bool PopTo(const HxRef<HxViewController>& target);

  /// @brief Replaces the current top view controller (including replacing the root when depth is one).
  /// @param controller Non-null unattached replacement view controller.
  /// @throws std::invalid_argument If controller is null.
  /// @throws std::logic_error If controller already belongs to a parent controller.
  void ReplaceTop(HxRef<HxViewController> controller);

  /// @brief Atomically replaces the complete navigation stack while preserving any matching leading prefix.
  /// @param controllers Ordered bottom-to-top controllers (may be empty to clear the stack).
  /// @throws std::invalid_argument If any element in controllers is null or duplicated.
  /// @throws std::logic_error If any newly attached controller already belongs to another parent controller.
  void SetViewControllers(std::vector<HxRef<HxViewController>> controllers);

  /// @brief Returns the root (bottom) controller in the stack, or null if empty.
  /// @return Strong reference to the root controller, or null.
  HxRef<HxViewController> RootViewController() const noexcept;

  /// @brief Returns the active top controller in the stack, or null if empty.
  /// @return Strong reference to the top controller, or null.
  HxRef<HxViewController> TopViewController() const noexcept;

  /// @brief Returns a snapshot of all controllers in bottom-to-top stack order.
  /// @return Vector of stacked controllers.
  std::vector<HxRef<HxViewController>> ViewControllers() const;

  /// @brief Returns the number of controllers currently in the stack.
  /// @return Logical stack depth.
  std::size_t Depth() const noexcept {
    return stack_.size();
  }

  /// @brief Reports whether Pop() can remove a controller above the root.
  /// @return True when Depth() > 1.
  bool CanPop() const noexcept {
    return stack_.size() > 1;
  }

  /// @brief Shows or hides the built-in TopAppBar globally across all pages in this stack.
  /// @param hidden True to suppress the automatic TopAppBar; false to show it unless hidden per page.
  void SetNavigationBarHidden(bool hidden);

  /// @brief Reports whether the global navigation bar is hidden.
  /// @return True when hidden globally.
  bool IsNavigationBarHidden() const noexcept {
    return navigation_bar_hidden_;
  }

  /// @brief Sets the label used for the automatic Back button rendered in the TopAppBar.
  /// @param label Literal or localized Back button label (defaults to "Back").
  void SetBackButtonLabel(huxerui::StringVariant label);

  /// @brief Returns the configured automatic Back button label.
  /// @return Current Back button StringVariant.
  const huxerui::StringVariant& BackButtonLabel() const noexcept {
    return back_button_label_;
  }

  /// @brief Sets title placement within the built-in TopAppBar.
  /// @param alignment Start or Center title alignment.
  void SetTitleAlignment(huxerui::TopAppBarTitleAlignment alignment);

  /// @brief Returns the configured TopAppBar title alignment.
  /// @return Current TopAppBarTitleAlignment value.
  huxerui::TopAppBarTitleAlignment TitleAlignment() const noexcept {
    return title_alignment_;
  }

  /// @brief Overrides Core NavigationStyle (default push/pop/replace transition motion) for this stack.
  /// @param style Explicit NavigationStyle, or std::nullopt to inherit from the active Environment.
  void SetNavigationStyle(std::optional<huxerui::NavigationStyle> style);

  /// @brief Returns the configured NavigationStyle override, if any.
  /// @return Optional NavigationStyle value.
  const std::optional<huxerui::NavigationStyle>& NavigationStyle() const noexcept {
    return navigation_style_;
  }

  /// @brief Binds an observer invoked after any programmatic or gesture-driven stack change.
  /// @param handler Callback invoked after stack changes, or empty to clear.
  void SetOnStackChanged(std::function<void()> handler);

  /// @brief Binds a weak-receiver observer invoked after any programmatic or gesture-driven stack change.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnStackChanged(Receiver&& receiver, Callable&& callable) {
    SetOnStackChanged(
        std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  void LoadView() override;
  void OnVisibilityChanged(bool visible) override;

private:
  class StackHostView;

  struct StackEntry {
    std::uint64_t route_token = 0;
    HxRef<HxViewController> controller;
  };

  huxerui::View BuildStackView();
  huxerui::View BuildPageView(std::uint64_t route_token, const HxRef<HxViewController>& controller, bool is_root);
  huxerui::NavigationPath<std::uint64_t> BuildCurrentPath() const;
  void PushPathToState();
  void SyncStackFromPath();
  void RefreshChildVisibility();
  void InvalidateStackHost();

  std::vector<StackEntry> stack_;
  std::unordered_map<std::uint64_t, HxRef<HxViewController>> route_lookup_;
  std::uint64_t next_route_token_ = 1;
  std::uint64_t root_generation_ = 1;

  bool navigation_bar_hidden_ = false;
  huxerui::StringVariant back_button_label_{"Back"};
  huxerui::TopAppBarTitleAlignment title_alignment_ = huxerui::TopAppBarTitleAlignment::Start;
  std::optional<huxerui::NavigationStyle> navigation_style_;
  std::function<void()> on_stack_changed_;

  huxerui::State<huxerui::NavigationPath<std::uint64_t>> path_state_;
  HxRef<StackHostView> stack_host_view_;
};

/// @brief Selects the navigation chrome placement used by HxTabBarController.
enum class HxTabBarPlacement {
  /// Horizontal tab strip above page content backed by Core Tabs (icons are optional).
  Top,
  /// Bottom navigation bar backed by Core NavigationBar (every tab item must supply an icon).
  Bottom,
  /// Compact vertical navigation rail backed by Core NavigationPane (every tab item must supply an icon).
  Side,
  /// Expanded vertical navigation drawer/pane backed by Core NavigationPane (icons are optional).
  SideExpanded,
  /// Automatically switches between Bottom NavigationBar (Compact), compact Side NavigationPane (Medium), and
  /// SideExpanded NavigationPane (Expanded) via viewport class (every tab item must supply an icon).
  Adaptive,
};

/// @brief Describes one peer destination hosted by HxTabBarController.
struct HxTabItem {
  /// Non-blank label displayed on the tab control.
  huxerui::StringVariant title;
  /// Optional icon displayed on the tab; required for Bottom, Side, and Adaptive placements.
  std::optional<huxerui::ImageVariant> icon;
  /// Optional alternate icon displayed while this tab is selected (used by NavigationBar / NavigationPane).
  std::optional<huxerui::ImageVariant> selected_icon;
  /// Controls whether the user can select this destination.
  bool enabled = true;
  /// Non-null child view controller presented when this destination is active.
  HxRef<HxViewController> controller;
};

/// @brief Container controller hosting peer HxViewControllers with retained tab state and visibility propagation.
///
/// Inactive tab controllers remain mounted inside Core IndexedPages so scroll positions, text editing sessions, and
/// nested HxNavigationController stacks are preserved across tab switches, while ViewDidDisappear() cancels their
/// visible-only tasks automatically.
/// @code{.cpp}
/// auto tabs = HxMake<HxTabBarController>();
/// tabs->SetTabs({
///     {.title = "Home", .controller = HxMake<HomeController>()},
///     {.title = "Settings", .controller = HxMake<SettingsController>()},
/// });
/// @endcode
class HxTabBarController : public HxViewController {
public:
  /// @brief Creates an empty tab bar controller with the requested bar placement.
  /// @param placement Tab bar placement mode (defaults to Top so label-only tabs work out of the box).
  explicit HxTabBarController(HxTabBarPlacement placement = HxTabBarPlacement::Top);

  ~HxTabBarController() override;

  /// @brief Replaces all hosted tabs and selects the specified initial index.
  /// @param tabs Ordered tab items; each item's controller must be non-null and unique.
  /// @param selected_index Initial zero-based selected index (clamped when non-empty).
  /// @throws std::invalid_argument If any tab controller is null, duplicated, or missing a required icon for the
  /// active placement.
  /// @throws std::logic_error If any newly attached controller already belongs to another parent controller.
  void SetTabs(std::vector<HxTabItem> tabs, std::size_t selected_index = 0);

  /// @brief Appends one tab destination to the end of this tab bar controller.
  /// @param tab Tab item with a non-null unattached controller.
  /// @throws std::invalid_argument If tab.controller is null or lacks a required icon for the active placement.
  /// @throws std::logic_error If tab.controller already belongs to another parent controller.
  void AddTab(HxTabItem tab);

  /// @brief Returns all configured tab items in declaration order.
  /// @return Borrowed reference to the internal tab vector.
  const std::vector<HxTabItem>& Tabs() const noexcept {
    return tabs_;
  }

  /// @brief Returns the number of configured tabs.
  /// @return Tab count.
  std::size_t TabCount() const noexcept {
    return tabs_.size();
  }

  /// @brief Updates the selected tab index programmatically without firing OnSelectedIndexChanged.
  /// @param index Zero-based tab index in [0, TabCount()).
  /// @throws std::out_of_range If index >= TabCount().
  void SetSelectedIndex(std::size_t index);

  /// @brief Returns the currently selected zero-based tab index.
  /// @return Selected index (0 when empty).
  std::size_t SelectedIndex() const noexcept {
    return selected_index_;
  }

  /// @brief Returns the currently active tab's view controller, or null if no tabs exist.
  /// @return Strong reference to the selected controller, or null.
  HxRef<HxViewController> SelectedViewController() const noexcept;

  /// @brief Changes the tab bar placement mode.
  /// @param placement Target placement mode.
  /// @throws std::invalid_argument If existing tabs lack icons required by the new placement.
  void SetPlacement(HxTabBarPlacement placement);

  /// @brief Returns the configured tab bar placement mode.
  /// @return Current HxTabBarPlacement value.
  HxTabBarPlacement Placement() const noexcept {
    return placement_;
  }

  /// @brief Enables or disables user selection of a specific tab.
  /// @param index Zero-based tab index in [0, TabCount()).
  /// @param enabled True to enable selection; false to disable it.
  /// @throws std::out_of_range If index >= TabCount().
  void SetTabEnabled(std::size_t index, bool enabled);

  /// @brief Binds a callback invoked when user interaction selects a different tab.
  /// @param handler Callback receiving the newly selected index, or empty to clear.
  void SetOnSelectedIndexChanged(std::function<void(std::size_t)> handler);

  /// @brief Binds a weak-receiver callback invoked when user interaction selects a different tab.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, std::size_t).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnSelectedIndexChanged(Receiver&& receiver, Callable&& callable) {
    SetOnSelectedIndexChanged(std::function<void(std::size_t)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

protected:
  void LoadView() override;
  void OnVisibilityChanged(bool visible) override;

private:
  class TabHostView;

  static bool PlacementRequiresIcon(HxTabBarPlacement placement) noexcept;
  void ValidateTabForPlacement(const HxTabItem& tab, HxTabBarPlacement placement) const;
  void HandleUserSelectedIndex(std::size_t index);
  void RefreshChildVisibility();
  void InvalidateTabHost();
  huxerui::View BuildTabsView(HxTabBarPlacement resolved);

  HxTabBarPlacement placement_ = HxTabBarPlacement::Top;
  std::vector<HxTabItem> tabs_;
  std::size_t selected_index_ = 0;
  std::function<void(std::size_t)> on_selected_index_changed_;
  HxRef<TabHostView> tab_host_view_;

  friend huxerui::View RenderHxAdaptiveTabBar(HxWeak<HxTabBarController> weak_self);
};

} // namespace huxerui::mvc
