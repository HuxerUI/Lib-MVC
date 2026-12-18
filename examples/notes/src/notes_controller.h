#pragma once

#include <chrono>
#include <cstdint>
#include <string>

#include <huxerui/mvc.h>

#include "note_model.h"
#include "note_views.h"

namespace notes_example {

/// Secondary window controller opened via HxOpenWindow<AboutController>().
class AboutController final : public huxerui::mvc::HxViewController {
protected:
  void ViewDidLoad() override {
    auto root = huxerui::mvc::HxMake<huxerui::mvc::HxVStack>(10.0F);
    SetView(root);
    root->SetPadding(24.0F);
    root->SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);

    root->Emplace<huxerui::mvc::HxLabel>("MVC Notes", huxerui::TextRole::Title);
    root->Emplace<huxerui::mvc::HxLabel>(
        "Reference Model-View-Controller application built with HuxerUI::MVC.\n"
        "Secondary windows opened with HxOpenWindow() inherit and follow live HxApplication theme updates."
    );
  }
};

/// Main master-detail controller coordinating NoteStore, HxListView, NoteEditorView, and async autosave.
class NotesController final : public huxerui::mvc::HxViewController {
protected:
  void ViewDidLoad() override {
    store_ = huxerui::mvc::HxMake<NoteStore>();

    auto root = huxerui::mvc::HxMake<huxerui::mvc::HxVStack>(0.0F);
    SetView(root);
    root->SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);

    // Top toolbar.
    auto toolbar = root->Emplace<huxerui::mvc::HxHStack>(10.0F);
    toolbar->SetPadding(huxerui::EdgeInsets::Symmetric(16.0F, 10.0F));
    toolbar->SetCrossAlignment(huxerui::CrossAxisAlignment::Center);

    count_label_ = toolbar->Emplace<huxerui::mvc::HxLabel>("", huxerui::TextRole::Title);
    toolbar->Emplace<huxerui::mvc::HxSpacer>();

    auto dark_switch = toolbar->Emplace<huxerui::mvc::HxSwitch>("Dark", false);
    dark_switch->SetOnChanged([](bool dark) {
      huxerui::mvc::HxApplication::SetCurrentTheme(
          dark ? huxerui::mvc::HxTheme::MaterialDark() : huxerui::mvc::HxTheme::MaterialLight()
      );
    });

    auto about_btn = toolbar->Emplace<huxerui::mvc::HxButton>("About");
    about_btn->SetOnClick(this, &NotesController::OpenAboutWindow);

    auto new_btn = toolbar->Emplace<huxerui::mvc::HxButton>("New Note");
    new_btn->SetOnClick(this, &NotesController::CreateNewNote);

    root->Emplace<huxerui::mvc::HxDivider>();

    // Resizable master-detail HxSplitView.
    auto split = root->Emplace<huxerui::mvc::HxSplitView>(huxerui::Axis::Horizontal);
    split->SetGrow(1.0F);

    auto sidebar = huxerui::mvc::HxMake<huxerui::mvc::HxVStack>(8.0F);
    sidebar->SetPadding(12.0F);
    sidebar->SetCrossAlignment(huxerui::CrossAxisAlignment::Stretch);

    auto search = sidebar->Emplace<huxerui::mvc::HxTextField>();
    search->SetPlaceholder("Search notes...");
    search->SetOnTextChanged(this, [](NotesController& self, const std::string& query) {
      self.store_->SetSearchQuery(query);
    });

    list_view_ = sidebar->Emplace<huxerui::mvc::HxListView>(huxerui::Axis::Vertical);
    list_view_->SetGrow(1.0F);
    list_view_->SetSpacing(4.0F);
    list_view_->SetItemExtent(64.0F);
    list_view_->SetDataSource(huxerui::mvc::HxMake<huxerui::mvc::HxLambdaListDataSource>(
        huxerui::mvc::HxLambdaListDataSource::Callbacks{
            .item_count = [weak_store = store_->WeakFromThis<NoteStore>()]() -> std::size_t {
              auto s = weak_store.lock();
              return s ? s->FilteredCount() : 0;
            },
            .item_id = [weak_store = store_->WeakFromThis<NoteStore>()](std::size_t index) -> std::uint64_t {
              auto s = weak_store.lock();
              return s ? s->FilteredIdAt(index) : 0;
            },
            .create_cell = [](std::uint64_t) -> huxerui::mvc::HxRef<huxerui::mvc::HxListCell> {
              return huxerui::mvc::HxMake<NoteRowCell>();
            },
            .bind_cell = [weak_self = WeakFromThis<NotesController>()](huxerui::mvc::HxListCell& cell,
                                                                       std::size_t index) {
              auto self = weak_self.lock();
              if (!self) {
                return;
              }
              const std::uint64_t id = self->store_->FilteredIdAt(index);
              const Note* note = self->store_->Find(id);
              if (note == nullptr) {
                return;
              }
              const bool selected = self->store_->SelectedId() == id;
              static_cast<NoteRowCell&>(cell).Bind(
                  *note,
                  selected,
                  huxerui::mvc::HxWeakBind(self, [](NotesController& ctrl, std::uint64_t chosen_id) {
                    ctrl.store_->SelectById(chosen_id);
                  })
              );
            },
        }
    ));

    editor_ = huxerui::mvc::HxMake<NoteEditorView>();
    editor_->SetOnNoteEdited(this, &NotesController::OnEditorChanged);
    editor_->SetOnDeleteRequested(this, &NotesController::ConfirmDeleteSelected);

    split->AddPane(sidebar, {.frame = {.width = 280.0F, .min_width = 180.0F, .max_width = 420.0F},
                             .grow = huxerui::Grow{0.0F}});
    split->AddPane(editor_, {.frame = {.min_width = 320.0F}, .grow = huxerui::Grow{1.0F}});

    // Bind Model signals weakly to Controller.
    store_->list_changed.Connect(this, &NotesController::OnListChanged);
    store_->note_updated.Connect(this, &NotesController::OnNoteUpdated);
    store_->selection_changed.Connect(this, &NotesController::OnSelectionChanged);

    RefreshHeader();
    editor_->DisplayNote(store_->SelectedNote());
  }

private:
  void CreateNewNote() {
    store_->CreateNote("Untitled Note", "");
    editor_->FocusTitle();
    ShowToast("Created new note");
  }

  void OnEditorChanged(const std::string& title, const std::string& body) {
    const auto selected = store_->SelectedId();
    if (!selected) {
      return;
    }
    store_->UpdateNote(*selected, title, body);
    ScheduleDebouncedSave();
  }

  void ScheduleDebouncedSave() {
    autosave_task_.Cancel();
    editor_->SetSaveStatus("Saving...");
    autosave_task_ = Launch(this, &NotesController::RunDebouncedSave);
  }

  huxerui::Task<void> RunDebouncedSave() {
    co_await huxerui::Delay(std::chrono::milliseconds(400));
    editor_->SetSaveStatus("Saved");
  }

  void ConfirmDeleteSelected() {
    const Note* note = store_->SelectedNote();
    if (note == nullptr) {
      return;
    }
    const std::uint64_t target_id = note->id;
    const std::string title = note->title.empty() ? "Untitled Note" : note->title;
    ShowAlert(
        "Delete Note",
        "Delete \"" + title + "\"?",
        "Delete",
        huxerui::mvc::HxWeakBind(this, [target_id](NotesController& self) {
          if (self.store_->DeleteNote(target_id)) {
            self.ShowToast("Deleted note");
          }
        }),
        std::string("Cancel")
    );
  }

  void OpenAboutWindow() {
    try {
      huxerui::mvc::HxOpenWindow<AboutController>({
          .title = "About MVC Notes",
          .initial_size = {380.0F, 220.0F},
      });
    } catch (const std::exception&) {
      // Single-window mobile/web hosts fall back to a modal dialog automatically.
      PresentDialog(huxerui::mvc::HxMake<AboutController>());
    }
  }

  void OnListChanged() {
    RefreshHeader();
    list_view_->ReloadData();
  }

  void OnNoteUpdated(std::uint64_t id) {
    if (const auto index = store_->IndexOfFilteredId(id)) {
      list_view_->ReloadItem(*index);
    }
  }

  void OnSelectionChanged(std::optional<std::uint64_t>) {
    autosave_task_.Cancel();
    editor_->DisplayNote(store_->SelectedNote());
  }

  void RefreshHeader() {
    count_label_->SetText("MVC Notes (" + std::to_string(store_->TotalCount()) + ")");
  }

  huxerui::mvc::HxRef<NoteStore> store_;
  huxerui::mvc::HxRef<huxerui::mvc::HxLabel> count_label_;
  huxerui::mvc::HxRef<huxerui::mvc::HxListView> list_view_;
  huxerui::mvc::HxRef<NoteEditorView> editor_;
  huxerui::mvc::HxTaskToken autosave_task_;
};

} // namespace notes_example
