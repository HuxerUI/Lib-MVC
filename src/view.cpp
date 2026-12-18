#include <huxerui/mvc/view.h>

#include <atomic>
#include <stdexcept>

#include <huxerui/lifecycle.h>

namespace huxerui::mvc {

namespace {

std::uint64_t NextViewId() noexcept {
  static std::atomic<std::uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

std::uint64_t NextMountToken() noexcept {
  static std::atomic<std::uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

} // namespace

HxView::HxView() : id_(NextViewId()) {}

HxWeak<HxView> HxView::Parent() const noexcept {
  auto alive = parent_token_.lock();
  if (!alive || !*alive || parent_raw_ == nullptr) {
    return {};
  }
  return parent_raw_->WeakFromThis<HxView>();
}

bool HxView::HasParent() const noexcept {
  auto alive = parent_token_.lock();
  return alive && *alive && parent_raw_ != nullptr;
}

void HxView::RemoveFromParent() {
  auto alive = parent_token_.lock();
  if (!alive || !*alive || parent_raw_ == nullptr) {
    parent_raw_ = nullptr;
    parent_token_.reset();
    return;
  }
  HxView* parent = parent_raw_;
  auto self = WeakFromThis<HxView>().lock();
  if (!self) {
    parent_raw_ = nullptr;
    parent_token_.reset();
    return;
  }
  parent->DetachOwnedChild(self);
}

void HxView::SetVisibility(HxVisibility visibility) {
  if (visibility_ == visibility) {
    return;
  }
  const bool collapsed_changed =
      (visibility_ == HxVisibility::Collapsed) != (visibility == HxVisibility::Collapsed);
  visibility_ = visibility;
  if (collapsed_changed) {
    InvalidateParent();
  }
  Invalidate();
}

void HxView::SetEnabled(bool enabled) {
  if (enabled_ == enabled) {
    return;
  }
  enabled_ = enabled;
  Invalidate();
}

void HxView::SetFocusable(std::optional<bool> focusable) {
  if (focusable_ == focusable) {
    return;
  }
  focusable_ = focusable;
  Invalidate();
}

void HxView::SetOpacity(std::optional<float> opacity) {
  if (opacity_ == opacity) {
    return;
  }
  opacity_ = opacity;
  Invalidate();
}

void HxView::SetPadding(std::optional<huxerui::EdgeInsets> insets) {
  if (padding_ == insets) {
    return;
  }
  padding_ = insets;
  Invalidate();
}

void HxView::SetFrame(std::optional<huxerui::Frame> frame) {
  if (frame_ == frame) {
    return;
  }
  frame_ = frame;
  Invalidate();
}

void HxView::SetGrow(std::optional<float> factor) {
  if (grow_ == factor) {
    return;
  }
  grow_ = factor;
  Invalidate();
}

void HxView::SetLayoutPriority(std::optional<float> priority) {
  if (layout_priority_ == priority) {
    return;
  }
  layout_priority_ = priority;
  Invalidate();
}

void HxView::SetBackground(std::optional<huxerui::VisualFill> fill) {
  if (background_ == fill) {
    return;
  }
  background_ = std::move(fill);
  Invalidate();
}

void HxView::SetBorder(std::optional<huxerui::Border> border) {
  if (border_ == border) {
    return;
  }
  border_ = border;
  Invalidate();
}

void HxView::SetCornerRadius(std::optional<huxerui::CornerRadii> radii) {
  if (corner_radius_ == radii) {
    return;
  }
  corner_radius_ = radii;
  Invalidate();
}

void HxView::SetShadow(std::optional<huxerui::Shadow> shadow) {
  if (shadow_ == shadow) {
    return;
  }
  shadow_ = shadow;
  Invalidate();
}

void HxView::SetClipChildren(bool clip) {
  if (clip_children_ == clip) {
    return;
  }
  clip_children_ = clip;
  Invalidate();
}

void HxView::SetTooltip(std::optional<huxerui::StringVariant> message) {
  if (tooltip_ == message) {
    return;
  }
  tooltip_ = std::move(message);
  Invalidate();
}

void HxView::SetPointerCursor(std::optional<huxerui::PointerCursorKind> cursor) {
  if (pointer_cursor_ == cursor) {
    return;
  }
  pointer_cursor_ = cursor;
  Invalidate();
}

void HxView::SetSemantics(std::optional<huxerui::Semantics> semantics) {
  if (semantics_ == semantics) {
    return;
  }
  semantics_ = std::move(semantics);
  Invalidate();
}

void HxView::SetOnClick(std::function<void()> handler) {
  on_click_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnFocusChanged(std::function<void(bool)> handler) {
  on_focus_changed_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnKeyDown(std::function<bool(const huxerui::KeyEvent&)> handler) {
  on_key_down_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnKeyUp(std::function<bool(const huxerui::KeyEvent&)> handler) {
  on_key_up_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnKeyIntercept(std::function<bool(const huxerui::KeyEvent&)> handler) {
  on_key_intercept_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnHover(std::function<void(const huxerui::HoverEvent&)> handler) {
  on_hover_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnPointer(std::function<void(const huxerui::PointerEvent&)> handler) {
  on_pointer_ = std::move(handler);
  Invalidate();
}

void HxView::SetOnContextMenuRequested(std::function<void(huxerui::Point)> handler) {
  on_context_menu_requested_ = std::move(handler);
  Invalidate();
}

void HxView::ClearModifiers() {
  if (custom_modifiers_.empty()) {
    return;
  }
  custom_modifiers_.clear();
  Invalidate();
}

void HxView::ClearEventHandlers() {
  if (custom_events_.empty()) {
    return;
  }
  custom_events_.clear();
  Invalidate();
}

bool HxView::RequestFocus(bool focus_visible) {
  if (mounted_ && view_handle_) {
    pending_focus_ = false;
    return view_handle_->RequestFocus(focus_visible);
  }
  pending_focus_ = true;
  pending_focus_visible_ = focus_visible;
  return false;
}

[[huxerui::composable]]
huxerui::View RenderHxViewScope(HxWeak<HxView> weak_self) {
  const std::uint64_t mount_token = huxerui::UseState(NextMountToken()).Get();
  huxerui::ViewHandle handle = huxerui::UseViewHandle();
  auto self = weak_self.lock();
  if (!self) {
    return {};
  }
  return self->Compose(mount_token, std::move(handle));
}

huxerui::View HxView::AsView() {
  HxWeak<HxView> weak_self = WeakFromThis<HxView>();
  if (weak_self.expired()) {
    throw std::logic_error("HuxerUI MVC HxView::AsView() requires an HxMake-owned view");
  }
  return RenderHxViewScope(std::move(weak_self)).Key(id_);
}

bool HxView::DetachOwnedChild(const HxRef<HxView>&) {
  return false;
}

void HxView::AttachChildOwnership(const HxRef<HxView>& child) {
  if (!child) {
    throw std::invalid_argument("HuxerUI MVC child view must not be null");
  }
  if (child.get() == this || child->IsAncestorOf(*this)) {
    throw std::logic_error("HuxerUI MVC view hierarchy cannot contain a cycle");
  }
  if (child->HasParent()) {
    throw std::logic_error(
        "HuxerUI MVC child view already belongs to a parent; call RemoveFromParent() before reattaching"
    );
  }
  child->parent_raw_ = this;
  child->parent_token_ = detail::GetObjectLivenessToken(*this);
}

void HxView::ClearChildOwnership(const HxRef<HxView>& child) noexcept {
  if (!child) {
    return;
  }
  if (child->parent_raw_ == this) {
    child->parent_raw_ = nullptr;
    child->parent_token_.reset();
  }
}

void HxView::Invalidate() {
  if (revision_.IsValid()) {
    ++revision_;
  }
}

void HxView::InvalidateParent() {
  auto alive = parent_token_.lock();
  if (alive && *alive && parent_raw_ != nullptr) {
    parent_raw_->Invalidate();
  }
}

huxerui::View HxView::Compose(std::uint64_t mount_token, huxerui::ViewHandle handle) {
  ++compose_count_;
  if (active_mount_token_ != mount_token || !revision_.IsValid()) {
    active_mount_token_ = mount_token;
    revision_ = huxerui::State<std::uint64_t>{0};
  }
  (void)revision_.Get();

  view_handle_ = handle;

  huxerui::Lifecycle(
      [weak_self = WeakFromThis<HxView>(), mount_token]() {
        auto self = weak_self.lock();
        if (self) {
          self->HandleDidMount(mount_token);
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

  if (visibility_ == HxVisibility::Collapsed) {
    return {};
  }

  huxerui::View view = BuildView();
  if (!view) {
    return view;
  }

  view = std::move(view).With(handle);
  if (padding_) {
    view = std::move(view).With(huxerui::Padding(*padding_));
  }
  if (frame_) {
    view = std::move(view).With(*frame_);
  }
  if (grow_) {
    view = std::move(view).With(huxerui::Grow{*grow_});
  }
  if (layout_priority_) {
    view = std::move(view).With(huxerui::LayoutPriority{*layout_priority_});
  }
  if (background_) {
    view = std::move(view).With(huxerui::Background{*background_});
  }
  if (border_) {
    view = std::move(view).With(*border_);
  }
  if (corner_radius_) {
    view = std::move(view).With(huxerui::CornerRadius(*corner_radius_));
  }
  if (shadow_) {
    view = std::move(view).With(*shadow_);
  }
  if (clip_children_) {
    view = std::move(view).With(huxerui::ClipChildren{});
  }
  if (!enabled_ || visibility_ != HxVisibility::Visible) {
    view = std::move(view).With(huxerui::Enabled{false});
  }
  if (visibility_ == HxVisibility::Hidden) {
    view = std::move(view).With(huxerui::Opacity{0.0F});
  } else if (opacity_) {
    view = std::move(view).With(huxerui::Opacity{*opacity_});
  }
  if (focusable_) {
    view = std::move(view).With(huxerui::Focusable{*focusable_});
  }
  if (tooltip_) {
    view = std::move(view).With(huxerui::Tooltip(*tooltip_));
  }
  if (pointer_cursor_) {
    view = std::move(view).With(huxerui::PointerCursor(*pointer_cursor_));
  }
  if (semantics_) {
    view = std::move(view).With(*semantics_);
  }
  for (const auto& apply : custom_modifiers_) {
    view = apply(std::move(view));
  }

  if (on_click_) {
    view = std::move(view).OnClick(on_click_);
  }
  if (on_focus_changed_) {
    view = std::move(view).On<huxerui::ViewEvents::FocusChanged>(on_focus_changed_);
  }
  if (on_key_down_) {
    view = std::move(view).On<huxerui::ViewEvents::KeyDown>(on_key_down_);
  }
  if (on_key_up_) {
    view = std::move(view).On<huxerui::ViewEvents::KeyUp>(on_key_up_);
  }
  if (on_key_intercept_) {
    view = std::move(view).On<huxerui::ViewEvents::KeyIntercept>(on_key_intercept_);
  }
  if (on_hover_) {
    view = std::move(view).On<huxerui::ViewEvents::Hover>(on_hover_);
  }
  if (on_pointer_) {
    view = std::move(view).On<huxerui::ViewEvents::Pointer>(on_pointer_);
  }
  if (on_context_menu_requested_) {
    view = std::move(view).On<huxerui::ViewEvents::ContextMenuRequested>(on_context_menu_requested_);
  }
  for (const auto& apply : custom_events_) {
    view = apply(std::move(view));
  }

  return view;
}

void HxView::HandleDidMount(std::uint64_t mount_token) {
  if (active_mount_token_ != mount_token) {
    return;
  }
  mounted_ = true;
  if (pending_focus_ && view_handle_) {
    const bool focus_visible = pending_focus_visible_;
    pending_focus_ = false;
    view_handle_->RequestFocus(focus_visible);
  }
  OnDidMount();
}

void HxView::HandleWillUnmount(std::uint64_t mount_token) {
  if (active_mount_token_ != mount_token) {
    return;
  }
  OnWillUnmount();
  mounted_ = false;
  active_mount_token_ = 0;
  revision_ = huxerui::State<std::uint64_t>{};
  view_handle_.reset();
}

bool HxView::IsAncestorOf(const HxView& candidate) const noexcept {
  const HxView* current = &candidate;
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

} // namespace huxerui::mvc
