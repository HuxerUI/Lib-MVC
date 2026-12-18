#include <huxerui/mvc/layouts.h>

#include <algorithm>
#include <stdexcept>

namespace huxerui::mvc {

HxVStack::HxVStack(float spacing) : spacing_(spacing) {}

void HxVStack::SetSpacing(float spacing) {
  if (spacing_ == spacing) {
    return;
  }
  spacing_ = spacing;
  Invalidate();
}

void HxVStack::SetMainAlignment(huxerui::MainAxisAlignment alignment) {
  if (main_alignment_ == alignment) {
    return;
  }
  main_alignment_ = alignment;
  Invalidate();
}

void HxVStack::SetCrossAlignment(huxerui::CrossAxisAlignment alignment) {
  if (cross_alignment_ == alignment) {
    return;
  }
  cross_alignment_ = alignment;
  Invalidate();
}

huxerui::View HxVStack::BuildView() {
  return huxerui::Column(BuildChildViews())
      .With(huxerui::Spacing{spacing_}, huxerui::MainAlign{main_alignment_}, huxerui::CrossAlign{cross_alignment_});
}

HxHStack::HxHStack(float spacing) : spacing_(spacing) {}

void HxHStack::SetSpacing(float spacing) {
  if (spacing_ == spacing) {
    return;
  }
  spacing_ = spacing;
  Invalidate();
}

void HxHStack::SetMainAlignment(huxerui::MainAxisAlignment alignment) {
  if (main_alignment_ == alignment) {
    return;
  }
  main_alignment_ = alignment;
  Invalidate();
}

void HxHStack::SetCrossAlignment(huxerui::CrossAxisAlignment alignment) {
  if (cross_alignment_ == alignment) {
    return;
  }
  cross_alignment_ = alignment;
  Invalidate();
}

huxerui::View HxHStack::BuildView() {
  return huxerui::Row(BuildChildViews())
      .With(huxerui::Spacing{spacing_}, huxerui::MainAlign{main_alignment_}, huxerui::CrossAlign{cross_alignment_});
}

HxZStack::HxZStack(huxerui::HorizontalAlignment horizontal, huxerui::VerticalAlignment vertical)
    : horizontal_alignment_(horizontal), vertical_alignment_(vertical) {}

void HxZStack::SetAlignment(huxerui::HorizontalAlignment horizontal, huxerui::VerticalAlignment vertical) {
  if (horizontal_alignment_ == horizontal && vertical_alignment_ == vertical) {
    return;
  }
  horizontal_alignment_ = horizontal;
  vertical_alignment_ = vertical;
  Invalidate();
}

huxerui::View HxZStack::BuildView() {
  return huxerui::Stack(BuildChildViews()).With(huxerui::Align{horizontal_alignment_, vertical_alignment_});
}

HxFlowView::HxFlowView(float spacing) : spacing_(spacing) {}

void HxFlowView::SetSpacing(float spacing) {
  if (spacing_ == spacing) {
    return;
  }
  spacing_ = spacing;
  Invalidate();
}

void HxFlowView::SetMainAlignment(huxerui::MainAxisAlignment alignment) {
  if (main_alignment_ == alignment) {
    return;
  }
  main_alignment_ = alignment;
  Invalidate();
}

void HxFlowView::SetCrossAlignment(huxerui::CrossAxisAlignment alignment) {
  if (cross_alignment_ == alignment) {
    return;
  }
  cross_alignment_ = alignment;
  Invalidate();
}

huxerui::View HxFlowView::BuildView() {
  return huxerui::Flow(BuildChildViews())
      .With(huxerui::Spacing{spacing_}, huxerui::MainAlign{main_alignment_}, huxerui::CrossAlign{cross_alignment_});
}

HxSplitView::HxSplitView(huxerui::Axis orientation) : orientation_(orientation) {}

void HxSplitView::SetOrientation(huxerui::Axis orientation) {
  if (orientation_ == orientation) {
    return;
  }
  orientation_ = orientation;
  Invalidate();
}

void HxSplitView::AddPane(HxRef<HxView> child, HxSplitPaneConfig config) {
  const std::size_t index = ChildCount();
  Add(std::move(child));
  pane_configs_[index] = config;
  Invalidate();
}

void HxSplitView::SetPaneConfig(std::size_t index, HxSplitPaneConfig config) {
  if (index >= pane_configs_.size()) {
    throw std::out_of_range("HuxerUI MVC split pane index is out of range");
  }
  if (pane_configs_[index] == config) {
    return;
  }
  pane_configs_[index] = config;
  Invalidate();
}

const HxSplitPaneConfig& HxSplitView::PaneConfig(std::size_t index) const {
  if (index >= pane_configs_.size()) {
    throw std::out_of_range("HuxerUI MVC split pane index is out of range");
  }
  return pane_configs_[index];
}

void HxSplitView::SetOnSplitChanged(std::function<void()> handler) {
  on_split_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxSplitView::BuildView() {
  const auto& children = Children();
  std::vector<huxerui::View> panes;
  std::vector<std::size_t> visible_indices;
  panes.reserve(children.size());
  visible_indices.reserve(children.size());

  for (std::size_t index = 0; index < children.size(); ++index) {
    const auto& child = children[index];
    if (!child || child->Visibility() == HxVisibility::Collapsed) {
      continue;
    }
    const HxSplitPaneConfig& config = pane_configs_[index];
    panes.push_back(child->AsView().With(config.frame, config.grow));
    visible_indices.push_back(index);
  }

  HxWeak<HxSplitView> weak_self = WeakFromThis<HxSplitView>();
  return huxerui::SplitLayout(std::move(panes))
      .Orientation(orientation_)
      .OnChanged([weak_self, visible_indices = std::move(visible_indices)](std::vector<huxerui::SplitChange> changes) {
        auto self = weak_self.lock();
        if (!self) {
          return;
        }
        bool modified = false;
        for (const auto& change : changes) {
          if (change.index >= visible_indices.size()) {
            continue;
          }
          const std::size_t child_index = visible_indices[change.index];
          if (child_index >= self->pane_configs_.size()) {
            continue;
          }
          HxSplitPaneConfig next{change.frame, change.grow};
          if (self->pane_configs_[child_index] != next) {
            self->pane_configs_[child_index] = next;
            modified = true;
          }
        }
        if (modified) {
          self->Invalidate();
          if (self->on_split_changed_) {
            self->on_split_changed_();
          }
        }
      });
}

void HxSplitView::OnChildInserted(std::size_t index, const HxRef<HxView>& child) {
  HxSplitPaneConfig initial{};
  if (child && child->Frame()) {
    initial.frame = *child->Frame();
  }
  if (child && child->Grow()) {
    initial.grow = huxerui::Grow{*child->Grow()};
  }
  pane_configs_.insert(pane_configs_.begin() + static_cast<std::ptrdiff_t>(index), initial);
}

void HxSplitView::OnChildRemoved(std::size_t index, const HxRef<HxView>&) {
  if (index < pane_configs_.size()) {
    pane_configs_.erase(pane_configs_.begin() + static_cast<std::ptrdiff_t>(index));
  }
}

void HxSplitView::OnChildMoved(std::size_t from, std::size_t to) {
  if (from >= pane_configs_.size() || to >= pane_configs_.size() || from == to) {
    return;
  }
  const auto begin = pane_configs_.begin();
  const auto source = begin + static_cast<std::ptrdiff_t>(from);
  const auto destination = begin + static_cast<std::ptrdiff_t>(to);
  if (from < to) {
    std::rotate(source, source + 1, destination + 1);
  } else {
    std::rotate(destination, source, source + 1);
  }
}

void HxSplitView::OnChildrenCleared() {
  pane_configs_.clear();
}

HxScrollView::HxScrollView(huxerui::Axis axis, HxRef<HxView> content) : axis_(axis) {
  if (content) {
    SetContent(std::move(content));
  }
}

HxScrollView::~HxScrollView() {
  if (content_) {
    ClearChildOwnership(content_);
    content_.reset();
  }
}

void HxScrollView::SetContent(HxRef<HxView> content) {
  if (content_ == content) {
    return;
  }
  if (content) {
    AttachChildOwnership(content);
  }
  if (content_) {
    ClearChildOwnership(content_);
  }
  content_ = std::move(content);
  Invalidate();
}

void HxScrollView::SetAxis(huxerui::Axis axis) {
  if (!both_axes_ && axis_ == axis) {
    return;
  }
  axis_ = axis;
  both_axes_ = false;
  Invalidate();
}

void HxScrollView::SetScrollBothAxes(bool both_axes) {
  if (both_axes_ == both_axes) {
    return;
  }
  both_axes_ = both_axes;
  Invalidate();
}

void HxScrollView::SetFillViewport(bool fill_viewport) {
  if (fill_viewport_ == fill_viewport) {
    return;
  }
  fill_viewport_ = fill_viewport;
  Invalidate();
}

void HxScrollView::SetShowsScrollBar(bool show) {
  if (shows_scroll_bar_ == show) {
    return;
  }
  shows_scroll_bar_ = show;
  Invalidate();
}

void HxScrollView::SetScrollBarStyle(std::optional<huxerui::ScrollBarStyle> style) {
  if (scroll_bar_style_ == style) {
    return;
  }
  scroll_bar_style_ = style;
  Invalidate();
}

void HxScrollView::SetScrollPhysics(std::optional<huxerui::ScrollPhysics> physics) {
  if (scroll_physics_ == physics) {
    return;
  }
  scroll_physics_ = physics;
  Invalidate();
}

bool HxScrollView::ScrollTo(float offset) {
  return ScrollTo(both_axes_ ? huxerui::Axis::Vertical : axis_, offset);
}

bool HxScrollView::ScrollTo(huxerui::Axis axis, float offset) {
  if (auto* controller = ControllerFor(axis); controller != nullptr && controller->IsConnected()) {
    return controller->ScrollTo(offset);
  }
  if (both_axes_ && axis == huxerui::Axis::Horizontal) {
    pending_horizontal_offset_ = offset;
    last_horizontal_offset_ = offset;
  } else {
    pending_primary_offset_ = offset;
    last_primary_offset_ = offset;
  }
  return false;
}

bool HxScrollView::ScrollBy(float delta) {
  return ScrollBy(both_axes_ ? huxerui::Axis::Vertical : axis_, delta);
}

bool HxScrollView::ScrollBy(huxerui::Axis axis, float delta) {
  if (auto* controller = ControllerFor(axis); controller != nullptr && controller->IsConnected()) {
    return controller->ScrollBy(delta);
  }
  if (both_axes_ && axis == huxerui::Axis::Horizontal) {
    const float next = pending_horizontal_offset_.value_or(last_horizontal_offset_) + delta;
    pending_horizontal_offset_ = next;
    last_horizontal_offset_ = next;
  } else {
    const float next = pending_primary_offset_.value_or(last_primary_offset_) + delta;
    pending_primary_offset_ = next;
    last_primary_offset_ = next;
  }
  return false;
}

huxerui::ScrollMetrics HxScrollView::Metrics() const {
  return Metrics(both_axes_ ? huxerui::Axis::Vertical : axis_);
}

huxerui::ScrollMetrics HxScrollView::Metrics(huxerui::Axis axis) const {
  if (const auto* controller = ControllerFor(axis); controller != nullptr && controller->IsConnected()) {
    return controller->Metrics();
  }
  const bool horizontal = both_axes_ ? (axis == huxerui::Axis::Horizontal) : (axis_ == huxerui::Axis::Horizontal);
  return huxerui::ScrollMetrics{
      .axis = horizontal ? huxerui::Axis::Horizontal : huxerui::Axis::Vertical,
      .offset = (both_axes_ && axis == huxerui::Axis::Horizontal)
                    ? pending_horizontal_offset_.value_or(last_horizontal_offset_)
                    : pending_primary_offset_.value_or(last_primary_offset_),
  };
}

float HxScrollView::Offset() const {
  return Metrics().offset;
}

float HxScrollView::Offset(huxerui::Axis axis) const {
  return Metrics(axis).offset;
}

huxerui::View HxScrollView::BuildView() {
  if (!primary_controller_) {
    primary_controller_.emplace(pending_primary_offset_.value_or(last_primary_offset_));
  }
  huxerui::ScrollController primary = *primary_controller_;

  huxerui::View child_view = (content_ && content_->Visibility() != HxVisibility::Collapsed)
                                 ? content_->AsView()
                                 : huxerui::View{};
  huxerui::ScrollView scroll(std::move(child_view));
  if (both_axes_) {
    if (!secondary_horizontal_controller_) {
      secondary_horizontal_controller_.emplace(pending_horizontal_offset_.value_or(last_horizontal_offset_));
    }
    scroll = std::move(scroll)
                 .ScrollBothAxes()
                 .Controller(huxerui::Axis::Vertical, primary)
                 .Controller(huxerui::Axis::Horizontal, *secondary_horizontal_controller_);
  } else {
    secondary_horizontal_controller_.reset();
    scroll = std::move(scroll).ScrollAxis(axis_).Controller(primary);
  }
  if (fill_viewport_) {
    scroll = std::move(scroll).FillViewport();
  }
  if (shows_scroll_bar_) {
    scroll = std::move(scroll).With(huxerui::ScrollBar{scroll_bar_style_});
  }
  if (scroll_physics_) {
    scroll = std::move(scroll).With(*scroll_physics_);
  }
  return scroll;
}

void HxScrollView::OnDidMount() {
  if (pending_primary_offset_ && primary_controller_ && primary_controller_->IsConnected()) {
    const float offset = *pending_primary_offset_;
    pending_primary_offset_.reset();
    primary_controller_->ScrollTo(offset);
  }
  if (pending_horizontal_offset_ && secondary_horizontal_controller_ &&
      secondary_horizontal_controller_->IsConnected()) {
    const float offset = *pending_horizontal_offset_;
    pending_horizontal_offset_.reset();
    secondary_horizontal_controller_->ScrollTo(offset);
  }
}

void HxScrollView::OnWillUnmount() {
  if (primary_controller_ && primary_controller_->IsConnected()) {
    last_primary_offset_ = primary_controller_->Offset();
  }
  if (secondary_horizontal_controller_ && secondary_horizontal_controller_->IsConnected()) {
    last_horizontal_offset_ = secondary_horizontal_controller_->Offset();
  }
  primary_controller_.reset();
  secondary_horizontal_controller_.reset();
}

bool HxScrollView::DetachOwnedChild(const HxRef<HxView>& child) {
  if (!child || content_ != child) {
    return false;
  }
  ClearChildOwnership(content_);
  content_.reset();
  Invalidate();
  return true;
}

huxerui::ScrollController* HxScrollView::ControllerFor(huxerui::Axis axis) noexcept {
  if (both_axes_ && axis == huxerui::Axis::Horizontal) {
    return secondary_horizontal_controller_ ? &*secondary_horizontal_controller_ : nullptr;
  }
  return primary_controller_ ? &*primary_controller_ : nullptr;
}

const huxerui::ScrollController* HxScrollView::ControllerFor(huxerui::Axis axis) const noexcept {
  if (both_axes_ && axis == huxerui::Axis::Horizontal) {
    return secondary_horizontal_controller_ ? &*secondary_horizontal_controller_ : nullptr;
  }
  return primary_controller_ ? &*primary_controller_ : nullptr;
}

huxerui::View HxSpacer::BuildView() {
  return huxerui::Spacer();
}

HxDivider::HxDivider(huxerui::Axis axis) : axis_(axis) {}

void HxDivider::SetAxis(huxerui::Axis axis) {
  if (axis_ == axis) {
    return;
  }
  axis_ = axis;
  Invalidate();
}

huxerui::View HxDivider::BuildView() {
  return huxerui::Divider(axis_);
}

HxHostView::HxHostView(huxerui::View view) : static_view_(std::move(view)) {}

HxHostView::HxHostView(std::function<huxerui::View()> factory) : factory_(std::move(factory)) {}

void HxHostView::SetView(huxerui::View view) {
  factory_ = {};
  static_view_ = std::move(view);
  Invalidate();
}

void HxHostView::SetViewFactory(std::function<huxerui::View()> factory) {
  static_view_ = {};
  factory_ = std::move(factory);
  Invalidate();
}

void HxHostView::Refresh() {
  Invalidate();
}

huxerui::View HxHostView::BuildView() {
  if (factory_) {
    return factory_();
  }
  return static_view_;
}

} // namespace huxerui::mvc
