#include <string>
#include <vector>

#include <huxerui/huxerui.h>
#include <huxerui/mvc.h>

using namespace huxerui;
using namespace huxerui::mvc;

namespace {

class ModalNoteController final : public HxViewController {
public:
  explicit ModalNoteController(std::string message) : message_(std::move(message)) {}

protected:
  void ViewDidLoad() override {
    auto root = HxMake<HxVStack>(12.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    root->Emplace<HxLabel>("Modal Controller", TextRole::Title);
    root->Emplace<HxLabel>(message_);

    auto close = root->Emplace<HxButton>("Dismiss");
    close->SetOnClick(this, [](ModalNoteController& self) { self.Dismiss(); });

    SetView(root);
  }

private:
  std::string message_;
};

class DetailController final : public HxViewController {
public:
  explicit DetailController(int index) : index_(index) {}

protected:
  void ViewDidLoad() override {
    SetTitle("Detail #" + std::to_string(index_));

    auto root = HxMake<HxVStack>(12.0F);
    root->SetPadding(16.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    root->Emplace<HxLabel>("Pushed Detail Screen", TextRole::Title);
    ticker_label_ = root->Emplace<HxLabel>("Visible ticks: 0");

    auto rename = root->Emplace<HxButton>("Update Bar Title");
    rename->SetOnClick(this, [](DetailController& self) {
      self.SetTitle("Renamed Detail #" + std::to_string(self.index_));
    });

    auto push_more = root->Emplace<HxButton>("Push Next Detail");
    push_more->SetOnClick(this, [](DetailController& self) {
      if (auto nav = self.NavigationController()) {
        nav->Push(HxMake<DetailController>(self.index_ + 1));
      }
    });

    auto pop_root = root->Emplace<HxButton>("Pop To Root");
    pop_root->SetOnClick(this, [](DetailController& self) {
      if (auto nav = self.NavigationController()) {
        nav->PopToRoot();
      }
    });

    SetView(root);
  }

  void ViewDidAppear() override {
    LaunchWhileVisible(this, &DetailController::RunVisibleTicker);
  }

private:
  Task<void> RunVisibleTicker() {
    while (true) {
      co_await Delay(1s);
      ++ticks_;
      ticker_label_->SetText("Visible ticks: " + std::to_string(ticks_));
    }
  }

  int index_ = 0;
  int ticks_ = 0;
  HxRef<HxLabel> ticker_label_;
};

class ShowcaseController final : public HxViewController {
protected:
  void ViewDidLoad() override {
    SetTitle("Lib-MVC Showcase");

    auto scroll = HxMake<HxScrollView>(Axis::Vertical);
    scroll->SetFillViewport(true);

    auto root = scroll->EmplaceContent<HxVStack>(14.0F);
    root->SetPadding(16.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    root->Emplace<HxLabel>("Imperative OOP UI over HuxerUI Core", TextRole::Title);

    auto counter_row = root->Emplace<HxHStack>(12.0F);
    counter_row->SetCrossAlignment(CrossAxisAlignment::Center);
    counter_label_ = counter_row->Emplace<HxLabel>("Counter: 0");
    auto inc = counter_row->Emplace<HxButton>("Increment");
    inc->SetOnClick(this, &ShowcaseController::OnIncrement);

    name_field_ = root->Emplace<HxTextField>();
    name_field_->SetLabel("Your Name");
    name_field_->SetPlaceholder("Type here...");
    greeting_label_ = root->Emplace<HxLabel>("Greeting: (empty)");
    name_field_->SetOnTextChanged(this, [](ShowcaseController& self, const std::string& text) {
      self.greeting_label_->SetText(text.empty() ? "Greeting: (empty)" : "Greeting: Hello, " + text + "!");
    });

    auto controls_row = root->Emplace<HxHStack>(16.0F);
    controls_row->SetCrossAlignment(CrossAxisAlignment::Center);
    toggle_ = controls_row->Emplace<HxSwitch>("Dark Theme", false);
    toggle_->SetOnChanged([](bool dark) {
      HxApplication::SetCurrentTheme(dark ? HxTheme::MaterialDark() : HxTheme::MaterialLight());
    });
    slider_value_label_ = controls_row->Emplace<HxLabel>("Volume: 50%");

    slider_ = root->Emplace<HxSlider>(50.0F, 0.0F, 100.0F);
    slider_->SetStep(5.0F);
    slider_->SetOnChanged(this, [](ShowcaseController& self, float value) {
      self.slider_value_label_->SetText("Volume: " + std::to_string(static_cast<int>(value)) + "%");
    });

    auto action_row = root->Emplace<HxHStack>(8.0F);
    auto push_btn = action_row->Emplace<HxButton>("Push Detail");
    push_btn->SetOnClick(this, [](ShowcaseController& self) {
      if (auto nav = self.NavigationController()) {
        nav->Push(HxMake<DetailController>(1));
      }
    });

    auto dialog_btn = action_row->Emplace<HxButton>("Present Dialog");
    dialog_btn->SetOnClick(this, [](ShowcaseController& self) {
      self.PresentDialog(HxMake<ModalNoteController>("Presented through HxViewController::PresentDialog()."));
    });

    auto toast_btn = action_row->Emplace<HxButton>("Show Toast");
    toast_btn->SetOnClick(this, [](ShowcaseController& self) {
      self.ShowToast("Saved via HxViewController::ShowToast()");
    });

    menu_anchor_ = action_row->Emplace<HxButton>("Menu");
    menu_anchor_->SetOnClick(this, [](ShowcaseController& self) {
      self.ShowMenu(self.menu_anchor_, {
          MenuItem("Show Alert", [weak = self.WeakFromThis<ShowcaseController>()] {
            if (auto s = weak.lock()) {
              s->ShowAlert("Confirm", "Imperative alert backed by Core DialogHandle.", "OK");
            }
          }),
          MenuItem("Focus Input", [weak = self.WeakFromThis<ShowcaseController>()] {
            if (auto s = weak.lock()) {
              s->name_field_->RequestFocus(true);
            }
          }),
      });
    });

    SetView(scroll);
  }

private:
  void OnIncrement() {
    ++count_;
    counter_label_->SetText("Counter: " + std::to_string(count_));
  }

  int count_ = 0;
  HxRef<HxLabel> counter_label_;
  HxRef<HxTextField> name_field_;
  HxRef<HxLabel> greeting_label_;
  HxRef<HxSwitch> toggle_;
  HxRef<HxSlider> slider_;
  HxRef<HxLabel> slider_value_label_;
  HxRef<HxButton> menu_anchor_;
};

class RowCell final : public HxListCell {
public:
  RowCell() {
    auto row = EmplaceContent<HxHStack>(12.0F);
    row->SetPadding(EdgeInsets::Symmetric(12.0F, 8.0F));
    row->SetCrossAlignment(CrossAxisAlignment::Center);
    title_ = row->Emplace<HxLabel>();
    title_->SetGrow(1.0F);
    badge_ = row->Emplace<HxLabel>("", TextRole::Label);
  }

  void Bind(const std::string& title, const std::string& badge) {
    title_->SetText(title);
    badge_->SetText(badge);
  }

private:
  HxRef<HxLabel> title_;
  HxRef<HxLabel> badge_;
};

class VirtualListController final : public HxViewController {
protected:
  void ViewDidLoad() override {
    items_.reserve(200);
    for (int i = 0; i < 200; ++i) {
      items_.push_back("Virtualized Item #" + std::to_string(i));
    }

    auto root = HxMake<HxVStack>(8.0F);
    root->SetPadding(16.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    auto toolbar = root->Emplace<HxHStack>(8.0F);
    toolbar->SetCrossAlignment(CrossAxisAlignment::Center);
    stats_label_ = toolbar->Emplace<HxLabel>("200 items (virtualized)");
    stats_label_->SetGrow(1.0F);

    auto jump_btn = toolbar->Emplace<HxButton>("Jump #100");
    jump_btn->SetOnClick(this, [](VirtualListController& self) {
      self.list_view_->ScrollToItem(100, ScrollAlignment::Start);
    });

    auto mutate_btn = toolbar->Emplace<HxButton>("Reload Row 0");
    mutate_btn->SetOnClick(this, [](VirtualListController& self) {
      ++self.row0_updates_;
      self.items_[0] = "Updated Row 0 (x" + std::to_string(self.row0_updates_) + ")";
      self.list_view_->ReloadItem(0);
    });

    list_view_ = root->Emplace<HxListView>(Axis::Vertical);
    list_view_->SetGrow(1.0F);
    list_view_->SetItemExtent(44.0F);
    list_view_->SetSpacing(4.0F);

    auto weak_self = WeakFromThis<VirtualListController>();
    list_view_->SetDataSource(HxMake<HxLambdaListDataSource>(HxLambdaListDataSource::Callbacks{
        .item_count = [weak_self]() -> std::size_t {
          auto self = weak_self.lock();
          return self ? self->items_.size() : 0;
        },
        .create_cell = [](std::uint64_t) -> HxRef<HxListCell> { return HxMake<RowCell>(); },
        .bind_cell = [weak_self](HxListCell& cell, std::size_t index) {
          auto self = weak_self.lock();
          if (!self || index >= self->items_.size()) {
            return;
          }
          static_cast<RowCell&>(cell).Bind(self->items_[index], "#" + std::to_string(index));
        },
    }));

    SetView(root);
  }

private:
  std::vector<std::string> items_;
  int row0_updates_ = 0;
  HxRef<HxLabel> stats_label_;
  HxRef<HxListView> list_view_;
};

class SplitAndInteropController final : public HxViewController {
protected:
  void ViewDidLoad() override {
    auto split = HxMake<HxSplitView>(Axis::Horizontal);

    auto left = HxMake<HxVStack>(8.0F);
    left->SetPadding(16.0F);
    left->Emplace<HxLabel>("Left Split Pane", TextRole::Title);
    left->Emplace<HxLabel>("Drag the divider between panes.");

    auto right = HxMake<HxVStack>(12.0F);
    right->SetPadding(16.0F);
    right->Emplace<HxLabel>("Declarative Interop & Modifiers", TextRole::Title);
    right->Emplace<HxHostView>([]() {
      return Row {
        Text("Embedded declarative Row"),
        Spacer(),
        ProgressCircle(0.75F),
      }.With(Padding(12.0F), Background{Color::Rgb(235, 242, 255)}, CornerRadius(8.0F));
    });

    split->AddPane(left, {.frame = {.width = 240.0F, .min_width = 140.0F}, .grow = Grow{0.0F}});
    split->AddPane(right, {.frame = {.min_width = 200.0F}, .grow = Grow{1.0F}});

    SetView(split);
  }
};

class RootTabController final : public HxTabBarController {
public:
  RootTabController() : HxTabBarController(HxTabBarPlacement::Top) {
    SetTabs({
        {.title = "Showcase", .controller = HxMake<HxNavigationController>(HxMake<ShowcaseController>())},
        {.title = "Virtual List", .controller = HxMake<VirtualListController>()},
        {.title = "Split & Interop", .controller = HxMake<SplitAndInteropController>()},
    });
  }
};

} // namespace

const HxApplication application = HxApplication::Make<RootTabController>({
    .window = {
        .title = "Lib-MVC Preview",
        .initial_size = {860.0F, 620.0F},
    },
});
