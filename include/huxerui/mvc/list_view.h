#pragma once

/// @file
/// @brief Virtualized imperative list view with DataSource and view-type cell recycling pool.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/list_view.h> and link HuxerUI::MVC. HxListView builds on HuxerUI Core
/// VirtualList and ScrollController, pooling evicted HxListCell instances by view_type so scrolling rebinds leaf
/// properties on recycled cells without reallocating view subtrees.

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <huxerui/geometry.h>
#include <huxerui/modifier.h>
#include <huxerui/scroll.h>
#include <huxerui/view.h>

#include <huxerui/mvc/view.h>

namespace huxerui::mvc {

class HxListView;

/// @brief Reusable row view managed by HxListView's view-type recycling pool.
///
/// Subclass HxListCell (or attach a content subtree via SetContent() / EmplaceContent()) to create reusable row
/// layouts whose child leaf views are updated in place inside HxListDataSource::BindCell().
class HxListCell : public HxView {
public:
  HxListCell() = default;
  ~HxListCell() override;

  /// @brief Replaces the content view displayed inside this cell.
  /// @param content Unattached content view, or null to clear.
  /// @throws std::logic_error If content already has a parent or would introduce a cycle.
  void SetContent(HxRef<HxView> content);

  /// @brief Constructs a content view via HxMake<T>(...) and assigns it to this cell.
  /// @tparam T Concrete view class derived from HxView.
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

  /// @brief Returns the current content view inside this cell, or null if unset.
  /// @return Strong reference to the cell content view.
  const HxRef<HxView>& Content() const noexcept {
    return content_;
  }

  /// @brief Returns the reuse pool view-type bucket assigned to this cell.
  /// @return View-type identifier supplied by HxListDataSource::ViewType().
  std::uint64_t ViewType() const noexcept {
    return view_type_;
  }

  /// @brief Returns the logical row index currently bound to this cell, or std::nullopt while pooled.
  /// @return Optional zero-based row index.
  std::optional<std::size_t> BoundIndex() const noexcept {
    return bound_index_;
  }

  /// @brief Hook invoked when an evicted cell is returned to the reuse pool before being bound to another row.
  ///
  /// Override to reset transient visual state or cancel per-row temporary animations.
  virtual void PrepareForReuse() {}

protected:
  huxerui::View BuildView() override;
  bool DetachOwnedChild(const HxRef<HxView>& child) override;

private:
  HxRef<HxView> content_;
  std::uint64_t view_type_ = 0;
  std::optional<std::size_t> bound_index_;

  friend class HxListView;
};

/// @brief Data and cell recycling contract consumed by HxListView.
/// @code{.cpp}
/// class ContactDataSource final : public HxListDataSource {
/// public:
///   std::size_t ItemCount() const override { return contacts.size(); }
///   std::uint64_t ItemId(std::size_t index) const override { return contacts[index].id; }
///   HxRef<HxListCell> CreateCell(std::uint64_t) override { return HxMake<ContactCell>(); }
///   void BindCell(HxListCell& cell, std::size_t index) override {
///     static_cast<ContactCell&>(cell).SetName(contacts[index].name);
///   }
/// };
/// @endcode
class HxListDataSource {
public:
  virtual ~HxListDataSource() = default;

  /// @brief Returns the total number of logical rows in the list.
  /// @return Non-negative item count.
  virtual std::size_t ItemCount() const = 0;

  /// @brief Returns a stable unique identifier for the row at index.
  ///
  /// Defaults to the zero-based index. Override with a stable domain identifier when rows can insert, remove, or
  /// reorder so mounted state and measured extents follow the logical item.
  /// @param index Zero-based row index in [0, ItemCount()).
  /// @return Stable non-colliding item identifier.
  virtual std::uint64_t ItemId(std::size_t index) const {
    return static_cast<std::uint64_t>(index);
  }

  /// @brief Returns the reuse pool type bucket for the row at index.
  /// @param index Zero-based row index in [0, ItemCount()).
  /// @return View-type identifier selecting compatible cells in the recycling pool.
  virtual std::uint64_t ViewType(std::size_t index) const {
    (void)index;
    return 0;
  }

  /// @brief Allocates a fresh HxListCell when no recycled cell of view_type is available.
  /// @param view_type View-type bucket requested by HxListView.
  /// @return Non-null newly created HxListCell.
  virtual HxRef<HxListCell> CreateCell(std::uint64_t view_type) = 0;

  /// @brief Updates a newly created or recycled cell's leaf views to display the data at index.
  /// @param cell Active cell whose view_type matches ViewType(index).
  /// @param index Zero-based logical row index in [0, ItemCount()).
  virtual void BindCell(HxListCell& cell, std::size_t index) = 0;
};

/// @brief Function-backed HxListDataSource adapter for lightweight lists without writing a custom subclass.
class HxLambdaListDataSource final : public HxListDataSource {
public:
  /// @brief Callback suite supplying list metrics, cell creation, and cell binding.
  struct Callbacks {
    /// Required callback returning the current logical row count.
    std::function<std::size_t()> item_count;
    /// Optional callback returning a stable item identifier (defaults to index when empty).
    std::function<std::uint64_t(std::size_t)> item_id;
    /// Optional callback returning a cell view-type bucket (defaults to 0 when empty).
    std::function<std::uint64_t(std::size_t)> view_type;
    /// Required callback creating a fresh HxListCell for the given view_type.
    std::function<HxRef<HxListCell>(std::uint64_t)> create_cell;
    /// Required callback binding data at index into the supplied cell.
    std::function<void(HxListCell&, std::size_t)> bind_cell;
  };

  /// @brief Creates a lambda-backed data source from the supplied callbacks.
  /// @param callbacks Callback definitions; item_count, create_cell, and bind_cell must be non-empty.
  /// @throws std::invalid_argument If any required callback is empty.
  explicit HxLambdaListDataSource(Callbacks callbacks);

  std::size_t ItemCount() const override;
  std::uint64_t ItemId(std::size_t index) const override;
  std::uint64_t ViewType(std::size_t index) const override;
  HxRef<HxListCell> CreateCell(std::uint64_t view_type) override;
  void BindCell(HxListCell& cell, std::size_t index) override;

private:
  Callbacks callbacks_;
};

/// @brief Virtualized linear list view with view-type cell recycling backed by HuxerUI Core VirtualList.
///
/// Place HxListView inside bounded constraints along its scroll axis (for example via SetGrow(1.0F) or SetFrame()).
/// ReloadData() notifies the list of structural changes, while ReloadItem(index) rebinds an already realized row in
/// place so only mutated leaf views inside that cell recompose.
class HxListView : public HxView {
public:
  /// @brief Creates an empty virtualized list view along the specified scroll axis.
  /// @param axis Scrolling and placement axis (defaults to Vertical).
  explicit HxListView(huxerui::Axis axis = huxerui::Axis::Vertical);

  ~HxListView() override;

  /// @brief Attaches or replaces the data source supplying rows and reusable cells.
  /// @param data_source Shared data source, or null to render an empty list.
  void SetDataSource(HxRef<HxListDataSource> data_source);

  /// @brief Returns the currently attached data source, or null if none is set.
  /// @return Shared reference to the active data source.
  const HxRef<HxListDataSource>& DataSource() const noexcept {
    return data_source_;
  }

  /// @brief Signals that the data source count, ordering, or contents changed and refreshes visible rows.
  void ReloadData();

  /// @brief Rebinds the row at index in place if currently realized without rebuilding VirtualList.
  ///
  /// If the row's ViewType() changed compared to its active cell, falls back to ReloadData().
  /// @param index Zero-based logical row index.
  void ReloadItem(std::size_t index);

  /// @brief Sets the scrolling and placement axis.
  /// @param axis Vertical or Horizontal axis.
  void SetAxis(huxerui::Axis axis);

  /// @brief Returns the configured scrolling axis.
  /// @return Current Axis value.
  huxerui::Axis Axis() const noexcept {
    return axis_;
  }

  /// @brief Sets the gap between adjacent list items.
  /// @param spacing Spacing in logical pixels.
  void SetSpacing(float spacing);

  /// @brief Returns the configured spacing between items.
  /// @return Spacing in logical pixels.
  float Spacing() const noexcept {
    return spacing_;
  }

  /// @brief Sets a positive fixed main-axis extent shared by every row, or clears fixed sizing.
  /// @param extent Fixed row extent in logical pixels, or std::nullopt for variable-height measurement.
  /// @throws std::invalid_argument If extent is present and not finite and positive.
  void SetItemExtent(std::optional<float> extent);

  /// @brief Returns the configured fixed row extent, if any.
  /// @return Optional fixed extent in logical pixels.
  std::optional<float> ItemExtent() const noexcept {
    return item_extent_;
  }

  /// @brief Sets the positive initial extent estimate used for unmeasured variable-size rows.
  /// @param extent Positive estimated extent in logical pixels.
  /// @throws std::invalid_argument If extent is not finite and positive.
  void SetEstimatedItemExtent(float extent);

  /// @brief Returns the configured estimated extent for unmeasured variable-size rows.
  /// @return Estimated row extent in logical pixels.
  float EstimatedItemExtent() const noexcept {
    return estimated_item_extent_;
  }

  /// @brief Sets the offscreen cache extent retained around the viewport.
  /// @param extent Non-negative cache extent in logical pixels.
  /// @throws std::invalid_argument If extent is not finite or is negative.
  void SetCacheExtent(float extent);

  /// @brief Returns the configured offscreen cache extent.
  /// @return Cache extent in logical pixels.
  float CacheExtent() const noexcept {
    return cache_extent_;
  }

  /// @brief Controls whether a themed ScrollBar modifier is attached to this list.
  /// @param show True to show a scrollbar; false to hide it.
  void SetShowsScrollBar(bool show);

  /// @brief Reports whether a scrollbar is attached to this list.
  /// @return True when scrollbar display is enabled.
  bool ShowsScrollBar() const noexcept {
    return shows_scroll_bar_;
  }

  /// @brief Overrides scrollbar appearance, or clears the override to use the active Theme.
  /// @param style Optional ScrollBarStyle.
  void SetScrollBarStyle(std::optional<huxerui::ScrollBarStyle> style);

  /// @brief Returns the configured scrollbar style override, if any.
  /// @return Optional ScrollBarStyle.
  const std::optional<huxerui::ScrollBarStyle>& ScrollBarStyle() const noexcept {
    return scroll_bar_style_;
  }

  /// @brief Overrides scroll momentum and overscroll physics.
  /// @param physics Optional ScrollPhysics.
  void SetScrollPhysics(std::optional<huxerui::ScrollPhysics> physics);

  /// @brief Returns the configured scroll physics override, if any.
  /// @return Optional ScrollPhysics.
  const std::optional<huxerui::ScrollPhysics>& ScrollPhysics() const noexcept {
    return scroll_physics_;
  }

  /// @brief Configures the maximum number of idle cells retained per view_type bucket.
  /// @param max_cells Maximum pooled cells per view_type (defaults to 16).
  void SetMaxPoolSizePerType(std::size_t max_cells);

  /// @brief Returns the configured per-type cell reuse pool capacity.
  /// @return Maximum pooled cells per view_type.
  std::size_t MaxPoolSizePerType() const noexcept {
    return max_pool_size_per_type_;
  }

  /// @brief Scrolls to an absolute content offset (queued if called before mount).
  /// @param offset Target content offset in logical pixels.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollTo(float offset);

  /// @brief Scrolls by a signed relative offset delta (queued if called before mount).
  /// @param delta Signed offset change in logical pixels.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollBy(float delta);

  /// @brief Aligns the logical item at index within the viewport (queued if called before mount).
  /// @param index Zero-based target item index.
  /// @param alignment Alignment of the item relative to the viewport.
  /// @return True if applied immediately; false if queued for mount or rejected.
  bool ScrollToItem(std::size_t index, huxerui::ScrollAlignment alignment = huxerui::ScrollAlignment::Start);

  /// @brief Returns the latest known scroll geometry metrics for this list.
  /// @return Current ScrollMetrics snapshot.
  huxerui::ScrollMetrics Metrics() const;

  /// @brief Returns the number of currently active (mounted) cells managed by this list.
  /// @return Count of active rows.
  std::size_t ActiveCellCount() const noexcept;

  /// @brief Returns the total number of idle cells currently waiting in the reuse pool across all view types.
  /// @return Count of pooled cells.
  std::size_t PooledCellCount() const noexcept;

  /// @brief Returns the cumulative number of cells obtained from the reuse pool without calling CreateCell().
  /// @return Count of cell reuse hits.
  std::uint64_t ReuseHitCount() const noexcept {
    return reuse_hit_count_;
  }

  /// @brief Returns the cumulative number of cells freshly created via HxListDataSource::CreateCell().
  /// @return Count of newly created cells.
  std::uint64_t CreatedCellCount() const noexcept {
    return created_cell_count_;
  }

protected:
  huxerui::View BuildView() override;
  void OnDidMount() override;
  void OnWillUnmount() override;

private:
  struct ActiveRow {
    std::uint64_t item_id = 0;
    std::uint64_t view_type = 0;
    std::uint64_t lease_token = 0;
    std::uint64_t bound_data_version = 0;
    HxRef<HxListCell> cell;
  };

  struct CellLeaseGuard {
    CellLeaseGuard(HxWeak<HxListView> owner, std::uint64_t source_generation, std::uint64_t item_id,
                   std::uint64_t view_type, std::uint64_t lease_token, HxRef<HxListCell> cell)
        : owner(std::move(owner)), source_generation(source_generation), item_id(item_id), view_type(view_type),
          lease_token(lease_token), cell(std::move(cell)) {}

    CellLeaseGuard(const CellLeaseGuard&) = delete;
    CellLeaseGuard& operator=(const CellLeaseGuard&) = delete;
    CellLeaseGuard(CellLeaseGuard&&) = delete;
    CellLeaseGuard& operator=(CellLeaseGuard&&) = delete;
    ~CellLeaseGuard();

    HxWeak<HxListView> owner;
    std::uint64_t source_generation = 0;
    std::uint64_t item_id = 0;
    std::uint64_t view_type = 0;
    std::uint64_t lease_token = 0;
    HxRef<HxListCell> cell;
  };

  struct PendingItemScroll {
    std::size_t index = 0;
    huxerui::ScrollAlignment alignment = huxerui::ScrollAlignment::Start;
  };

  huxerui::View RealizeRow(std::size_t index);
  void ReleaseRowLease(std::uint64_t source_generation, std::uint64_t item_id, std::uint64_t view_type,
                       std::uint64_t lease_token, const HxRef<HxListCell>& cell);

  HxRef<HxListDataSource> data_source_;
  huxerui::Axis axis_ = huxerui::Axis::Vertical;
  float spacing_ = 0.0F;
  std::optional<float> item_extent_;
  float estimated_item_extent_ = 56.0F;
  float cache_extent_ = 0.0F;
  bool shows_scroll_bar_ = true;
  std::optional<huxerui::ScrollBarStyle> scroll_bar_style_;
  std::optional<huxerui::ScrollPhysics> scroll_physics_;
  std::size_t max_pool_size_per_type_ = 16;

  std::optional<huxerui::ScrollController> controller_;
  std::optional<float> pending_offset_;
  std::optional<PendingItemScroll> pending_item_scroll_;
  float last_known_offset_ = 0.0F;

  std::uint64_t source_generation_ = 1;
  std::uint64_t data_version_ = 1;
  std::uint64_t next_lease_token_ = 1;
  std::uint64_t reuse_hit_count_ = 0;
  std::uint64_t created_cell_count_ = 0;
  std::unordered_map<std::uint64_t, ActiveRow> active_rows_;
  std::unordered_map<std::uint64_t, std::vector<HxRef<HxListCell>>> recycle_pool_;
};

} // namespace huxerui::mvc
