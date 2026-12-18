#include <huxerui/mvc/navigation.h>

#include <algorithm>
#include <stdexcept>
#include <unordered_set>

#include <huxerui/environment.h>
#include <huxerui/lifecycle.h>
#include <huxerui/modifier.h>
#include <huxerui/view.h>

namespace huxerui::mvc {

class HxNavigationController::StackHostView final : public HxView {
public:
  explicit StackHostView(HxWeak<HxNavigationController> owner) : owner_(std::move(owner)) {}

  void NotifyChanged() {
    Invalidate();
  }

protected:
  huxerui::View BuildView() override {
    auto owner = owner_.lock();
    if (!owner) {
      return huxerui::Stack{};
    }
    return owner->BuildStackView();
  }

  void OnWillUnmount() override {
    if (auto owner = owner_.lock()) {
      owner->path_state_ = huxerui::State<huxerui::NavigationPath<std::uint64_t>>{};
    }
  }

private:
  HxWeak<HxNavigationController> owner_;
};

HxNavigationController::HxNavigationController(HxRef<HxViewController> root) {
  if (root) {
    Push(std::move(root));
  }
}

HxNavigationController::~HxNavigationController() {
  route_lookup_.clear();
  stack_.clear();
}

void HxNavigationController::Push(HxRef<HxViewController> controller) {
  if (!controller) {
    throw std::invalid_argument("HuxerUI MVC HxNavigationController::Push() controller must not be null");
  }
  AddChild(controller);
  const std::uint64_t token = next_route_token_++;
  const bool was_empty = stack_.empty();
  stack_.push_back(StackEntry{token, controller});
  route_lookup_.emplace(token, controller);

  RefreshChildVisibility();
  if (was_empty) {
    ++root_generation_;
    path_state_ = huxerui::State<huxerui::NavigationPath<std::uint64_t>>{};
    InvalidateStackHost();
  } else {
    PushPathToState();
  }
  if (on_stack_changed_) {
    on_stack_changed_();
  }
}

bool HxNavigationController::Pop() {
  if (stack_.size() <= 1) {
    return false;
  }
  StackEntry popped = std::move(stack_.back());
  stack_.pop_back();
  route_lookup_.erase(popped.route_token);
  RemoveChild(popped.controller);

  RefreshChildVisibility();
  PushPathToState();
  if (on_stack_changed_) {
    on_stack_changed_();
  }
  return true;
}

bool HxNavigationController::PopToRoot() {
  if (stack_.size() <= 1) {
    return false;
  }
  while (stack_.size() > 1) {
    StackEntry popped = std::move(stack_.back());
    stack_.pop_back();
    route_lookup_.erase(popped.route_token);
    RemoveChild(popped.controller);
  }
  RefreshChildVisibility();
  PushPathToState();
  if (on_stack_changed_) {
    on_stack_changed_();
  }
  return true;
}

bool HxNavigationController::PopTo(const HxRef<HxViewController>& target) {
  if (!target || stack_.size() <= 1) {
    return false;
  }
  auto found = std::find_if(stack_.begin(), stack_.end(),
                            [&target](const StackEntry& entry) { return entry.controller == target; });
  if (found == stack_.end() || std::next(found) == stack_.end()) {
    return false;
  }
  const std::size_t target_count = static_cast<std::size_t>(found - stack_.begin()) + 1;
  while (stack_.size() > target_count) {
    StackEntry popped = std::move(stack_.back());
    stack_.pop_back();
    route_lookup_.erase(popped.route_token);
    RemoveChild(popped.controller);
  }
  RefreshChildVisibility();
  PushPathToState();
  if (on_stack_changed_) {
    on_stack_changed_();
  }
  return true;
}

void HxNavigationController::ReplaceTop(HxRef<HxViewController> controller) {
  if (!controller) {
    throw std::invalid_argument("HuxerUI MVC HxNavigationController::ReplaceTop() controller must not be null");
  }
  if (stack_.empty()) {
    Push(std::move(controller));
    return;
  }
  if (stack_.size() == 1) {
    SetViewControllers({std::move(controller)});
    return;
  }
  AddChild(controller);
  StackEntry removed = std::move(stack_.back());
  const std::uint64_t token = next_route_token_++;
  stack_.back() = StackEntry{token, controller};
  route_lookup_.erase(removed.route_token);
  route_lookup_.emplace(token, controller);
  RemoveChild(removed.controller);

  RefreshChildVisibility();
  PushPathToState();
  if (on_stack_changed_) {
    on_stack_changed_();
  }
}

void HxNavigationController::SetViewControllers(std::vector<HxRef<HxViewController>> controllers) {
  std::unordered_set<const HxViewController*> seen;
  for (const auto& vc : controllers) {
    if (!vc) {
      throw std::invalid_argument("HuxerUI MVC HxNavigationController::SetViewControllers() cannot contain null");
    }
    if (!seen.insert(vc.get()).second) {
      throw std::invalid_argument(
          "HuxerUI MVC HxNavigationController::SetViewControllers() cannot contain duplicate controllers"
      );
    }
  }

  std::unordered_map<const HxViewController*, std::uint64_t> existing_tokens;
  for (const auto& entry : stack_) {
    existing_tokens.emplace(entry.controller.get(), entry.route_token);
  }

  const HxViewController* old_root = stack_.empty() ? nullptr : stack_.front().controller.get();
  const HxViewController* new_root = controllers.empty() ? nullptr : controllers.front().get();

  // Detach controllers no longer present in the target stack.
  for (const auto& entry : stack_) {
    if (!seen.contains(entry.controller.get())) {
      RemoveChild(entry.controller);
    }
  }

  // Build next stack, preserving route tokens for reused controllers.
  std::vector<StackEntry> next_stack;
  next_stack.reserve(controllers.size());
  std::unordered_map<std::uint64_t, HxRef<HxViewController>> next_lookup;
  for (auto& vc : controllers) {
    std::uint64_t token = 0;
    const auto found = existing_tokens.find(vc.get());
    if (found != existing_tokens.end()) {
      token = found->second;
    } else {
      AddChild(vc);
      token = next_route_token_++;
    }
    next_lookup.emplace(token, vc);
    next_stack.push_back(StackEntry{token, std::move(vc)});
  }

  stack_ = std::move(next_stack);
  route_lookup_ = std::move(next_lookup);
  RefreshChildVisibility();

  if (old_root != new_root) {
    ++root_generation_;
    path_state_ = huxerui::State<huxerui::NavigationPath<std::uint64_t>>{};
    InvalidateStackHost();
  } else {
    PushPathToState();
  }
  if (on_stack_changed_) {
    on_stack_changed_();
  }
}

HxRef<HxViewController> HxNavigationController::RootViewController() const noexcept {
  return stack_.empty() ? HxRef<HxViewController>{} : stack_.front().controller;
}

HxRef<HxViewController> HxNavigationController::TopViewController() const noexcept {
  return stack_.empty() ? HxRef<HxViewController>{} : stack_.back().controller;
}

std::vector<HxRef<HxViewController>> HxNavigationController::ViewControllers() const {
  std::vector<HxRef<HxViewController>> result;
  result.reserve(stack_.size());
  for (const auto& entry : stack_) {
    result.push_back(entry.controller);
  }
  return result;
}

void HxNavigationController::SetNavigationBarHidden(bool hidden) {
  if (navigation_bar_hidden_ == hidden) {
    return;
  }
  navigation_bar_hidden_ = hidden;
  for (const auto& entry : stack_) {
    entry.controller->NotifyNavigationItemChanged();
  }
  InvalidateStackHost();
}

void HxNavigationController::SetBackButtonLabel(huxerui::StringVariant label) {
  if (back_button_label_ == label) {
    return;
  }
  back_button_label_ = std::move(label);
  for (const auto& entry : stack_) {
    entry.controller->NotifyNavigationItemChanged();
  }
}

void HxNavigationController::SetTitleAlignment(huxerui::TopAppBarTitleAlignment alignment) {
  if (title_alignment_ == alignment) {
    return;
  }
  title_alignment_ = alignment;
  for (const auto& entry : stack_) {
    entry.controller->NotifyNavigationItemChanged();
  }
}

void HxNavigationController::SetNavigationStyle(std::optional<huxerui::NavigationStyle> style) {
  if (navigation_style_ == style) {
    return;
  }
  navigation_style_ = std::move(style);
  InvalidateStackHost();
}

void HxNavigationController::SetOnStackChanged(std::function<void()> handler) {
  on_stack_changed_ = std::move(handler);
}

void HxNavigationController::LoadView() {
  stack_host_view_ = HxMake<StackHostView>(WeakFromThis<HxNavigationController>());
  SetView(stack_host_view_);
}

void HxNavigationController::OnVisibilityChanged(bool) {
  RefreshChildVisibility();
}

huxerui::View HxNavigationController::BuildStackView() {
  if (stack_.empty()) {
    return huxerui::Stack{};
  }

  if (!path_state_.IsValid()) {
    path_state_ = huxerui::State<huxerui::NavigationPath<std::uint64_t>>{BuildCurrentPath()};
  }

  HxWeak<HxNavigationController> weak_self = WeakFromThis<HxNavigationController>();
  huxerui::Lifecycle(
      [weak_self]() {
        if (auto self = weak_self.lock()) {
          self->SyncStackFromPath();
        }
      },
      path_state_
  );

  const StackEntry root_entry = stack_.front();
  huxerui::View nav_stack =
      huxerui::NavigationStack(
          [weak_self, root_token = root_entry.route_token, root_vc = root_entry.controller]() -> huxerui::View {
            auto self = weak_self.lock();
            if (!self) {
              return huxerui::Stack{};
            }
            return self->BuildPageView(root_token, root_vc, true);
          },
          path_state_,
          [weak_self](const std::uint64_t& token) -> huxerui::View {
            auto self = weak_self.lock();
            if (!self) {
              return huxerui::Stack{};
            }
            const auto found = self->route_lookup_.find(token);
            if (found == self->route_lookup_.end() || !found->second) {
              return huxerui::Stack{};
            }
            return self->BuildPageView(token, found->second, false);
          }
      )
          .Key(root_generation_);

  if (navigation_style_) {
    return huxerui::Stack{huxerui::ProvideEnvironment(*navigation_style_, std::move(nav_stack))};
  }
  return nav_stack;
}

huxerui::View HxNavigationController::BuildPageView(std::uint64_t route_token, const HxRef<HxViewController>& controller,
                                                    bool is_root) {
  if (!controller) {
    return huxerui::Stack{}.Key(route_token);
  }
  controller->EnsureViewLoaded();

  HxWeak<HxNavigationController> weak_nav = WeakFromThis<HxNavigationController>();
  huxerui::View bar = huxerui::Scope([weak_nav, controller, is_root]() -> huxerui::View {
    auto nav = weak_nav.lock();
    if (!nav || !controller) {
      return {};
    }
    if (!controller->nav_item_revision_.IsValid()) {
      controller->nav_item_revision_ = huxerui::State<std::uint64_t>{0};
    }
    (void)controller->nav_item_revision_.Get();

    const HxNavigationItem& item = controller->NavigationItem();
    if (nav->navigation_bar_hidden_ || item.navigation_bar_hidden) {
      return {};
    }

    std::optional<huxerui::View> leading;
    if (item.leading_view && item.leading_view->Visibility() != HxVisibility::Collapsed) {
      leading = item.leading_view->AsView();
    } else if (!is_root && !item.hides_back_button) {
      leading = huxerui::Button(nav->back_button_label_).OnClick([weak_nav]() {
        if (auto active_nav = weak_nav.lock()) {
          active_nav->Pop();
        }
      });
    }

    std::vector<huxerui::View> actions;
    actions.reserve(item.trailing_views.size());
    for (const auto& action : item.trailing_views) {
      if (action && action->Visibility() != HxVisibility::Collapsed) {
        actions.push_back(action->AsView());
      }
    }

    huxerui::StringVariant bar_title =
        (item.title == huxerui::StringVariant{}) ? huxerui::StringVariant("\xC2\xA0") : item.title;
    return huxerui::TopAppBar(std::move(bar_title), std::move(leading), std::move(actions))
        .TitleAlignment(nav->title_alignment_);
  });

  huxerui::View page_root =
      huxerui::Column{
          std::move(bar),
          controller->AsViewInternal(false).With(huxerui::Grow{1.0F}),
      }
          .With(huxerui::CrossAlign{huxerui::CrossAxisAlignment::Stretch})
          .Key(route_token);

  if (controller->PageTransition()) {
    page_root = std::move(page_root).With(*controller->PageTransition());
  }
  return page_root;
}

huxerui::NavigationPath<std::uint64_t> HxNavigationController::BuildCurrentPath() const {
  if (stack_.size() <= 1) {
    return {};
  }
  std::vector<std::uint64_t> routes;
  routes.reserve(stack_.size() - 1);
  for (std::size_t index = 1; index < stack_.size(); ++index) {
    routes.push_back(stack_[index].route_token);
  }
  return huxerui::NavigationPath<std::uint64_t>(std::move(routes));
}

void HxNavigationController::PushPathToState() {
  if (path_state_.IsValid()) {
    path_state_ = BuildCurrentPath();
  } else {
    InvalidateStackHost();
  }
}

void HxNavigationController::SyncStackFromPath() {
  if (!path_state_.IsValid() || stack_.empty()) {
    return;
  }
  const huxerui::NavigationPath<std::uint64_t>& current = path_state_.Get();
  const auto routes = current.Routes();
  const std::size_t expected_depth = routes.size() + 1;

  if (expected_depth == stack_.size()) {
    bool identical = true;
    for (std::size_t index = 0; index < routes.size(); ++index) {
      if (stack_[index + 1].route_token != routes[index]) {
        identical = false;
        break;
      }
    }
    if (identical) {
      return;
    }
  }

  std::unordered_set<std::uint64_t> active_tokens;
  active_tokens.insert(stack_.front().route_token);
  for (const std::uint64_t token : routes) {
    active_tokens.insert(token);
  }

  std::vector<StackEntry> next_stack;
  next_stack.reserve(expected_depth);
  next_stack.push_back(stack_.front());

  for (const std::uint64_t token : routes) {
    const auto found = route_lookup_.find(token);
    if (found != route_lookup_.end() && found->second) {
      next_stack.push_back(StackEntry{token, found->second});
    }
  }

  std::vector<StackEntry> removed;
  for (std::size_t index = 1; index < stack_.size(); ++index) {
    if (!active_tokens.contains(stack_[index].route_token)) {
      removed.push_back(stack_[index]);
    }
  }

  stack_ = std::move(next_stack);
  for (const auto& entry : removed) {
    route_lookup_.erase(entry.route_token);
    RemoveChild(entry.controller);
  }

  RefreshChildVisibility();
  if (on_stack_changed_) {
    on_stack_changed_();
  }
}

void HxNavigationController::RefreshChildVisibility() {
  const bool nav_visible = IsVisible();
  for (std::size_t index = 0; index < stack_.size(); ++index) {
    const bool is_top = (index + 1 == stack_.size());
    SetChildVisible(stack_[index].controller, nav_visible && is_top);
  }
}

void HxNavigationController::InvalidateStackHost() {
  if (stack_host_view_) {
    stack_host_view_->NotifyChanged();
  }
}

} // namespace huxerui::mvc
