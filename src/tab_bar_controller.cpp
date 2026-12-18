#include <huxerui/mvc/navigation.h>

#include <algorithm>
#include <stdexcept>
#include <unordered_set>

#include <huxerui/environment.h>
#include <huxerui/modifier.h>

namespace huxerui::mvc {

[[huxerui::composable]]
huxerui::View RenderHxAdaptiveTabBar(HxWeak<HxTabBarController> weak_self) {
  const huxerui::ViewportClass viewport = huxerui::UseViewportClass();
  auto owner = weak_self.lock();
  if (!owner) {
    return huxerui::Stack{};
  }
  HxTabBarPlacement resolved = HxTabBarPlacement::SideExpanded;
  if (viewport == huxerui::ViewportClass::Compact) {
    resolved = HxTabBarPlacement::Bottom;
  } else if (viewport == huxerui::ViewportClass::Medium) {
    resolved = HxTabBarPlacement::Side;
  }
  return owner->BuildTabsView(resolved);
}

class HxTabBarController::TabHostView final : public HxView {
public:
  explicit TabHostView(HxWeak<HxTabBarController> owner) : owner_(std::move(owner)) {}

  void NotifyChanged() {
    Invalidate();
  }

protected:
  huxerui::View BuildView() override {
    auto owner = owner_.lock();
    if (!owner) {
      return huxerui::Stack{};
    }
    if (owner->Placement() == HxTabBarPlacement::Adaptive) {
      return RenderHxAdaptiveTabBar(owner_);
    }
    return owner->BuildTabsView(owner->Placement());
  }

private:
  HxWeak<HxTabBarController> owner_;
};

HxTabBarController::HxTabBarController(HxTabBarPlacement placement) : placement_(placement) {}

HxTabBarController::~HxTabBarController() {
  tabs_.clear();
}

void HxTabBarController::SetTabs(std::vector<HxTabItem> tabs, std::size_t selected_index) {
  std::unordered_set<const HxViewController*> seen;
  for (const auto& tab : tabs) {
    ValidateTabForPlacement(tab, placement_);
    if (!seen.insert(tab.controller.get()).second) {
      throw std::invalid_argument("HuxerUI MVC HxTabBarController::SetTabs() cannot contain duplicate controllers");
    }
  }

  for (const auto& old_tab : tabs_) {
    if (!seen.contains(old_tab.controller.get())) {
      RemoveChild(old_tab.controller);
    }
  }

  std::unordered_set<const HxViewController*> existing;
  for (const auto& old_tab : tabs_) {
    existing.insert(old_tab.controller.get());
  }

  for (const auto& tab : tabs) {
    if (!existing.contains(tab.controller.get())) {
      AddChild(tab.controller);
    }
  }

  tabs_ = std::move(tabs);
  selected_index_ = tabs_.empty() ? 0 : std::min(selected_index, tabs_.size() - 1);
  RefreshChildVisibility();
  InvalidateTabHost();
}

void HxTabBarController::AddTab(HxTabItem tab) {
  ValidateTabForPlacement(tab, placement_);
  AddChild(tab.controller);
  tabs_.push_back(std::move(tab));
  RefreshChildVisibility();
  InvalidateTabHost();
}

void HxTabBarController::SetSelectedIndex(std::size_t index) {
  if (index >= tabs_.size()) {
    throw std::out_of_range("HuxerUI MVC HxTabBarController selected index is out of range");
  }
  if (selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  RefreshChildVisibility();
  InvalidateTabHost();
}

HxRef<HxViewController> HxTabBarController::SelectedViewController() const noexcept {
  if (tabs_.empty() || selected_index_ >= tabs_.size()) {
    return {};
  }
  return tabs_[selected_index_].controller;
}

void HxTabBarController::SetPlacement(HxTabBarPlacement placement) {
  if (placement_ == placement) {
    return;
  }
  for (const auto& tab : tabs_) {
    ValidateTabForPlacement(tab, placement);
  }
  placement_ = placement;
  InvalidateTabHost();
}

void HxTabBarController::SetTabEnabled(std::size_t index, bool enabled) {
  if (index >= tabs_.size()) {
    throw std::out_of_range("HuxerUI MVC HxTabBarController tab index is out of range");
  }
  if (tabs_[index].enabled == enabled) {
    return;
  }
  tabs_[index].enabled = enabled;
  InvalidateTabHost();
}

void HxTabBarController::SetOnSelectedIndexChanged(std::function<void(std::size_t)> handler) {
  on_selected_index_changed_ = std::move(handler);
}

void HxTabBarController::LoadView() {
  tab_host_view_ = HxMake<TabHostView>(WeakFromThis<HxTabBarController>());
  SetView(tab_host_view_);
}

void HxTabBarController::OnVisibilityChanged(bool) {
  RefreshChildVisibility();
}

bool HxTabBarController::PlacementRequiresIcon(HxTabBarPlacement placement) noexcept {
  return placement == HxTabBarPlacement::Bottom || placement == HxTabBarPlacement::Side ||
         placement == HxTabBarPlacement::Adaptive;
}

void HxTabBarController::ValidateTabForPlacement(const HxTabItem& tab, HxTabBarPlacement placement) const {
  if (!tab.controller) {
    throw std::invalid_argument("HuxerUI MVC HxTabItem controller must not be null");
  }
  if (PlacementRequiresIcon(placement) && !tab.icon.has_value()) {
    throw std::invalid_argument(
        "HuxerUI MVC Bottom, Side, and Adaptive tab bar placements require an icon on every HxTabItem"
    );
  }
}

void HxTabBarController::HandleUserSelectedIndex(std::size_t index) {
  if (index >= tabs_.size() || !tabs_[index].enabled || selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  RefreshChildVisibility();
  InvalidateTabHost();
  if (on_selected_index_changed_) {
    on_selected_index_changed_(selected_index_);
  }
}

void HxTabBarController::RefreshChildVisibility() {
  const bool container_visible = IsVisible();
  for (std::size_t index = 0; index < tabs_.size(); ++index) {
    const bool active = container_visible && (index == selected_index_);
    SetChildVisible(tabs_[index].controller, active);
  }
}

void HxTabBarController::InvalidateTabHost() {
  if (tab_host_view_) {
    tab_host_view_->NotifyChanged();
  }
}

huxerui::View HxTabBarController::BuildTabsView(HxTabBarPlacement resolved) {
  if (tabs_.empty()) {
    return huxerui::Stack{};
  }

  std::vector<huxerui::View> pages;
  pages.reserve(tabs_.size());
  for (const auto& tab : tabs_) {
    pages.push_back(tab.controller->AsView());
  }

  const std::size_t active_index = std::min(selected_index_, tabs_.size() - 1);
  huxerui::View content = huxerui::IndexedPages(std::move(pages), active_index).With(huxerui::Grow{1.0F});

  HxWeak<HxTabBarController> weak_self = WeakFromThis<HxTabBarController>();
  auto on_changed = [weak_self](std::size_t next) {
    if (auto self = weak_self.lock()) {
      self->HandleUserSelectedIndex(next);
    }
  };

  if (resolved == HxTabBarPlacement::Top) {
    std::vector<huxerui::TabItem> tab_items;
    tab_items.reserve(tabs_.size());
    for (const auto& tab : tabs_) {
      huxerui::TabItem item = tab.icon ? huxerui::TabItem(*tab.icon, tab.title) : huxerui::TabItem(tab.title);
      item = std::move(item).Enabled(tab.enabled);
      tab_items.push_back(std::move(item));
    }
    return huxerui::Column{
        huxerui::Tabs(std::move(tab_items), active_index).OnChanged(on_changed),
        std::move(content),
    }
        .With(huxerui::CrossAlign{huxerui::CrossAxisAlignment::Stretch});
  }

  std::vector<huxerui::NavigationItem> nav_items;
  nav_items.reserve(tabs_.size());
  for (const auto& tab : tabs_) {
    huxerui::NavigationItem item =
        tab.icon ? huxerui::NavigationItem(*tab.icon, tab.title) : huxerui::NavigationItem(tab.title);
    if (tab.selected_icon) {
      item = std::move(item).SelectedIcon(*tab.selected_icon);
    }
    item = std::move(item).Enabled(tab.enabled);
    nav_items.push_back(std::move(item));
  }

  if (resolved == HxTabBarPlacement::Bottom) {
    return huxerui::Column{
        std::move(content),
        huxerui::NavigationBar(std::move(nav_items), active_index).OnChanged(on_changed),
    }
        .With(huxerui::CrossAlign{huxerui::CrossAxisAlignment::Stretch});
  }

  const bool expanded = (resolved == HxTabBarPlacement::SideExpanded);
  return huxerui::Row{
      huxerui::NavigationPane(std::move(nav_items), active_index, expanded).OnChanged(on_changed),
      std::move(content),
  }
      .With(huxerui::CrossAlign{huxerui::CrossAxisAlignment::Stretch});
}

} // namespace huxerui::mvc
