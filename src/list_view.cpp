#include <huxerui/mvc/list_view.h>

#include <cmath>
#include <stdexcept>

namespace huxerui::mvc {

HxListCell::~HxListCell() {
  if (content_) {
    ClearChildOwnership(content_);
    content_.reset();
  }
}

void HxListCell::SetContent(HxRef<HxView> content) {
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

huxerui::View HxListCell::BuildView() {
  if (!content_ || content_->Visibility() == HxVisibility::Collapsed) {
    return huxerui::Stack{};
  }
  return content_->AsView();
}

bool HxListCell::DetachOwnedChild(const HxRef<HxView>& child) {
  if (!child || content_ != child) {
    return false;
  }
  ClearChildOwnership(content_);
  content_.reset();
  Invalidate();
  return true;
}

HxLambdaListDataSource::HxLambdaListDataSource(Callbacks callbacks) : callbacks_(std::move(callbacks)) {
  if (!callbacks_.item_count || !callbacks_.create_cell || !callbacks_.bind_cell) {
    throw std::invalid_argument("HuxerUI MVC HxLambdaListDataSource requires item_count, create_cell, and bind_cell");
  }
}

std::size_t HxLambdaListDataSource::ItemCount() const {
  return callbacks_.item_count();
}

std::uint64_t HxLambdaListDataSource::ItemId(std::size_t index) const {
  return callbacks_.item_id ? callbacks_.item_id(index) : static_cast<std::uint64_t>(index);
}

std::uint64_t HxLambdaListDataSource::ViewType(std::size_t index) const {
  return callbacks_.view_type ? callbacks_.view_type(index) : 0;
}

HxRef<HxListCell> HxLambdaListDataSource::CreateCell(std::uint64_t view_type) {
  return callbacks_.create_cell(view_type);
}

void HxLambdaListDataSource::BindCell(HxListCell& cell, std::size_t index) {
  callbacks_.bind_cell(cell, index);
}

HxListView::CellLeaseGuard::~CellLeaseGuard() {
  if (auto list = owner.lock()) {
    list->ReleaseRowLease(source_generation, item_id, view_type, lease_token, cell);
  }
}

HxListView::HxListView(huxerui::Axis axis) : axis_(axis) {}

HxListView::~HxListView() {
  active_rows_.clear();
  recycle_pool_.clear();
}

void HxListView::SetDataSource(HxRef<HxListDataSource> data_source) {
  if (data_source_ == data_source) {
    return;
  }
  data_source_ = std::move(data_source);
  ++source_generation_;
  ++data_version_;
  active_rows_.clear();
  recycle_pool_.clear();
  Invalidate();
}

void HxListView::ReloadData() {
  ++data_version_;
  Invalidate();
}

void HxListView::ReloadItem(std::size_t index) {
  if (!data_source_) {
    return;
  }
  const std::size_t count = data_source_->ItemCount();
  if (index >= count) {
    return;
  }
  const std::uint64_t item_id = data_source_->ItemId(index);
  const auto found = active_rows_.find(item_id);
  if (found == active_rows_.end()) {
    return;
  }
  const std::uint64_t view_type = data_source_->ViewType(index);
  if (found->second.view_type != view_type) {
    ReloadData();
    return;
  }
  found->second.cell->bound_index_ = index;
  found->second.bound_data_version = data_version_;
  data_source_->BindCell(*found->second.cell, index);
}

void HxListView::SetAxis(huxerui::Axis axis) {
  if (axis_ == axis) {
    return;
  }
  axis_ = axis;
  Invalidate();
}

void HxListView::SetSpacing(float spacing) {
  if (spacing_ == spacing) {
    return;
  }
  spacing_ = spacing;
  Invalidate();
}

void HxListView::SetItemExtent(std::optional<float> extent) {
  if (extent.has_value() && (!std::isfinite(*extent) || *extent <= 0.0F)) {
    throw std::invalid_argument("HuxerUI MVC HxListView item extent must be finite and positive");
  }
  if (item_extent_ == extent) {
    return;
  }
  item_extent_ = extent;
  Invalidate();
}

void HxListView::SetEstimatedItemExtent(float extent) {
  if (!std::isfinite(extent) || extent <= 0.0F) {
    throw std::invalid_argument("HuxerUI MVC HxListView estimated item extent must be finite and positive");
  }
  if (estimated_item_extent_ == extent) {
    return;
  }
  estimated_item_extent_ = extent;
  Invalidate();
}

void HxListView::SetCacheExtent(float extent) {
  if (!std::isfinite(extent) || extent < 0.0F) {
    throw std::invalid_argument("HuxerUI MVC HxListView cache extent must be finite and non-negative");
  }
  if (cache_extent_ == extent) {
    return;
  }
  cache_extent_ = extent;
  Invalidate();
}

void HxListView::SetShowsScrollBar(bool show) {
  if (shows_scroll_bar_ == show) {
    return;
  }
  shows_scroll_bar_ = show;
  Invalidate();
}

void HxListView::SetScrollBarStyle(std::optional<huxerui::ScrollBarStyle> style) {
  if (scroll_bar_style_ == style) {
    return;
  }
  scroll_bar_style_ = style;
  Invalidate();
}

void HxListView::SetScrollPhysics(std::optional<huxerui::ScrollPhysics> physics) {
  if (scroll_physics_ == physics) {
    return;
  }
  scroll_physics_ = physics;
  Invalidate();
}

void HxListView::SetMaxPoolSizePerType(std::size_t max_cells) {
  max_pool_size_per_type_ = max_cells;
  for (auto& [type, bucket] : recycle_pool_) {
    if (bucket.size() > max_pool_size_per_type_) {
      bucket.resize(max_pool_size_per_type_);
    }
  }
}

bool HxListView::ScrollTo(float offset) {
  pending_item_scroll_.reset();
  if (controller_ && controller_->IsConnected()) {
    return controller_->ScrollTo(offset);
  }
  pending_offset_ = offset;
  last_known_offset_ = offset;
  return false;
}

bool HxListView::ScrollBy(float delta) {
  pending_item_scroll_.reset();
  if (controller_ && controller_->IsConnected()) {
    return controller_->ScrollBy(delta);
  }
  const float next = pending_offset_.value_or(last_known_offset_) + delta;
  pending_offset_ = next;
  last_known_offset_ = next;
  return false;
}

bool HxListView::ScrollToItem(std::size_t index, huxerui::ScrollAlignment alignment) {
  pending_offset_.reset();
  if (controller_ && controller_->IsConnected()) {
    return controller_->ScrollToItem(index, alignment);
  }
  pending_item_scroll_ = PendingItemScroll{index, alignment};
  return false;
}

huxerui::ScrollMetrics HxListView::Metrics() const {
  if (controller_ && controller_->IsConnected()) {
    return controller_->Metrics();
  }
  return huxerui::ScrollMetrics{
      .axis = axis_,
      .offset = pending_offset_.value_or(last_known_offset_),
  };
}

std::size_t HxListView::ActiveCellCount() const noexcept {
  return active_rows_.size();
}

std::size_t HxListView::PooledCellCount() const noexcept {
  std::size_t total = 0;
  for (const auto& [type, bucket] : recycle_pool_) {
    total += bucket.size();
  }
  return total;
}

huxerui::View HxListView::BuildView() {
  if (!controller_) {
    controller_.emplace(pending_offset_.value_or(last_known_offset_));
  }
  huxerui::ScrollController controller = *controller_;

  const std::size_t item_count = data_source_ ? data_source_->ItemCount() : 0;
  HxWeak<HxListView> weak_self = WeakFromThis<HxListView>();
  huxerui::VirtualList list(item_count, [weak_self](std::size_t index) -> huxerui::View {
    auto self = weak_self.lock();
    if (!self) {
      return huxerui::Stack{};
    }
    return self->RealizeRow(index);
  });

  list = std::move(list).ScrollAxis(axis_).CacheExtent(cache_extent_).Controller(controller);
  if (item_extent_) {
    list = std::move(list).ItemExtent(*item_extent_);
  } else {
    list = std::move(list).EstimatedItemExtent(estimated_item_extent_);
  }
  list = std::move(list).With(huxerui::Spacing{spacing_});
  if (shows_scroll_bar_) {
    list = std::move(list).With(huxerui::ScrollBar{scroll_bar_style_});
  }
  if (scroll_physics_) {
    list = std::move(list).With(*scroll_physics_);
  }
  return list;
}

void HxListView::OnDidMount() {
  if (pending_item_scroll_ && controller_ && controller_->IsConnected()) {
    const PendingItemScroll request = *pending_item_scroll_;
    pending_item_scroll_.reset();
    controller_->ScrollToItem(request.index, request.alignment);
  } else if (pending_offset_ && controller_ && controller_->IsConnected()) {
    const float offset = *pending_offset_;
    pending_offset_.reset();
    controller_->ScrollTo(offset);
  }
}

void HxListView::OnWillUnmount() {
  if (controller_ && controller_->IsConnected()) {
    last_known_offset_ = controller_->Offset();
  }
  controller_.reset();
}

huxerui::View HxListView::RealizeRow(std::size_t index) {
  if (!data_source_) {
    return huxerui::Stack{};
  }
  const std::uint64_t item_id = data_source_->ItemId(index);
  const std::uint64_t view_type = data_source_->ViewType(index);
  const std::uint64_t lease_token = next_lease_token_++;

  HxRef<HxListCell> cell;
  auto existing = active_rows_.find(item_id);
  if (existing != active_rows_.end() && existing->second.view_type == view_type) {
    cell = existing->second.cell;
    existing->second.lease_token = lease_token;
    if (existing->second.bound_data_version != data_version_ || cell->bound_index_ != index) {
      cell->bound_index_ = index;
      existing->second.bound_data_version = data_version_;
      data_source_->BindCell(*cell, index);
    }
  } else {
    auto& pool_bucket = recycle_pool_[view_type];
    if (!pool_bucket.empty()) {
      cell = std::move(pool_bucket.back());
      pool_bucket.pop_back();
      ++reuse_hit_count_;
    } else {
      cell = data_source_->CreateCell(view_type);
      if (!cell) {
        throw std::logic_error("HuxerUI MVC HxListDataSource::CreateCell() must not return null");
      }
      ++created_cell_count_;
    }
    cell->view_type_ = view_type;
    cell->bound_index_ = index;
    data_source_->BindCell(*cell, index);

    active_rows_.insert_or_assign(
        item_id,
        ActiveRow{
            .item_id = item_id,
            .view_type = view_type,
            .lease_token = lease_token,
            .bound_data_version = data_version_,
            .cell = cell,
        }
    );
  }

  auto guard = std::make_shared<CellLeaseGuard>(
      WeakFromThis<HxListView>(), source_generation_, item_id, view_type, lease_token, cell
  );

  return huxerui::Scope([guard = std::move(guard)]() -> huxerui::View {
    return guard->cell->AsView();
  }).Key(item_id);
}

void HxListView::ReleaseRowLease(std::uint64_t source_generation, std::uint64_t item_id, std::uint64_t view_type,
                                 std::uint64_t lease_token, const HxRef<HxListCell>& cell) {
  if (source_generation != source_generation_ || !cell) {
    return;
  }
  const auto found = active_rows_.find(item_id);
  if (found == active_rows_.end() || found->second.lease_token != lease_token) {
    return;
  }
  active_rows_.erase(found);

  cell->PrepareForReuse();
  cell->bound_index_.reset();

  auto& pool_bucket = recycle_pool_[view_type];
  if (pool_bucket.size() < max_pool_size_per_type_) {
    pool_bucket.push_back(cell);
  }
}

} // namespace huxerui::mvc
