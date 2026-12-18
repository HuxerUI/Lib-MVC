#pragma once

/// @file
/// @brief Imperative controller base class managing view lifecycle, child containment, dual task scopes, and overlays.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/view_controller.h> and link HuxerUI::MVC. HxViewController models a
/// UIKit-inspired screen or component controller on top of HuxerUI Core Scope, Lifecycle, and TaskScope, separating
/// mounted lifetime (LoadView / ViewDidLoad / ViewDidUnload) from foreground visibility (ViewDidAppear /
/// ViewDidDisappear).

#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <huxerui/navigation.h>
#include <huxerui/presentation.h>
#include <huxerui/resource.h>
#include <huxerui/state.h>
#include <huxerui/task.h>
#include <huxerui/view.h>

#include <huxerui/mvc/object.h>
#include <huxerui/mvc/overlay.h>
#include <huxerui/mvc/task_bag.h>
#include <huxerui/mvc/view.h>

namespace huxerui::mvc {

class HxNavigationController;
class HxTabBarController;

/// @brief Navigation-bar metadata owned by an HxViewController and consumed by an enclosing HxNavigationController.
struct HxNavigationItem {
  /// Title displayed in the navigation bar's TopAppBar.
  huxerui::StringVariant title;
  /// Optional custom leading view replacing the automatic Back button when non-null.
  HxRef<HxView> leading_view;
  /// Ordered trailing action views rendered on the trailing side of the TopAppBar.
  std::vector<HxRef<HxView>> trailing_views;
  /// When true, omits the automatic Back button even when this controller is above the root.
  bool hides_back_button = false;
  /// When true, hides the enclosing HxNavigationController's TopAppBar while this page is active.
  bool navigation_bar_hidden = false;
};

/// @brief Imperative controller managing an HxView subtree, lifecycle callbacks, structured tasks, and overlays.
///
/// Subclass HxViewController and override LoadView() / ViewDidLoad() to assemble views and bind events, and override
/// ViewDidAppear() / ViewDidDisappear() / ViewDidUnload() to coordinate foreground work. Use Launch() for work that
/// should survive background tabs/pushed pages until unmount, and LaunchWhileVisible() for work that should cancel
/// automatically on ViewDidDisappear().
/// @code{.cpp}
/// class ProfileController : public HxViewController {
/// protected:
///   void ViewDidLoad() override {
///     SetTitle("Profile");
///     auto root = HxMake<HxVStack>(12.0F);
///     status_ = root->Emplace<HxLabel>("Idle");
///     auto btn = root->Emplace<HxButton>("Refresh");
///     btn->SetOnClick(this, &ProfileController::Refresh);
///     SetView(root);
///   }
/// private:
///   void Refresh() { status_->SetText("Updated"); }
///   HxRef<HxLabel> status_;
/// };
/// @endcode
class HxViewController : public HxObject {
public:
  HxViewController();
  HxViewController(const HxViewController&) = delete;
  HxViewController& operator=(const HxViewController&) = delete;
  HxViewController(HxViewController&&) = delete;
  HxViewController& operator=(HxViewController&&) = delete;
  ~HxViewController() override;

  /// @brief Returns the globally unique identifier assigned to this controller instance.
  /// @return Non-zero controller identifier.
  std::uint64_t Id() const noexcept {
    return id_;
  }

  /// @brief Assigns this controller's root HxView.
  ///
  /// May be called either inside LoadView() / ViewDidLoad() or directly on a standalone HxViewController instance
  /// before mounting.
  /// @param view Non-null root HxView owned by this controller.
  /// @throws std::invalid_argument If view is null.
  void SetView(HxRef<HxView> view);

  /// @brief Returns this controller's root HxView, lazily invoking LoadView() and ViewDidLoad() on first access.
  /// @return Non-null root HxView owned by this controller.
  HxRef<HxView> View();

  /// @brief Returns the loaded root HxView without triggering LoadView(), or null if not yet loaded.
  /// @return Loaded root HxView or null.
  HxRef<HxView> ViewIfLoaded() const noexcept {
    return view_;
  }

  /// @brief Reports whether LoadView() and ViewDidLoad() have completed.
  /// @return True once the controller's root view is loaded.
  bool IsViewLoaded() const noexcept {
    return view_loaded_;
  }

  /// @brief Reports whether this controller is currently mounted in a live HuxerUI tree.
  /// @return True between mount Lifecycle setup and unmount Lifecycle cleanup.
  bool IsMounted() const noexcept {
    return mounted_;
  }

  /// @brief Reports whether this controller is currently both mounted and visible in its parent container.
  /// @return True between ViewDidAppear() and ViewDidDisappear().
  bool IsVisible() const noexcept {
    return visible_;
  }

  /// @brief Sets the controller's navigation title and updates any enclosing HxNavigationController bar.
  /// @param title Literal or localized title string.
  void SetTitle(huxerui::StringVariant title);

  /// @brief Returns the controller's navigation title.
  /// @return Borrowed reference to NavigationItem().title.
  const huxerui::StringVariant& Title() const noexcept {
    return navigation_item_.title;
  }

  /// @brief Replaces this controller's complete HxNavigationItem metadata and refreshes the enclosing navigation bar.
  /// @param item Updated navigation bar metadata.
  void SetNavigationItem(HxNavigationItem item);

  /// @brief Returns the current navigation bar metadata.
  /// @return Const reference to the stored HxNavigationItem.
  const HxNavigationItem& NavigationItem() const noexcept {
    return navigation_item_;
  }

  /// @brief Sets a custom HuxerUI PageTransition policy used when this controller is pushed/popped in navigation.
  /// @param transition Explicit PageTransition policy, or std::nullopt to follow NavigationStyle.
  void SetPageTransition(std::optional<huxerui::PageTransition> transition);

  /// @brief Returns the configured custom PageTransition policy, if any.
  /// @return Optional PageTransition value.
  const std::optional<huxerui::PageTransition>& PageTransition() const noexcept {
    return page_transition_;
  }

  /// @brief Attaches a child controller to this container controller and synchronizes its visibility.
  /// @param child Non-null unattached child controller.
  /// @throws std::invalid_argument If child is null.
  /// @throws std::logic_error If child already has a parent controller or attaching would form a cycle.
  void AddChild(HxRef<HxViewController> child);

  /// @brief Removes a direct child controller from this container controller.
  /// @param child Child controller to detach.
  /// @return True if child was owned and removed; false otherwise.
  bool RemoveChild(const HxRef<HxViewController>& child);

  /// @brief Detaches this controller from its parent container controller, if any.
  void RemoveFromParent();

  /// @brief Returns a weak handle to the enclosing parent controller, or empty if this is a root controller.
  /// @return Non-owning weak reference to the parent HxViewController.
  HxWeak<HxViewController> Parent() const noexcept;

  /// @brief Returns all direct child controllers currently owned by this controller.
  /// @return Borrowed reference to the child controller vector.
  const std::vector<HxRef<HxViewController>>& ChildControllers() const noexcept {
    return children_;
  }

  /// @brief Finds the nearest enclosing HxNavigationController on this controller's ancestor chain.
  /// @return Strong reference to the enclosing HxNavigationController, or null if none encloses this controller.
  HxRef<HxNavigationController> NavigationController() const noexcept;

  /// @brief Finds the nearest enclosing HxTabBarController on this controller's ancestor chain.
  /// @return Strong reference to the enclosing HxTabBarController, or null if none encloses this controller.
  HxRef<HxTabBarController> TabBarController() const noexcept;

  /// @brief Launches an asynchronous coroutine factory bound to this controller's mounted lifetime.
  ///
  /// Safe to call before mount or inside ViewDidLoad(): tasks are queued and flushed inside Lifecycle setup once
  /// mounted, and canceled automatically on ViewDidUnload().
  /// @tparam Factory Callable returning huxerui::Task<void>.
  /// @param factory Coroutine factory whose captures remain owned for the task lifetime.
  /// @return Cancellation token controlling the task.
  template <class Factory>
    requires std::constructible_from<std::decay_t<Factory>, Factory&&> &&
             std::invocable<std::decay_t<Factory>&> &&
             std::same_as<std::invoke_result_t<std::decay_t<Factory>&>, huxerui::Task<void>>
  HxTaskToken Launch(Factory&& factory) {
    return tasks_.Launch(std::forward<Factory>(factory));
  }

  /// @brief Launches a pre-built lazy Task<void> bound to this controller's mounted lifetime.
  /// @param task Move-only lazy task.
  /// @return Cancellation token controlling the task.
  HxTaskToken Launch(huxerui::Task<void>&& task) {
    return tasks_.Launch(std::move(task));
  }

  /// @brief Launches a coroutine member function on a weak-tracked HxObject receiver bound to mounted lifetime.
  /// @tparam Receiver Object type derived from HxObject.
  /// @tparam MemberFn Member function pointer on Receiver returning huxerui::Task<void>.
  /// @param receiver Non-null target receiver tracked weakly.
  /// @param member_fn Member coroutine invoked when the task starts if receiver is still alive.
  /// @return Cancellation token controlling the task.
  /// @throws std::invalid_argument If receiver is null.
  template <class Receiver, class MemberFn>
    requires std::derived_from<std::remove_const_t<Receiver>, HxObject> &&
             std::is_member_function_pointer_v<std::decay_t<MemberFn>> &&
             std::same_as<std::invoke_result_t<std::decay_t<MemberFn>, Receiver*>, huxerui::Task<void>>
  HxTaskToken Launch(Receiver* receiver, MemberFn member_fn) {
    if (receiver == nullptr) {
      throw std::invalid_argument("HuxerUI MVC task receiver must not be null");
    }
    std::weak_ptr<bool> weak_token = detail::GetObjectLivenessToken(*receiver);
    return tasks_.Launch([receiver, weak_token = std::move(weak_token), member_fn]() -> huxerui::Task<void> {
      auto alive = weak_token.lock();
      if (!alive || !*alive) {
        co_return;
      }
      HxRef<const HxObject> keep_alive;
      if (detail::IsObjectSharedOwned(*receiver)) {
        keep_alive = receiver->weak_from_this().lock();
        if (!keep_alive) {
          co_return;
        }
      }
      co_await std::invoke(member_fn, receiver);
    });
  }

  /// @brief Launches an asynchronous coroutine factory bound to this controller's visible lifetime.
  ///
  /// Starts once both mounted and visible, and cancels automatically on ViewDidDisappear() or ViewDidUnload().
  /// @tparam Factory Callable returning huxerui::Task<void>.
  /// @param factory Coroutine factory whose captures remain owned for the task lifetime.
  /// @return Cancellation token controlling the task.
  template <class Factory>
    requires std::constructible_from<std::decay_t<Factory>, Factory&&> &&
             std::invocable<std::decay_t<Factory>&> &&
             std::same_as<std::invoke_result_t<std::decay_t<Factory>&>, huxerui::Task<void>>
  HxTaskToken LaunchWhileVisible(Factory&& factory) {
    return tasks_.LaunchWhileVisible(std::forward<Factory>(factory));
  }

  /// @brief Launches a pre-built lazy Task<void> bound to this controller's visible lifetime.
  /// @param task Move-only lazy task canceled on ViewDidDisappear().
  /// @return Cancellation token controlling the task.
  HxTaskToken LaunchWhileVisible(huxerui::Task<void>&& task) {
    return tasks_.LaunchWhileVisible(std::move(task));
  }

  /// @brief Launches a coroutine member function on a weak-tracked HxObject receiver bound to visible lifetime.
  /// @tparam Receiver Object type derived from HxObject.
  /// @tparam MemberFn Member function pointer on Receiver returning huxerui::Task<void>.
  /// @param receiver Non-null target receiver tracked weakly.
  /// @param member_fn Member coroutine invoked when visible and canceled on ViewDidDisappear().
  /// @return Cancellation token controlling the task.
  /// @throws std::invalid_argument If receiver is null.
  template <class Receiver, class MemberFn>
    requires std::derived_from<std::remove_const_t<Receiver>, HxObject> &&
             std::is_member_function_pointer_v<std::decay_t<MemberFn>> &&
             std::same_as<std::invoke_result_t<std::decay_t<MemberFn>, Receiver*>, huxerui::Task<void>>
  HxTaskToken LaunchWhileVisible(Receiver* receiver, MemberFn member_fn) {
    if (receiver == nullptr) {
      throw std::invalid_argument("HuxerUI MVC task receiver must not be null");
    }
    std::weak_ptr<bool> weak_token = detail::GetObjectLivenessToken(*receiver);
    return tasks_.LaunchWhileVisible(
        [receiver, weak_token = std::move(weak_token), member_fn]() -> huxerui::Task<void> {
          auto alive = weak_token.lock();
          if (!alive || !*alive) {
            co_return;
          }
          HxRef<const HxObject> keep_alive;
          if (detail::IsObjectSharedOwned(*receiver)) {
            keep_alive = receiver->weak_from_this().lock();
            if (!keep_alive) {
              co_return;
            }
          }
          co_await std::invoke(member_fn, receiver);
        }
    );
  }

  /// @brief Cancels all currently running or queued visible-only tasks.
  void CancelVisibleTasks() noexcept {
    tasks_.CancelVisibleTasks();
  }

  /// @brief Posts an owned callback from any thread onto this controller's application UI thread.
  /// @param callback Owned void callback executed on the UI thread (queued if called before mount).
  void Post(std::function<void()> callback) {
    tasks_.Post(std::move(callback));
  }

  /// @brief Displays a passive timed Toast in this controller's mounted window.
  /// @param message Literal or localized Toast message.
  /// @param options Toast timing options.
  /// @return LayerId of the Toast, or 0 if this controller is not mounted.
  huxerui::LayerId ShowToast(huxerui::StringVariant message, huxerui::ToastOptions options = {}) const;

  /// @brief Displays a message-only SnackBar in this controller's mounted window.
  /// @param message Literal or localized SnackBar message.
  /// @param options SnackBar timing options.
  /// @return LayerId of the SnackBar, or 0 if this controller is not mounted.
  huxerui::LayerId ShowSnackBar(huxerui::StringVariant message, huxerui::SnackBarOptions options = {}) const;

  /// @brief Displays an actionable SnackBar in this controller's mounted window.
  /// @param message Literal or localized SnackBar message.
  /// @param action Action button label.
  /// @param on_action Callback invoked when the action is clicked.
  /// @param options SnackBar timing options.
  /// @return LayerId of the SnackBar, or 0 if this controller is not mounted.
  huxerui::LayerId ShowSnackBar(huxerui::StringVariant message, huxerui::StringVariant action,
                                std::function<void()> on_action, huxerui::SnackBarOptions options = {}) const;

  /// @brief Displays a standard themed alert Dialog with one or two buttons.
  /// @param title Dialog heading.
  /// @param message Dialog message body.
  /// @param positive Primary action button label.
  /// @param on_positive Callback invoked on primary action activation.
  /// @param negative Optional secondary action button label.
  /// @param on_negative Callback invoked on secondary action activation.
  /// @param options Core Dialog dismissal and focus options.
  /// @return LayerId of the Dialog, or 0 if this controller is not mounted.
  huxerui::LayerId ShowAlert(huxerui::StringVariant title, huxerui::StringVariant message,
                             huxerui::StringVariant positive = {}, std::function<void()> on_positive = {},
                             std::optional<huxerui::StringVariant> negative = std::nullopt,
                             std::function<void()> on_negative = {}, huxerui::DialogOptions options = {}) const;

  /// @brief Presents a modal HxViewController inside a Dialog and wires its Dismiss() method.
  /// @param controller Non-null view controller to present.
  /// @param options Dialog dismissal, focus, and themed-surface options.
  /// @return LayerId of the Dialog, or 0 if this controller is not mounted.
  /// @throws std::invalid_argument If controller is null.
  huxerui::LayerId PresentDialog(HxRef<HxViewController> controller,
                                 HxDialogPresentationOptions options = {}) const;

  /// @brief Presents a custom HxView inside a Dialog.
  /// @param content Non-null view to display.
  /// @param options Dialog dismissal, focus, and themed-surface options.
  /// @return LayerId of the Dialog, or 0 if this controller is not mounted.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId PresentDialog(HxRef<HxView> content, HxDialogPresentationOptions options = {}) const;

  /// @brief Presents a modal HxViewController inside a BottomSheet and wires its Dismiss() method.
  /// @param controller Non-null view controller to present.
  /// @param options BottomSheet dismissal options.
  /// @return LayerId of the BottomSheet, or 0 if this controller is not mounted.
  /// @throws std::invalid_argument If controller is null.
  huxerui::LayerId PresentBottomSheet(HxRef<HxViewController> controller,
                                      huxerui::BottomSheetOptions options = {}) const;

  /// @brief Presents a custom HxView inside a BottomSheet.
  /// @param content Non-null view to display.
  /// @param options BottomSheet dismissal options.
  /// @return LayerId of the BottomSheet, or 0 if this controller is not mounted.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId PresentBottomSheet(HxRef<HxView> content, huxerui::BottomSheetOptions options = {}) const;

  /// @brief Presents a modal HxViewController using the requested HxModalStyle.
  /// @param controller Non-null view controller to present.
  /// @param style Dialog or BottomSheet modal presentation style.
  /// @return LayerId of the presented overlay, or 0 if this controller is not mounted.
  /// @throws std::invalid_argument If controller is null.
  huxerui::LayerId Present(HxRef<HxViewController> controller, HxModalStyle style = HxModalStyle::Dialog) const;

  /// @brief Displays an HxView Popup anchored to a mounted HxView.
  /// @param anchor Mounted anchor view.
  /// @param content Non-null popup content view.
  /// @param options Popup placement and dismissal options.
  /// @return LayerId of the Popup, or 0 if not mounted or anchor is unmounted.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId ShowPopup(const HxRef<HxView>& anchor, HxRef<HxView> content,
                             huxerui::PopupOptions options = {}) const;

  /// @brief Displays an HxView Popup at a fixed window-local logical point.
  /// @param point Anchor position in window coordinates.
  /// @param content Non-null popup content view.
  /// @param options Popup placement and dismissal options.
  /// @return LayerId of the Popup, or 0 if not mounted.
  /// @throws std::invalid_argument If content is null.
  huxerui::LayerId ShowPopupAt(huxerui::Point point, HxRef<HxView> content,
                               huxerui::PopupOptions options = {}) const;

  /// @brief Displays a semantic Menu anchored to a mounted HxView.
  /// @param anchor Mounted anchor view.
  /// @param entries Menu items and section separators.
  /// @param options Menu placement, width, and dismissal options.
  /// @return LayerId of the Menu, or 0 if not mounted or anchor is unmounted.
  huxerui::LayerId ShowMenu(const HxRef<HxView>& anchor, std::vector<huxerui::MenuEntry> entries,
                            huxerui::MenuOptions options = {}) const;

  /// @brief Displays a semantic Menu at a fixed window-local logical point.
  /// @param point Anchor position in window coordinates.
  /// @param entries Menu items and section separators.
  /// @param options Menu placement, width, and dismissal options.
  /// @return LayerId of the Menu, or 0 if not mounted.
  huxerui::LayerId ShowMenuAt(huxerui::Point point, std::vector<huxerui::MenuEntry> entries,
                              huxerui::MenuOptions options = {}) const;

  /// @brief Dismisses an overlay previously presented by this controller.
  /// @param id LayerId returned by a Show*() or Present*() call.
  /// @return True if dismissal started; false for stale identifiers or when unmounted.
  bool DismissOverlay(huxerui::LayerId id) const;

  /// @brief Dismisses this controller when it is currently presented as a modal Dialog or BottomSheet.
  /// @return True if a modal presentation accepted dismissal; false if this controller is not modally presented.
  bool Dismiss();

  /// @brief Produces a declarative HuxerUI View hosting this controller's view and lifecycle scope.
  /// @return Declarative View carrying .Key(Id()) ready to embed in declarative HuxerUI trees.
  /// @throws std::logic_error If this controller was not created with HxMake().
  huxerui::View AsView();

protected:
  /// @brief Creates the initial root view for this controller.
  ///
  /// The default implementation assigns an empty HxVStack. Override and call SetView() to provide a custom root view.
  virtual void LoadView();

  /// @brief Called once immediately after LoadView() establishes the controller's root view.
  virtual void ViewDidLoad() {}

  /// @brief Called outside composition when this controller transitions to visible (mounted and active in its parent).
  virtual void ViewDidAppear() {}

  /// @brief Called outside composition when this controller leaves the visible state (hidden, covered, or unmounting).
  virtual void ViewDidDisappear() {}

  /// @brief Called outside composition when this controller unmounts from its HuxerUI composition scope.
  virtual void ViewDidUnload() {}

  /// @brief Propagates visibility transitions to child controllers.
  ///
  /// Default implementation forwards visibility to every direct child controller. Container controllers such as
  /// HxNavigationController and HxTabBarController override this method to propagate only to their active child.
  /// @param visible Effective foreground visibility of this controller.
  virtual void OnVisibilityChanged(bool visible);

  /// @brief Updates container-controlled visibility for a direct child controller.
  /// @param child Direct child controller whose active visibility within this container changed.
  /// @param visible Whether the child is currently active/visible within this container.
  void SetChildVisible(const HxRef<HxViewController>& child, bool visible);

private:
  huxerui::View AsViewInternal(bool include_page_transition);
  huxerui::View Compose(std::uint64_t mount_token, huxerui::TaskScope task_scope, bool include_page_transition);
  void EnsureViewLoaded();
  void SetParentVisible(bool parent_visible);
  void UpdateEffectiveVisibility();
  void HandleDidMount(std::uint64_t mount_token, huxerui::TaskScope task_scope);
  void HandleWillUnmount(std::uint64_t mount_token);
  bool IsAncestorControllerOf(const HxViewController& candidate) const noexcept;
  void InvalidateController();
  void NotifyNavigationItemChanged();
  void SetDismissAction(std::function<bool()> action);

  std::uint64_t id_ = 0;
  HxRef<HxView> view_;
  bool view_loaded_ = false;
  bool loading_view_ = false;

  HxViewController* parent_raw_ = nullptr;
  std::weak_ptr<bool> parent_token_;
  std::vector<HxRef<HxViewController>> children_;

  std::uint64_t active_mount_token_ = 0;
  bool mounted_ = false;
  bool parent_visible_ = true;
  bool visible_ = false;
  huxerui::State<std::uint64_t> revision_;

  HxNavigationItem navigation_item_;
  huxerui::State<std::uint64_t> nav_item_revision_;
  std::optional<huxerui::PageTransition> page_transition_;
  HxTaskBag tasks_;
  HxOverlayHost overlays_;
  std::function<bool()> dismiss_action_;

  friend class HxOverlayHost;
  friend class HxNavigationController;
  friend class HxTabBarController;
  friend huxerui::View RenderHxViewControllerScope(HxWeak<HxViewController> weak_self, bool include_page_transition);
};

} // namespace huxerui::mvc
