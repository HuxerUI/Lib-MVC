#include <huxerui/mvc/task_bag.h>

#include <stdexcept>

namespace huxerui::mvc {

void HxTaskToken::Cancel() const noexcept {
  if (!slot_) {
    return;
  }
  std::optional<huxerui::TaskHandle> handle;
  {
    std::scoped_lock lock(slot_->mutex);
    slot_->canceled = true;
    handle = slot_->handle;
    slot_->handle.reset();
  }
  if (handle) {
    handle->Cancel();
  }
}

bool HxTaskToken::IsCanceled() const noexcept {
  if (!slot_) {
    return true;
  }
  std::scoped_lock lock(slot_->mutex);
  return slot_->canceled;
}

HxTaskBag::~HxTaskBag() {
  CancelAll();
}

HxTaskToken HxTaskBag::Launch(huxerui::Task<void>&& task) {
  auto holder = std::make_shared<huxerui::Task<void>>(std::move(task));
  return LaunchErased(
      [holder]() mutable -> huxerui::Task<void> { return std::move(*holder); },
      false
  );
}

HxTaskToken HxTaskBag::LaunchWhileVisible(huxerui::Task<void>&& task) {
  auto holder = std::make_shared<huxerui::Task<void>>(std::move(task));
  return LaunchErased(
      [holder]() mutable -> huxerui::Task<void> { return std::move(*holder); },
      true
  );
}

void HxTaskBag::Post(std::function<void()> callback) {
  if (!callback) {
    return;
  }
  std::optional<huxerui::TaskScope> active_scope;
  {
    std::scoped_lock lock(mutex_);
    if (scope_) {
      active_scope = scope_;
    } else {
      pending_posts_.push_back(std::move(callback));
      return;
    }
  }
  active_scope->Post(std::move(callback));
}

void HxTaskBag::CancelVisibleTasks() noexcept {
  std::vector<std::shared_ptr<HxTaskToken::Slot>> slots;
  std::vector<PendingTask> pending;
  {
    std::scoped_lock lock(mutex_);
    slots = std::move(visible_slots_);
    visible_slots_.clear();
    pending = std::move(pending_visible_);
    pending_visible_.clear();
  }
  for (const auto& item : pending) {
    HxTaskToken(item.slot).Cancel();
  }
  for (const auto& slot : slots) {
    HxTaskToken(slot).Cancel();
  }
}

void HxTaskBag::CancelAll() noexcept {
  std::vector<std::shared_ptr<HxTaskToken::Slot>> alive_slots;
  std::vector<std::shared_ptr<HxTaskToken::Slot>> visible_slots;
  std::vector<PendingTask> pending_alive;
  std::vector<PendingTask> pending_visible;
  {
    std::scoped_lock lock(mutex_);
    alive_slots = std::move(alive_slots_);
    visible_slots = std::move(visible_slots_);
    pending_alive = std::move(pending_alive_);
    pending_visible = std::move(pending_visible_);
    alive_slots_.clear();
    visible_slots_.clear();
    pending_alive_.clear();
    pending_visible_.clear();
    pending_posts_.clear();
  }
  for (const auto& item : pending_alive) {
    HxTaskToken(item.slot).Cancel();
  }
  for (const auto& item : pending_visible) {
    HxTaskToken(item.slot).Cancel();
  }
  for (const auto& slot : alive_slots) {
    HxTaskToken(slot).Cancel();
  }
  for (const auto& slot : visible_slots) {
    HxTaskToken(slot).Cancel();
  }
}

void HxTaskBag::AttachScope(huxerui::TaskScope scope, bool visible) {
  std::vector<PendingTask> to_start_alive;
  std::vector<PendingTask> to_start_visible;
  std::vector<std::function<void()>> posts;
  {
    std::scoped_lock lock(mutex_);
    scope_ = scope;
    visible_ = visible;
    to_start_alive = std::move(pending_alive_);
    pending_alive_.clear();
    if (visible_) {
      to_start_visible = std::move(pending_visible_);
      pending_visible_.clear();
    }
    posts = std::move(pending_posts_);
    pending_posts_.clear();

    for (auto& item : to_start_alive) {
      StartTaskLocked(item.slot, std::move(item.factory), false, *scope_);
    }
    for (auto& item : to_start_visible) {
      StartTaskLocked(item.slot, std::move(item.factory), true, *scope_);
    }
  }
  for (auto& post : posts) {
    scope.Post(std::move(post));
  }
}

void HxTaskBag::SetVisible(bool visible) {
  if (!visible) {
    {
      std::scoped_lock lock(mutex_);
      visible_ = false;
    }
    CancelVisibleTasks();
    return;
  }

  std::scoped_lock lock(mutex_);
  visible_ = true;
  if (!scope_) {
    return;
  }
  auto to_start = std::move(pending_visible_);
  pending_visible_.clear();
  for (auto& item : to_start) {
    StartTaskLocked(item.slot, std::move(item.factory), true, *scope_);
  }
}

void HxTaskBag::DetachScope() noexcept {
  {
    std::scoped_lock lock(mutex_);
    scope_.reset();
    visible_ = false;
  }
  CancelAll();
}

bool HxTaskBag::IsAttached() const noexcept {
  std::scoped_lock lock(mutex_);
  return scope_.has_value();
}

HxTaskToken HxTaskBag::LaunchErased(TaskFactory factory, bool visible_only) {
  if (!factory) {
    throw std::invalid_argument("HuxerUI MVC task factory must not be empty");
  }
  auto slot = std::make_shared<HxTaskToken::Slot>();
  std::scoped_lock lock(mutex_);
  if (scope_ && (!visible_only || visible_)) {
    StartTaskLocked(slot, std::move(factory), visible_only, *scope_);
  } else if (visible_only) {
    pending_visible_.push_back({slot, std::move(factory)});
  } else {
    pending_alive_.push_back({slot, std::move(factory)});
  }
  return HxTaskToken(std::move(slot));
}

void HxTaskBag::StartTaskLocked(const std::shared_ptr<HxTaskToken::Slot>& slot, TaskFactory factory, bool visible_only,
                                const huxerui::TaskScope& scope) {
  {
    std::scoped_lock slot_lock(slot->mutex);
    if (slot->canceled) {
      return;
    }
  }
  huxerui::TaskHandle handle = scope.Launch(std::move(factory));
  bool canceled_while_starting = false;
  {
    std::scoped_lock slot_lock(slot->mutex);
    if (slot->canceled) {
      canceled_while_starting = true;
    } else {
      slot->handle = handle;
    }
  }
  if (canceled_while_starting) {
    handle.Cancel();
    return;
  }
  if (visible_only) {
    visible_slots_.push_back(slot);
  } else {
    alive_slots_.push_back(slot);
  }
}

} // namespace huxerui::mvc
