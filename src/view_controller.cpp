#include <huxerui/mvc/view_controller.h>

#include <algorithm>
#include <atomic>
#include <stdexcept>

#include <huxerui/lifecycle.h>

#include <huxerui/mvc/layouts.h>
#include <huxerui/mvc/navigation.h>

namespace huxerui::mvc {

namespace {

std::uint64_t NextControllerId() noexcept {
  static std::atomic<std::uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

std::uint64_t NextControllerMountToken() noexcept {
  static std::atomic<std::uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

} // namespace

HxViewController::HxViewController() : id_(NextControllerId()) {}

HxViewController::~HxViewController() {
  tasks_.DetachScope();
  for (const auto& child : children_) {
    if (child && child->parent_raw_ == this) {
      child->parent_raw_ = nullptr;
      child->parent_token_.reset();
    }
  }
  children_.clear();
}

HxRef<HxView> HxViewController::View() {
  EnsureViewLoaded();
  return view_;
}

void HxViewController::SetTitle(huxerui::StringVariant title) {
  if (navigation_item_.title == title) {
    return;
  }
  navigation_item_.title = std::move(title);
  NotifyNavigationItemChanged();
}

void HxViewController::SetNavigationItem(HxNavigationItem item) {
  navigation_item_ = std::move(item);
  NotifyNavigationItemChanged();
}

void HxViewController::SetPageTransition(std::optional<huxerui::PageTransition> transition) {
  if (page_transition_ == transition) {
    return;
  }
  page_transition_ = std::move(transition);
  InvalidateController();
  NotifyNavigationItemChanged();
}

void HxViewController::AddChild(HxRef<HxViewController> child) {
  if (!child) {
    throw std::invalid_argument("HuxerUI MVC child controller must not be null");
  }
  if (child.get() == this || child->IsAncestorControllerOf(*this)) {
    throw std::logic_error("HuxerUI MVC controller hierarchy cannot contain a cycle");
  }
  auto existing_parent = child->parent_token_.lock();
  if (existing_parent && *existing_parent && child->parent_raw_ != nullptr) {
    throw std::logic_error(
        "HuxerUI MVC child controller already belongs to a parent; call RemoveFromParent() before reattaching"
    );
  }
  child->parent_raw_ = this;
  child->parent_token_ = detail::GetObjectLivenessToken(*this);
  children_.push_back(child);
  child->SetParentVisible(visible_);
}

bool HxViewController::RemoveChild(const HxRef<HxViewController>& child) {
  if (!child) {
    return false;
  }
  const auto it = std::find(children_.begin(), children_.end(), child);
  if (it == children_.end()) {
    return false;
  }
  HxRef<HxViewController> removed = *it;
  children_.erase(it);
  if (removed->parent_raw_ == this) {
    removed->parent_raw_ = nullptr;
    removed->parent_token_.reset();
  }
  removed->SetParentVisible(false);
  return true;
}

void HxViewController::RemoveFromParent() {
  auto alive = parent_token_.lock();
  if (!alive || !*alive || parent_raw_ == nullptr) {
    parent_raw_ = nullptr;
    parent_token_.reset();
    return;
  }
  HxViewController* parent = parent_raw_;
  auto self = WeakFromThis<HxViewController>().lock();
  if (!self) {
    parent_raw_ = nullptr;
    parent_token_.reset();
    return;
  }
  parent->RemoveChild(self);
}

HxWeak<HxViewController> HxViewController::Parent() const noexcept {
  auto alive = parent_token_.lock();
  if (!alive || !*alive || parent_raw_ == nullptr) {
    return {};
  }
  return parent_raw_->WeakFromThis<HxViewController>();
}

HxRef<HxNavigationController> HxViewController::NavigationController() const noexcept {
  const HxViewController* current = this;
  while (current != nullptr) {
    auto alive = current->parent_token_.lock();
    if (!alive || !*alive || current->parent_raw_ == nullptr) {
      return {};
    }
    HxViewController* parent = current->parent_raw_;
    if (auto strong_parent = parent->WeakFromThis<HxViewController>().lock()) {
      if (auto nav = std::dynamic_pointer_cast<HxNavigationController>(strong_parent)) {
        return nav;
      }
    }
    current = parent;
  }
  return {};
}

HxRef<HxTabBarController> HxViewController::TabBarController() const noexcept {
  const HxViewController* current = this;
  while (current != nullptr) {
    auto alive = current->parent_token_.lock();
    if (!alive || !*alive || current->parent_raw_ == nullptr) {
      return {};
    }
    HxViewController* parent = current->parent_raw_;
    if (auto strong_parent = parent->WeakFromThis<HxViewController>().lock()) {
      if (auto tabs = std::dynamic_pointer_cast<HxTabBarController>(strong_parent)) {
        return tabs;
      }
    }
    current = parent;
  }
  return {};
}

huxerui::LayerId HxViewController::ShowToast(huxerui::StringVariant message, huxerui::ToastOptions options) const {
  return overlays_.ShowToast(std::move(message), options);
}

huxerui::LayerId HxViewController::ShowSnackBar(huxerui::StringVariant message,
                                                huxerui::SnackBarOptions options) const {
  return overlays_.ShowSnackBar(std::move(message), options);
}

huxerui::LayerId HxViewController::ShowSnackBar(huxerui::StringVariant message, huxerui::StringVariant action,
                                                std::function<void()> on_action,
                                                huxerui::SnackBarOptions options) const {
  return overlays_.ShowSnackBar(std::move(message), std::move(action), std::move(on_action), options);
}

huxerui::LayerId HxViewController::ShowAlert(huxerui::StringVariant title, huxerui::StringVariant message,
                                             huxerui::StringVariant positive, std::function<void()> on_positive,
                                             std::optional<huxerui::StringVariant> negative,
                                             std::function<void()> on_negative, huxerui::DialogOptions options) const {
  return overlays_.ShowAlert(std::move(title), std::move(message), std::move(positive), std::move(on_positive),
                             std::move(negative), std::move(on_negative), std::move(options));
}

huxerui::LayerId HxViewController::PresentDialog(HxRef<HxViewController> controller,
                                                 HxDialogPresentationOptions options) const {
  return overlays_.PresentDialog(std::move(controller), std::move(options));
}

huxerui::LayerId HxViewController::PresentDialog(HxRef<HxView> content, HxDialogPresentationOptions options) const {
  return overlays_.PresentDialog(std::move(content), std::move(options));
}

huxerui::LayerId HxViewController::PresentBottomSheet(HxRef<HxViewController> controller,
                                                      huxerui::BottomSheetOptions options) const {
  return overlays_.PresentBottomSheet(std::move(controller), std::move(options));
}

huxerui::LayerId HxViewController::PresentBottomSheet(HxRef<HxView> content,
                                                      huxerui::BottomSheetOptions options) const {
  return overlays_.PresentBottomSheet(std::move(content), std::move(options));
}

huxerui::LayerId HxViewController::Present(HxRef<HxViewController> controller, HxModalStyle style) const {
  if (style == HxModalStyle::BottomSheet) {
    return PresentBottomSheet(std::move(controller));
  }
  return PresentDialog(std::move(controller));
}

huxerui::LayerId HxViewController::ShowPopup(const HxRef<HxView>& anchor, HxRef<HxView> content,
                                             huxerui::PopupOptions options) const {
  return overlays_.ShowPopup(anchor, std::move(content), std::move(options));
}

huxerui::LayerId HxViewController::ShowPopupAt(huxerui::Point point, HxRef<HxView> content,
                                               huxerui::PopupOptions options) const {
  return overlays_.ShowPopupAt(point, std::move(content), std::move(options));
}

huxerui::LayerId HxViewController::ShowMenu(const HxRef<HxView>& anchor, std::vector<huxerui::MenuEntry> entries,
                                            huxerui::MenuOptions options) const {
  return overlays_.ShowMenu(anchor, std::move(entries), std::move(options));
}

huxerui::LayerId HxViewController::ShowMenuAt(huxerui::Point point, std::vector<huxerui::MenuEntry> entries,
                                              huxerui::MenuOptions options) const {
  return overlays_.ShowMenuAt(point, std::move(entries), std::move(options));
}

bool HxViewController::DismissOverlay(huxerui::LayerId id) const {
  return overlays_.Dismiss(id);
}

bool HxViewController::Dismiss() {
  if (!dismiss_action_) {
    return false;
  }
  return dismiss_action_();
}

huxerui::View HxViewController::AsView() {
  return AsViewInternal(true);
}

void HxViewController::SetView(HxRef<HxView> view) {
  if (!view) {
    throw std::invalid_argument("HuxerUI MVC HxViewController::SetView() requires a non-null HxView");
  }
  if (view_ == view) {
    return;
  }
  view_ = std::move(view);
  InvalidateController();
}

void HxViewController::LoadView() {
  SetView(HxMake<HxVStack>());
}

void HxViewController::OnVisibilityChanged(bool visible) {
  auto snapshot = children_;
  for (const auto& child : snapshot) {
    if (child) {
      child->SetParentVisible(visible);
    }
  }
}

void HxViewController::SetChildVisible(const HxRef<HxViewController>& child, bool visible) {
  if (child) {
    child->SetParentVisible(visible);
  }
}

[[huxerui::composable]]
huxerui::View RenderHxViewControllerScope(HxWeak<HxViewController> weak_self, bool include_page_transition) {
  const std::uint64_t mount_token = huxerui::UseState(NextControllerMountToken()).Get();
  huxerui::TaskScope task_scope = huxerui::UseTaskScope();
  huxerui::ToastHandle toast = huxerui::UseToast();
  huxerui::SnackBarHandle snack_bar = huxerui::UseSnackBar();
  huxerui::DialogHandle dialog = huxerui::UseDialog();
  huxerui::BottomSheetHandle bottom_sheet = huxerui::UseBottomSheet();
  huxerui::PopupHandle popup = huxerui::UsePopup();
  huxerui::MenuHandle menu = huxerui::UseMenu();
  auto self = weak_self.lock();
  if (!self) {
    return {};
  }
  self->overlays_.AttachHandles(std::move(toast), std::move(snack_bar), std::move(dialog),
                                std::move(bottom_sheet), std::move(popup), std::move(menu));
  return self->Compose(mount_token, std::move(task_scope), include_page_transition);
}

huxerui::View HxViewController::AsViewInternal(bool include_page_transition) {
  HxWeak<HxViewController> weak_self = WeakFromThis<HxViewController>();
  if (weak_self.expired()) {
    throw std::logic_error("HuxerUI MVC HxViewController::AsView() requires an HxMake-owned controller");
  }
  return RenderHxViewControllerScope(std::move(weak_self), include_page_transition).Key(id_);
}

huxerui::View HxViewController::Compose(std::uint64_t mount_token, huxerui::TaskScope task_scope,
                                        bool include_page_transition) {
  EnsureViewLoaded();

  if (active_mount_token_ != mount_token || !revision_.IsValid()) {
    active_mount_token_ = mount_token;
    revision_ = huxerui::State<std::uint64_t>{0};
  }
  (void)revision_.Get();

  huxerui::Lifecycle(
      [weak_self = WeakFromThis<HxViewController>(), mount_token, task_scope = std::move(task_scope)]() {
        auto self = weak_self.lock();
        if (self) {
          self->HandleDidMount(mount_token, task_scope);
        }
        return [self = std::move(self), mount_token]() mutable {
          if (self) {
            self->HandleWillUnmount(mount_token);
            self.reset();
          }
        };
      },
      mount_token
  );

  huxerui::View content = view_ ? view_->AsView() : huxerui::View{};
  if (include_page_transition && page_transition_ && content) {
    content = std::move(content).With(*page_transition_);
  }
  return content;
}

void HxViewController::EnsureViewLoaded() {
  if (view_loaded_ || loading_view_) {
    return;
  }
  loading_view_ = true;
  try {
    if (!view_) {
      LoadView();
    }
    if (!view_) {
      view_ = HxMake<HxVStack>();
    }
    view_loaded_ = true;
    loading_view_ = false;
  } catch (...) {
    loading_view_ = false;
    throw;
  }
  ViewDidLoad();
}

void HxViewController::SetParentVisible(bool parent_visible) {
  if (parent_visible_ == parent_visible) {
    return;
  }
  parent_visible_ = parent_visible;
  UpdateEffectiveVisibility();
}

void HxViewController::UpdateEffectiveVisibility() {
  const bool next_visible = mounted_ && parent_visible_;
  if (visible_ == next_visible) {
    return;
  }
  visible_ = next_visible;
  if (visible_) {
    tasks_.SetVisible(true);
    ViewDidAppear();
    OnVisibilityChanged(true);
  } else {
    tasks_.SetVisible(false);
    OnVisibilityChanged(false);
    ViewDidDisappear();
  }
}

void HxViewController::HandleDidMount(std::uint64_t mount_token, huxerui::TaskScope task_scope) {
  if (active_mount_token_ != mount_token) {
    return;
  }
  mounted_ = true;
  const bool next_visible = mounted_ && parent_visible_;
  tasks_.AttachScope(std::move(task_scope), next_visible);
  UpdateEffectiveVisibility();
}

void HxViewController::HandleWillUnmount(std::uint64_t mount_token) {
  if (active_mount_token_ != mount_token) {
    return;
  }
  mounted_ = false;
  UpdateEffectiveVisibility();
  tasks_.DetachScope();
  overlays_.Reset();
  dismiss_action_ = {};
  active_mount_token_ = 0;
  revision_ = huxerui::State<std::uint64_t>{};
  nav_item_revision_ = huxerui::State<std::uint64_t>{};
  ViewDidUnload();
}

bool HxViewController::IsAncestorControllerOf(const HxViewController& candidate) const noexcept {
  const HxViewController* current = &candidate;
  while (current != nullptr) {
    auto alive = current->parent_token_.lock();
    if (!alive || !*alive || current->parent_raw_ == nullptr) {
      return false;
    }
    if (current->parent_raw_ == this) {
      return true;
    }
    current = current->parent_raw_;
  }
  return false;
}

void HxViewController::InvalidateController() {
  if (revision_.IsValid()) {
    ++revision_;
  }
}

void HxViewController::NotifyNavigationItemChanged() {
  if (nav_item_revision_.IsValid()) {
    ++nav_item_revision_;
  }
}

void HxViewController::SetDismissAction(std::function<bool()> action) {
  dismiss_action_ = std::move(action);
}

} // namespace huxerui::mvc
