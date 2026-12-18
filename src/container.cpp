#include <huxerui/mvc/layouts.h>

#include <algorithm>
#include <stdexcept>

namespace huxerui::mvc {

HxContainer::~HxContainer() {
  for (const auto& child : children_) {
    ClearChildOwnership(child);
  }
  children_.clear();
}

void HxContainer::Add(HxRef<HxView> child) {
  Insert(children_.size(), std::move(child));
}

void HxContainer::Insert(std::size_t index, HxRef<HxView> child) {
  if (index > children_.size()) {
    throw std::out_of_range("HuxerUI MVC container insertion index is out of range");
  }
  AttachChildOwnership(child);
  children_.insert(children_.begin() + static_cast<std::ptrdiff_t>(index), child);
  OnChildInserted(index, child);
  Invalidate();
}

void HxContainer::Adopt(HxRef<HxView> child) {
  if (!child) {
    throw std::invalid_argument("HuxerUI MVC child view must not be null");
  }
  if (child.get() == this || child->IsAncestorOf(*this)) {
    throw std::logic_error("HuxerUI MVC view hierarchy cannot contain a cycle");
  }
  if (child->Parent().lock().get() == this) {
    throw std::logic_error("HuxerUI MVC child view is already a direct child of this container");
  }
  child->RemoveFromParent();
  Add(std::move(child));
}

bool HxContainer::Remove(const HxRef<HxView>& child) {
  if (!child) {
    return false;
  }
  const auto it = std::find(children_.begin(), children_.end(), child);
  if (it == children_.end()) {
    return false;
  }
  const std::size_t index = static_cast<std::size_t>(it - children_.begin());
  RemoveAt(index);
  return true;
}

void HxContainer::RemoveAt(std::size_t index) {
  if (index >= children_.size()) {
    throw std::out_of_range("HuxerUI MVC container child index is out of range");
  }
  HxRef<HxView> removed = children_[index];
  children_.erase(children_.begin() + static_cast<std::ptrdiff_t>(index));
  ClearChildOwnership(removed);
  OnChildRemoved(index, removed);
  Invalidate();
}

void HxContainer::Move(std::size_t from, std::size_t to) {
  if (from >= children_.size() || to >= children_.size()) {
    throw std::out_of_range("HuxerUI MVC container move index is out of range");
  }
  if (from == to) {
    return;
  }
  const auto begin = children_.begin();
  const auto source = begin + static_cast<std::ptrdiff_t>(from);
  const auto destination = begin + static_cast<std::ptrdiff_t>(to);
  if (from < to) {
    std::rotate(source, source + 1, destination + 1);
  } else {
    std::rotate(destination, source, source + 1);
  }
  OnChildMoved(from, to);
  Invalidate();
}

void HxContainer::Clear() {
  if (children_.empty()) {
    return;
  }
  auto previous = std::move(children_);
  children_.clear();
  for (const auto& child : previous) {
    ClearChildOwnership(child);
  }
  OnChildrenCleared();
  Invalidate();
}

const HxRef<HxView>& HxContainer::ChildAt(std::size_t index) const {
  if (index >= children_.size()) {
    throw std::out_of_range("HuxerUI MVC container child index is out of range");
  }
  return children_[index];
}

std::vector<huxerui::View> HxContainer::BuildChildViews() const {
  std::vector<huxerui::View> views;
  views.reserve(children_.size());
  for (const auto& child : children_) {
    if (!child || child->Visibility() == HxVisibility::Collapsed) {
      continue;
    }
    views.push_back(child->AsView());
  }
  return views;
}

void HxContainer::OnChildInserted(std::size_t, const HxRef<HxView>&) {}

void HxContainer::OnChildRemoved(std::size_t, const HxRef<HxView>&) {}

void HxContainer::OnChildMoved(std::size_t, std::size_t) {}

void HxContainer::OnChildrenCleared() {}

bool HxContainer::DetachOwnedChild(const HxRef<HxView>& child) {
  return Remove(child);
}

} // namespace huxerui::mvc
