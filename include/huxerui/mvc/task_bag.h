#pragma once

/// @file
/// @brief Lifecycle-bound asynchronous task launching with pre-mount queuing and visibility-scoped cancellation.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/task_bag.h> and link HuxerUI::MVC. HxTaskBag wraps HuxerUI's
/// structured-concurrency TaskScope so controllers can safely call Launch(), LaunchWhileVisible(), and Post() even
/// before RunApplication() or initial mount; queued work flushes inside Lifecycle setup outside composition.

#include <concepts>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <huxerui/task.h>

namespace huxerui::mvc {

/// @brief Cancellation handle for a task scheduled through HxTaskBag or HxViewController.
///
/// Copying an HxTaskToken shares control over the same launched or queued task. Destroying a token does not cancel
/// the task; call Cancel() explicitly or let the owning controller's mounted/visible lifecycle cancel it.
class HxTaskToken final {
public:
  HxTaskToken() noexcept = default;
  HxTaskToken(const HxTaskToken&) = default;
  HxTaskToken(HxTaskToken&&) noexcept = default;
  HxTaskToken& operator=(const HxTaskToken&) = default;
  HxTaskToken& operator=(HxTaskToken&&) noexcept = default;
  ~HxTaskToken() = default;

  /// @brief Requests cancellation of the associated task, suppressing queued execution if not yet started.
  void Cancel() const noexcept;

  /// @brief Reports whether cancellation has been requested for this task token.
  /// @return True if Cancel() was called or the owning lifecycle canceled this task.
  bool IsCanceled() const noexcept;

private:
  struct Slot {
    std::mutex mutex;
    std::optional<huxerui::TaskHandle> handle;
    bool canceled = false;
  };

  explicit HxTaskToken(std::shared_ptr<Slot> slot) noexcept : slot_(std::move(slot)) {}

  std::shared_ptr<Slot> slot_;

  friend class HxTaskBag;
};

/// @brief Manages mounted-lifetime and visible-lifetime coroutine tasks for a controller.
///
/// Tasks submitted before AttachScope() are queued and launched once the controller mounts inside Lifecycle setup
/// (after composition finishes), preventing composition-phase exceptions. Visible tasks are canceled automatically
/// whenever SetVisible(false) is called, while alive tasks remain active until DetachScope().
class HxTaskBag final {
public:
  HxTaskBag() = default;
  HxTaskBag(const HxTaskBag&) = delete;
  HxTaskBag& operator=(const HxTaskBag&) = delete;
  HxTaskBag(HxTaskBag&&) = delete;
  HxTaskBag& operator=(HxTaskBag&&) = delete;
  ~HxTaskBag();

  /// @brief Schedules a coroutine factory tied to the mounted lifecycle.
  ///
  /// The factory runs on the UI thread immediately if a TaskScope is attached, or upon mount inside Lifecycle setup.
  /// @tparam Factory Copyable or move-constructible callable returning huxerui::Task<void>.
  /// @param factory Coroutine factory whose captures remain owned until task completion or cancellation.
  /// @return Cancellation token controlling this task.
  template <class Factory>
    requires std::constructible_from<std::decay_t<Factory>, Factory&&> &&
             std::invocable<std::decay_t<Factory>&> &&
             std::same_as<std::invoke_result_t<std::decay_t<Factory>&>, huxerui::Task<void>>
  HxTaskToken Launch(Factory&& factory) {
    auto owned = std::make_shared<std::decay_t<Factory>>(std::forward<Factory>(factory));
    return LaunchErased(
        [owned]() -> huxerui::Task<void> { return std::invoke(*owned); },
        false
    );
  }

  /// @brief Schedules a pre-built lazy Task<void> tied to the mounted lifecycle.
  /// @param task Move-only lazy task transferred into the owning scope.
  /// @return Cancellation token controlling this task.
  HxTaskToken Launch(huxerui::Task<void>&& task);

  /// @brief Schedules a coroutine factory tied to the visible lifecycle.
  ///
  /// Starts only while both mounted and visible, and cancels automatically when SetVisible(false) or DetachScope()
  /// runs. Suitable for periodic polling, live subscriptions, and foreground refresh loops.
  /// @tparam Factory Callable returning huxerui::Task<void>.
  /// @param factory Coroutine factory whose captures remain owned until task completion or cancellation.
  /// @return Cancellation token controlling this task.
  template <class Factory>
    requires std::constructible_from<std::decay_t<Factory>, Factory&&> &&
             std::invocable<std::decay_t<Factory>&> &&
             std::same_as<std::invoke_result_t<std::decay_t<Factory>&>, huxerui::Task<void>>
  HxTaskToken LaunchWhileVisible(Factory&& factory) {
    auto owned = std::make_shared<std::decay_t<Factory>>(std::forward<Factory>(factory));
    return LaunchErased(
        [owned]() -> huxerui::Task<void> { return std::invoke(*owned); },
        true
    );
  }

  /// @brief Schedules a pre-built lazy Task<void> tied to the visible lifecycle.
  /// @param task Move-only lazy task canceled automatically when visibility ends.
  /// @return Cancellation token controlling this task.
  HxTaskToken LaunchWhileVisible(huxerui::Task<void>&& task);

  /// @brief Posts an owned callback to the owning UI thread from any thread.
  ///
  /// When called before mount, the callback is queued and flushed on the UI thread when AttachScope() runs. Late posts
  /// after scope closure are discarded safely.
  /// @param callback Owned void callback executed on the application UI thread.
  void Post(std::function<void()> callback);

  /// @brief Cancels every task launched with LaunchWhileVisible() and drops queued visible tasks.
  void CancelVisibleTasks() noexcept;

  /// @brief Cancels all alive and visible tasks tracked by this bag and drops queued tasks.
  void CancelAll() noexcept;

  /// @brief Binds an active HuxerUI TaskScope (called from Lifecycle setup outside composition) and flushes queued work.
  /// @param scope Active composition-bound TaskScope acquired via huxerui::UseTaskScope().
  /// @param visible Whether the owner is currently visible.
  void AttachScope(huxerui::TaskScope scope, bool visible);

  /// @brief Updates visibility state, flushing queued visible tasks on true or canceling active visible tasks on false.
  /// @param visible New effective visibility state.
  void SetVisible(bool visible);

  /// @brief Detaches the active TaskScope on unmount and cancels tracked tasks.
  void DetachScope() noexcept;

  /// @brief Reports whether an active TaskScope is currently attached.
  /// @return True between AttachScope() and DetachScope().
  bool IsAttached() const noexcept;

private:
  using TaskFactory = std::function<huxerui::Task<void>()>;

  struct PendingTask {
    std::shared_ptr<HxTaskToken::Slot> slot;
    TaskFactory factory;
  };

  HxTaskToken LaunchErased(TaskFactory factory, bool visible_only);
  void StartTaskLocked(const std::shared_ptr<HxTaskToken::Slot>& slot, TaskFactory factory, bool visible_only,
                       const huxerui::TaskScope& scope);

  mutable std::mutex mutex_;
  std::optional<huxerui::TaskScope> scope_;
  bool visible_ = false;
  std::vector<PendingTask> pending_alive_;
  std::vector<PendingTask> pending_visible_;
  std::vector<std::function<void()>> pending_posts_;
  std::vector<std::shared_ptr<HxTaskToken::Slot>> alive_slots_;
  std::vector<std::shared_ptr<HxTaskToken::Slot>> visible_slots_;
};

} // namespace huxerui::mvc
