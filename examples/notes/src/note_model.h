#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <huxerui/mvc.h>

namespace notes_example {

/// Plain domain model representing a single note entry.
struct Note {
  std::uint64_t id = 0;
  std::string title;
  std::string body;
};

/// Observable MVC Model layer emitting HxSignal notifications on data or selection changes.
class NoteStore final : public huxerui::mvc::HxObject {
public:
  NoteStore() {
    CreateNote("Welcome to Lib-MVC",
               "This app demonstrates clean Model / View / Controller separation.\n"
               "- Model: NoteStore emits HxSignal updates.\n"
               "- View: NoteRowCell and NoteEditorView are pure reusable views.\n"
               "- Controller: NotesController coordinates split layout, async autosave, alerts, and secondary windows.");
    CreateNote("Architecture Notes",
               "Each HxView owns an isolated Scope.\n"
               "Typing in the editor updates only the active note row via HxListView::ReloadItem().");
    CreateNote("Shopping List",
               "1. Espresso beans\n2. Oat milk\n3. Mechanical keyboard keycaps");
    SelectById(notes_.front().id);
  }

  /// Fired when the filtered list structure (count, order, or search results) changes.
  huxerui::mvc::HxSignal<> list_changed;
  /// Fired when an existing note's title or body changes (carries note id).
  huxerui::mvc::HxSignal<std::uint64_t> note_updated;
  /// Fired when the active selected note id changes.
  huxerui::mvc::HxSignal<std::optional<std::uint64_t>> selection_changed;

  std::uint64_t CreateNote(std::string title = "Untitled Note", std::string body = {}) {
    const std::uint64_t id = next_id_++;
    notes_.insert(notes_.begin(), Note{.id = id, .title = std::move(title), .body = std::move(body)});
    RebuildFilter();
    list_changed.Emit();
    SelectById(id);
    return id;
  }

  void UpdateNote(std::uint64_t id, std::string title, std::string body) {
    Note* note = FindMutable(id);
    if (note == nullptr) {
      return;
    }
    if (note->title == title && note->body == body) {
      return;
    }
    note->title = std::move(title);
    note->body = std::move(body);
    if (!query_.empty()) {
      const std::vector<std::uint64_t> before = filtered_ids_;
      RebuildFilter();
      if (filtered_ids_ != before) {
        list_changed.Emit();
        return;
      }
    }
    note_updated.Emit(id);
  }

  bool DeleteNote(std::uint64_t id) {
    const auto it = std::find_if(notes_.begin(), notes_.end(), [id](const Note& n) { return n.id == id; });
    if (it == notes_.end()) {
      return false;
    }
    notes_.erase(it);
    RebuildFilter();
    if (selected_id_ == id) {
      selected_id_ = filtered_ids_.empty() ? std::nullopt : std::optional<std::uint64_t>{filtered_ids_.front()};
      selection_changed.Emit(selected_id_);
    }
    list_changed.Emit();
    return true;
  }

  void SetSearchQuery(std::string query) {
    if (query_ == query) {
      return;
    }
    query_ = std::move(query);
    RebuildFilter();
    if (selected_id_ && !IndexOfFilteredId(*selected_id_).has_value()) {
      selected_id_ = filtered_ids_.empty() ? std::nullopt : std::optional<std::uint64_t>{filtered_ids_.front()};
      selection_changed.Emit(selected_id_);
    }
    list_changed.Emit();
  }

  void SelectById(std::optional<std::uint64_t> id) {
    if (selected_id_ == id) {
      return;
    }
    const std::optional<std::uint64_t> previous = selected_id_;
    selected_id_ = id;
    if (previous) {
      note_updated.Emit(*previous);
    }
    if (selected_id_) {
      note_updated.Emit(*selected_id_);
    }
    selection_changed.Emit(selected_id_);
  }

  std::size_t FilteredCount() const noexcept {
    return filtered_ids_.size();
  }

  std::uint64_t FilteredIdAt(std::size_t index) const {
    return filtered_ids_.at(index);
  }

  std::optional<std::size_t> IndexOfFilteredId(std::uint64_t id) const noexcept {
    for (std::size_t i = 0; i < filtered_ids_.size(); ++i) {
      if (filtered_ids_[i] == id) {
        return i;
      }
    }
    return std::nullopt;
  }

  const Note* Find(std::uint64_t id) const noexcept {
    for (const auto& note : notes_) {
      if (note.id == id) {
        return &note;
      }
    }
    return nullptr;
  }

  const Note* SelectedNote() const noexcept {
    return selected_id_ ? Find(*selected_id_) : nullptr;
  }

  std::optional<std::uint64_t> SelectedId() const noexcept {
    return selected_id_;
  }

  std::size_t TotalCount() const noexcept {
    return notes_.size();
  }

private:
  Note* FindMutable(std::uint64_t id) noexcept {
    for (auto& note : notes_) {
      if (note.id == id) {
        return &note;
      }
    }
    return nullptr;
  }

  static bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
      return true;
    }
    auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                          [&](char a, char b) { return lower(static_cast<unsigned char>(a)) == lower(static_cast<unsigned char>(b)); });
    return it != haystack.end();
  }

  void RebuildFilter() {
    filtered_ids_.clear();
    for (const auto& note : notes_) {
      if (ContainsCaseInsensitive(note.title, query_) || ContainsCaseInsensitive(note.body, query_)) {
        filtered_ids_.push_back(note.id);
      }
    }
  }

  std::uint64_t next_id_ = 1;
  std::vector<Note> notes_;
  std::vector<std::uint64_t> filtered_ids_;
  std::string query_;
  std::optional<std::uint64_t> selected_id_;
};

} // namespace notes_example
