#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include <huxerui/mvc.h>

#include "note_model.h"

namespace notes_example {

/// Reusable virtual-list cell rendering one note summary row.
class NoteRowCell final : public huxerui::mvc::HxListCell {
public:
  NoteRowCell() {
    card_ = EmplaceContent<huxerui::mvc::HxVStack>(4.0F);
    card_->SetPadding(huxerui::EdgeInsets::Symmetric(12.0F, 10.0F));
    card_->SetCornerRadius(8.0F);
    card_->SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);

    title_label_ = card_->Emplace<huxerui::mvc::HxLabel>("", huxerui::TextRole::Label);
    title_label_->SetLineLimit(1);
    title_label_->SetOverflow(huxerui::TextOverflow::Ellipsis);

    snippet_label_ = card_->Emplace<huxerui::mvc::HxLabel>("", huxerui::TextRole::Body);
    snippet_label_->SetLineLimit(1);
    snippet_label_->SetOverflow(huxerui::TextOverflow::Ellipsis);
    snippet_label_->SetOpacity(0.75F);
  }

  void Bind(const Note& note, bool selected, std::function<void(std::uint64_t)> on_select) {
    title_label_->SetText(note.title.empty() ? "Untitled Note" : note.title);
    snippet_label_->SetText(FirstLinePreview(note.body));
    if (selected) {
      card_->SetBackground(huxerui::Color::Rgb(31, 111, 235, 0.16F));
    } else {
      card_->SetBackground(std::nullopt);
    }
    const std::uint64_t id = note.id;
    card_->SetOnClick([id, cb = std::move(on_select)]() {
      if (cb) {
        cb(id);
      }
    });
  }

private:
  static std::string FirstLinePreview(const std::string& body) {
    if (body.empty()) {
      return "No additional text";
    }
    const std::size_t newline = body.find('\n');
    return newline == std::string::npos ? body : body.substr(0, newline);
  }

  huxerui::mvc::HxRef<huxerui::mvc::HxVStack> card_;
  huxerui::mvc::HxRef<huxerui::mvc::HxLabel> title_label_;
  huxerui::mvc::HxRef<huxerui::mvc::HxLabel> snippet_label_;
};

/// Reusable compound imperative View for inspecting and editing the currently selected note.
class NoteEditorView final : public huxerui::mvc::HxVStack {
public:
  NoteEditorView() : huxerui::mvc::HxVStack(12.0F) {
    SetPadding(20.0F);
    SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);

    auto header = Emplace<huxerui::mvc::HxHStack>(8.0F);
    header->SetCrossAlignment(huxerui::CrossAxisAlignment::Center);
    status_label_ = header->Emplace<huxerui::mvc::HxLabel>("Ready", huxerui::TextRole::Label);
    header->Emplace<huxerui::mvc::HxSpacer>();
    delete_button_ = header->Emplace<huxerui::mvc::HxButton>("Delete");
    delete_button_->SetOnClick(this, [](NoteEditorView& self) {
      if (self.on_delete_requested_) {
        self.on_delete_requested_();
      }
    });

    empty_label_ = Emplace<huxerui::mvc::HxLabel>("Select or create a note to begin editing.", huxerui::TextRole::Title);

    title_field_ = Emplace<huxerui::mvc::HxTextField>();
    title_field_->SetLabel("Title");
    title_field_->SetPlaceholder("Note title...");
    title_field_->SetOnTextChanged(this, [](NoteEditorView& self, const std::string&) { self.EmitContentChanged(); });

    body_field_ = Emplace<huxerui::mvc::HxTextField>();
    body_field_->SetLabel("Content");
    body_field_->SetPlaceholder("Write your note...");
    body_field_->SetLineLimits(huxerui::TextFieldLineLimits::MultiLine(8));
    body_field_->SetGrow(1.0F);
    body_field_->SetOnTextChanged(this, [](NoteEditorView& self, const std::string&) { self.EmitContentChanged(); });

    DisplayNote(nullptr);
  }

  void DisplayNote(const Note* note) {
    const bool has_note = (note != nullptr);
    empty_label_->SetVisible(!has_note);
    title_field_->SetVisible(has_note);
    body_field_->SetVisible(has_note);
    delete_button_->SetEnabled(has_note);
    if (has_note) {
      title_field_->SetText(note->title);
      body_field_->SetText(note->body);
      status_label_->SetText("Saved");
    } else {
      status_label_->SetText("No note selected");
    }
  }

  void SetSaveStatus(huxerui::StringVariant status) {
    status_label_->SetText(std::move(status));
  }

  void FocusTitle() {
    title_field_->RequestFocus(true);
  }

  template <class Receiver, class Callable>
  void SetOnNoteEdited(Receiver&& receiver, Callable&& callable) {
    on_note_edited_ = std::function<void(const std::string&, const std::string&)>(
        huxerui::mvc::HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    );
  }

  template <class Receiver, class Callable>
  void SetOnDeleteRequested(Receiver&& receiver, Callable&& callable) {
    on_delete_requested_ = std::function<void()>(
        huxerui::mvc::HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    );
  }

private:
  void EmitContentChanged() {
    if (on_note_edited_) {
      on_note_edited_(title_field_->Text(), body_field_->Text());
    }
  }

  huxerui::mvc::HxRef<huxerui::mvc::HxLabel> status_label_;
  huxerui::mvc::HxRef<huxerui::mvc::HxButton> delete_button_;
  huxerui::mvc::HxRef<huxerui::mvc::HxLabel> empty_label_;
  huxerui::mvc::HxRef<huxerui::mvc::HxTextField> title_field_;
  huxerui::mvc::HxRef<huxerui::mvc::HxTextField> body_field_;
  std::function<void(const std::string&, const std::string&)> on_note_edited_;
  std::function<void()> on_delete_requested_;
};

} // namespace notes_example
