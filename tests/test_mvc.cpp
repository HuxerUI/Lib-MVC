#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <huxerui/huxerui.h>
#include <huxerui/mvc.h>
#include <huxerui/testing/ui_test.h>

using namespace huxerui;
using namespace huxerui::mvc;
using namespace huxerui::testing;

namespace {

class TestBuiltinResources final : public PlatformResources {
public:
  ResourceConfiguration Configuration() const override {
    return {};
  }

  std::optional<InputStream> OpenRead(std::string_view package_path) override {
#ifdef HUXERUI_MVC_BUILTIN_RESOURCE_DIR
    const std::filesystem::path full_path =
        std::filesystem::path(HUXERUI_MVC_BUILTIN_RESOURCE_DIR) / std::filesystem::path(std::string(package_path));
    auto stream = std::make_shared<std::ifstream>(full_path, std::ios::binary);
    if (!stream->is_open()) {
      return std::nullopt;
    }
    return InputStream::FromReader([stream](std::span<std::byte> buffer) -> IoResult<std::size_t> {
      stream->read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
      const std::streamsize read_count = stream->gcount();
      if (read_count > 0) {
        return IoResult<std::size_t>(static_cast<std::size_t>(read_count));
      }
      if (stream->eof()) {
        return IoResult<std::size_t>(0U);
      }
      return IoResult<std::size_t>(IoError{IoErrorCode::Io, "Failed to read built-in resource payload"});
    });
#else
    (void)package_path;
    return std::nullopt;
#endif
  }
};

UiTestOptions TestOptions(Size viewport = {480.0F, 640.0F}) {
  return UiTestOptions{
      .viewport = viewport,
      .resource_provider = std::make_shared<TestBuiltinResources>(),
  };
}

int g_failed = 0;

void Check(bool condition, const char* expr, int line) {
  if (!condition) {
    ++g_failed;
    std::cerr << "FAIL [line " << line << "]: " << expr << '\n';
    throw std::runtime_error(std::string("Assertion failed at line ") + std::to_string(line) + ": " + expr);
  }
}

#define CHECK(expr) Check(static_cast<bool>(expr), #expr, __LINE__)

template <class ExceptionType, class Fn>
void CheckThrows(Fn&& fn, const char* expr, int line) {
  try {
    fn();
  } catch (const ExceptionType&) {
    return;
  } catch (const std::exception& error) {
    ++g_failed;
    std::cerr << "FAIL [line " << line << "]: " << expr << " threw wrong exception: " << error.what() << '\n';
    throw;
  }
  ++g_failed;
  std::cerr << "FAIL [line " << line << "]: expected exception from " << expr << '\n';
  throw std::runtime_error(std::string("Expected exception at line ") + std::to_string(line));
}

#define CHECK_THROWS(ex, expr) CheckThrows<ex>([&] { expr; }, #expr, __LINE__)

// ---------------------------------------------------------------------------
// 1. HxObject, HxWeakBind (including constructor-time binding), and HxSignal
// ---------------------------------------------------------------------------
class ConstructorBoundCard final : public HxVStack {
public:
  ConstructorBoundCard() {
    label_ = Emplace<HxLabel>("0");
    button_ = Emplace<HxButton>("TapMe");
    button_->SetOnClick(this, &ConstructorBoundCard::OnTap);
  }

  void OnTap() {
    ++taps_;
    label_->SetText(std::to_string(taps_));
  }

  int Taps() const noexcept { return taps_; }
  HxRef<HxButton> Button() const noexcept { return button_; }

private:
  int taps_ = 0;
  HxRef<HxLabel> label_;
  HxRef<HxButton> button_;
};

void TestObjectWeakBindAndSignal() {
  // Weak binding inside constructor works and creates zero retain cycles.
  auto card = HxMake<ConstructorBoundCard>();
  CHECK(card.use_count() == 1);
  CHECK(card->Button()->HasParent());
  CHECK(card->Button()->Parent().lock().get() == card.get());

  // Weak binding via HxRef downgrades to weak (no cycle).
  int observed = 0;
  auto weak_cb = HxWeakBind(card, [&](ConstructorBoundCard& self) { observed = self.Taps() + 10; });
  CHECK(card.use_count() == 1);
  weak_cb();
  CHECK(observed == 10);

  // HxSignal auto-prunes expired weak receivers and supports RAII HxScopedConnection.
  HxSignal<int> signal;
  int direct_sum = 0;
  {
    HxScopedConnection guard(signal.Connect([&](int value) { direct_sum += value; }));
    signal.Connect(card, [](ConstructorBoundCard& self, int) { self.OnTap(); });
    CHECK(signal.ListenerCount() == 2);
    signal.Emit(5);
    CHECK(direct_sum == 5);
    CHECK(card->Taps() == 1);
  }
  // Scoped guard disconnected; card listener still active.
  CHECK(signal.ListenerCount() == 1);
  signal.Emit(3);
  CHECK(direct_sum == 5);
  CHECK(card->Taps() == 2);

  // Destroy receiver; signal and weak callback safely become no-ops.
  card.reset();
  weak_cb();
  CHECK(observed == 10);
  signal.Emit(7);
  CHECK(signal.ListenerCount() == 0);
}

// ---------------------------------------------------------------------------
// 2. Single-parent invariant, cycle prevention, and Adopt exception safety
// ---------------------------------------------------------------------------
void TestTreeOwnershipInvariants() {
  auto box_a = HxMake<HxVStack>();
  auto box_b = HxMake<HxVStack>();
  auto label = HxMake<HxLabel>("Item");

  box_a->Add(label);
  CHECK(label->HasParent());
  CHECK(box_a->ChildCount() == 1);

  // Strict single-parent: adding to box_b without detaching throws std::logic_error.
  CHECK_THROWS(std::logic_error, box_b->Add(label));
  CHECK(box_a->ChildCount() == 1);
  CHECK(box_b->ChildCount() == 0);

  // Explicit RemoveFromParent + Add succeeds.
  label->RemoveFromParent();
  CHECK(!label->HasParent());
  CHECK(box_a->ChildCount() == 0);
  box_b->Add(label);
  CHECK(box_b->ChildCount() == 1);

  // Cycle detection: adding ancestor into descendant throws.
  box_a->Add(box_b);
  CHECK_THROWS(std::logic_error, box_b->Add(box_a));
  CHECK_THROWS(std::logic_error, box_b->Add(box_b));

  // Strong exception safety on Adopt: trying to adopt an ancestor must not detach it.
  auto root = HxMake<HxVStack>();
  root->Add(box_a);
  CHECK_THROWS(std::logic_error, box_b->Adopt(box_a));
  CHECK(box_a->Parent().lock().get() == root.get());

  // Valid Adopt moves child cleanly across containers.
  box_a->Adopt(label);
  CHECK(box_b->ChildCount() == 0);
  CHECK(label->Parent().lock().get() == box_a.get());

  // ScrollView enforces the exact same single-parent ownership.
  auto scroll = HxMake<HxScrollView>();
  CHECK_THROWS(std::logic_error, scroll->SetContent(label));
  label->RemoveFromParent();
  scroll->SetContent(label);
  CHECK(label->Parent().lock().get() == scroll.get());
  label->RemoveFromParent();
  CHECK(!scroll->Content());
}

// ---------------------------------------------------------------------------
// 3. Pre-mount read/write & pending action flushing + fine-grained recomposition
// ---------------------------------------------------------------------------
void TestPreMountAndFineGrainedRecomposition() {
  // Construct and configure everything BEFORE Application / UiTest exists.
  auto root = HxMake<HxVStack>(8.0F);
  root->SetCrossAlignment(CrossAxisAlignment::Stretch);

  auto label_a = root->Emplace<HxLabel>("Initial A");
  auto label_b = root->Emplace<HxLabel>("Initial B");
  auto field = root->Emplace<HxTextField>("Hello");
  auto card = root->Emplace<ConstructorBoundCard>();

  // Pre-mount mutations and Focus() must not throw!
  label_a->SetText("Ready A");
  field->RequestFocus(true);
  CHECK(!field->IsMounted());

  HxApplication app{root};
  UiTest ui(app, TestOptions({480.0F, 640.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  CHECK(label_a->IsMounted());
  CHECK(field->IsMounted());
  CHECK(ui.Find(UiSelector::Text("Ready A")).Exists());
  CHECK(ui.Find(UiSelector::Text("Initial B")).Exists());
  CHECK(ui.Find(UiSelector::AllOf(UiSelector::Type<TextField>(), UiSelector::Focused(true))).Exists());

  // Test constructor-bound button tap via UiTest.
  ui.Find(UiSelector::Text("TapMe")).Tap();
  CHECK(card->Taps() == 1);
  CHECK(ui.Find(UiSelector::Text("1")).Exists());

  // Verify fine-grained leaf-only recomposition!
  const std::uint64_t root_before = root->ComposeCount();
  const std::uint64_t a_before = label_a->ComposeCount();
  const std::uint64_t b_before = label_b->ComposeCount();

  label_a->SetText("Updated A");
  ui.Pump();

  CHECK(ui.Find(UiSelector::Text("Updated A")).Exists());
  CHECK(label_a->ComposeCount() == a_before + 1);
  CHECK(root->ComposeCount() == root_before);
  CHECK(label_b->ComposeCount() == b_before);

  // Same-value write is a strict no-op (zero recompositions).
  label_a->SetText("Updated A");
  ui.Pump();
  CHECK(label_a->ComposeCount() == a_before + 1);
}

// ---------------------------------------------------------------------------
// 4. Stable keys on sibling reorder + same-frame reparenting + Visibility
// ---------------------------------------------------------------------------
void TestSiblingReorderSameFrameReparentAndVisibility() {
  auto root = HxMake<HxVStack>(8.0F);
  auto box_a = root->Emplace<HxVStack>(4.0F);
  auto box_b = root->Emplace<HxVStack>(4.0F);

  auto mover = box_a->Emplace<HxLabel>("MovingLabel");
  auto field = box_a->Emplace<HxTextField>("KeepFocus");
  auto collapsible = box_a->Emplace<HxLabel>("Collapsible");
  field->RequestFocus(true);

  HxApplication app{root};
  UiTest ui(app, TestOptions({480.0F, 640.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  CHECK(ui.Find(UiSelector::AllOf(UiSelector::Type<TextField>(), UiSelector::Focused(true))).Exists());

  // Insert sibling before focused TextField & reorder: focus must survive due to stable .Key(child->Id())!
  auto prefix = HxMake<HxLabel>("Prefix");
  box_a->Insert(0, prefix);
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("Prefix")).Exists());
  CHECK(ui.Find(UiSelector::AllOf(UiSelector::Type<TextField>(), UiSelector::Focused(true))).Exists());

  // Same-frame reparent: remove from box_a and add to box_b before Pump!
  box_a->Remove(mover);
  box_b->Add(mover);
  ui.Pump();

  CHECK(mover->IsMounted());
  CHECK(ui.Find(UiSelector::Text("MovingLabel")).Exists());

  // Mutating reparented label must still trigger recomposition (mount_token protected it from old cleanup!).
  mover->SetText("MovedAndUpdated");
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("MovedAndUpdated")).Exists());

  // Visibility::Collapsed removes node from layout; toggling back restores it.
  collapsible->SetVisibility(HxVisibility::Collapsed);
  ui.Pump();
  CHECK(!ui.Find(UiSelector::Text("Collapsible")).Exists());

  collapsible->SetVisibility(HxVisibility::Visible);
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("Collapsible")).Exists());
}

// ---------------------------------------------------------------------------
// 5. Controlled widgets (TextField, Switch, Checkbox, SegmentedControl, Escape Hatch)
// ---------------------------------------------------------------------------
void TestControlledWidgetsAndEscapeHatch() {
  auto root = HxMake<HxVStack>(10.0F);
  root->SetCrossAlignment(CrossAxisAlignment::Stretch);

  auto field = root->Emplace<HxTextField>();
  field->SetLabel("Username");
  field->SetSemantics(Semantics{.identifier = "username-field"});

  std::vector<std::string> text_events;
  int submit_count = 0;
  field->SetOnTextChanged([&](const std::string& text) { text_events.push_back(text); });
  field->SetOnSubmitted([&] { ++submit_count; });

  auto sw = root->Emplace<HxSwitch>("Notifications", false);
  std::vector<bool> switch_events;
  sw->SetOnChanged([&](bool checked) { switch_events.push_back(checked); });

  auto cb = root->Emplace<HxCheckbox>("Agree", false);
  bool cb_event = false;
  cb->SetOnChanged([&](bool checked) { cb_event = checked; });

  auto seg = root->Emplace<HxSegmentedControl>(std::vector<StringVariant>{"Day", "Week", "Month"}, 0);
  std::size_t seg_event = 99;
  seg->SetOnChanged([&](std::size_t index) { seg_event = index; });

  auto host = root->Emplace<HxHostView>([] { return Text("HostedDeclarative"); });
  host->SetModifiers(Semantics{.identifier = "escaped-host"});

  HxApplication app{root};
  UiTest ui(app, TestOptions({480.0F, 640.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  // Interactive TextField edit + submit.
  auto field_query = ui.Find(UiSelector::Type<TextField>());
  field_query.Tap();
  field_query.ReplaceText("Ada");
  field_query.Submit();
  CHECK(field->Text() == "Ada");
  CHECK(!text_events.empty() && text_events.back() == "Ada");
  CHECK(submit_count == 1);

  // Programmatic SetText must NOT fire OnTextChanged.
  const std::size_t prev_events = text_events.size();
  field->SetText("Grace");
  ui.Pump();
  CHECK(field->Text() == "Grace");
  CHECK(text_events.size() == prev_events);
  CHECK(ui.Find(UiSelector::Value("Grace")).Exists());

  // Input filter rejects numeric digits.
  field->SetInputFilter([](const TextEditingValue& candidate) {
    return candidate.text.find_first_of("0123456789") == std::string::npos;
  });
  field_query.ReplaceText("Grace123");
  CHECK(field->Text() == "Grace");

  // Interactive Switch toggle vs programmatic SetChecked.
  ui.Find(UiSelector::Type<Switch>()).Tap();
  CHECK(sw->IsChecked());
  CHECK(switch_events.size() == 1 && switch_events[0]);

  sw->SetChecked(false);
  ui.Pump();
  CHECK(!sw->IsChecked());
  CHECK(switch_events.size() == 1);

  // Interactive Checkbox.
  ui.Find(UiSelector::Type<Checkbox>()).Tap();
  CHECK(cb->IsChecked());
  CHECK(cb_event);

  // Interactive SegmentedControl.
  ui.Find(UiSelector::Text("Week")).Tap();
  CHECK(seg->SelectedIndex() == 1);
  CHECK(seg_event == 1);

  // HxHostView & SetModifiers escape hatch.
  CHECK(ui.Find(UiSelector::Text("HostedDeclarative")).Exists());
  CHECK(ui.FindSemantics(UiSemanticSelector::Identifier("escaped-host")).Exists());
}

// ---------------------------------------------------------------------------
// 6. HxListView virtualization, view_type cell recycling, and ReloadItem leaf update
// ---------------------------------------------------------------------------
class HeaderCell final : public HxListCell {
public:
  HeaderCell() { title_ = EmplaceContent<HxLabel>("", TextRole::Title); }
  void Bind(const std::string& text) { title_->SetText(text); }
  HxRef<HxLabel> Label() const noexcept { return title_; }

private:
  HxRef<HxLabel> title_;
};

class BodyCell final : public HxListCell {
public:
  BodyCell() { title_ = EmplaceContent<HxLabel>("", TextRole::Body); }
  void Bind(const std::string& text) { title_->SetText(text); }
  void PrepareForReuse() override { ++reuse_resets; }
  HxRef<HxLabel> Label() const noexcept { return title_; }

  int reuse_resets = 0;

private:
  HxRef<HxLabel> title_;
};

void TestListViewRecyclingAndReloadItem() {
  std::vector<std::string> items;
  items.reserve(100);
  for (int i = 0; i < 100; ++i) {
    items.push_back((i % 10 == 0 ? "Header " : "Row ") + std::to_string(i));
  }

  auto list = HxMake<HxListView>(Axis::Vertical);
  list->SetFrame(Frame{.width = 360.0F, .height = 200.0F});
  list->SetItemExtent(40.0F);
  list->SetCacheExtent(0.0F);

  HxRef<HeaderCell> first_header_cell;
  auto data_source = HxMake<HxLambdaListDataSource>(HxLambdaListDataSource::Callbacks{
      .item_count = [&]() { return items.size(); },
      .view_type = [](std::size_t index) -> std::uint64_t { return index % 10 == 0 ? 1 : 0; },
      .create_cell = [](std::uint64_t type) -> HxRef<HxListCell> {
        if (type == 1) {
          return HxMake<HeaderCell>();
        }
        return HxMake<BodyCell>();
      },
      .bind_cell = [&](HxListCell& cell, std::size_t index) {
        if (cell.ViewType() == 1) {
          auto& header = static_cast<HeaderCell&>(cell);
          header.Bind(items[index]);
          if (index == 0) {
            first_header_cell = header.RefFromThis<HeaderCell>();
          }
        } else {
          static_cast<BodyCell&>(cell).Bind(items[index]);
        }
      },
  });
  list->SetDataSource(data_source);

  HxApplication app{list};
  UiTest ui(app, TestOptions({400.0F, 300.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  // Virtualized: only a handful of rows created out of 100.
  CHECK(list->CreatedCellCount() > 0 && list->CreatedCellCount() < 15);
  CHECK(ui.Find(UiSelector::Text("Header 0")).Exists());
  CHECK(!ui.Find(UiSelector::Text("Row 55")).Exists());

  // ReloadItem updates leaf directly without recomposing HxListView itself!
  const std::uint64_t list_composes_before = list->ComposeCount();
  const std::uint64_t label_composes_before = first_header_cell->Label()->ComposeCount();
  items[0] = "Header 0 Updated";
  list->ReloadItem(0);
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("Header 0 Updated")).Exists());
  CHECK(list->ComposeCount() == list_composes_before);
  CHECK(first_header_cell->Label()->ComposeCount() == label_composes_before + 1);

  // Scroll far down across multiple steps so evicted cells return to the pool and are reused!
  list->ScrollTo(400.0F);
  ui.Pump();
  list->ScrollTo(1200.0F);
  ui.Pump();
  list->ScrollTo(2400.0F);
  ui.Pump();

  CHECK(list->ReuseHitCount() > 0);
  CHECK(list->CreatedCellCount() < 25);
  CHECK(ui.Find(UiSelector::Text("Header 60")).Exists());
}

// ---------------------------------------------------------------------------
// 7. HxViewController lifecycle, dual TaskScopes, overlays, Navigation & Tabs
// ---------------------------------------------------------------------------
class InstrumentedController final : public HxViewController {
public:
  explicit InstrumentedController(std::string name) : name_(std::move(name)) {}

  std::vector<std::string> events;
  int alive_ticks = 0;
  int visible_ticks = 0;
  HxRef<HxLabel> body_label;
  HxRef<HxTextField> input_field;

  void StartBothTasks() {
    Launch(this, &InstrumentedController::AliveLoop);
    LaunchWhileVisible(this, &InstrumentedController::VisibleLoop);
  }

protected:
  void LoadView() override {
    events.push_back("LoadView");
    auto root = HxMake<HxVStack>(8.0F);
    body_label = root->Emplace<HxLabel>(name_);
    input_field = root->Emplace<HxTextField>();
    SetView(root);
  }

  void ViewDidLoad() override {
    events.push_back("ViewDidLoad");
    SetTitle(name_);
  }

  void ViewDidAppear() override {
    events.push_back("ViewDidAppear");
  }

  void ViewDidDisappear() override {
    events.push_back("ViewDidDisappear");
  }

  void ViewDidUnload() override {
    events.push_back("ViewDidUnload");
  }

private:
  Task<void> AliveLoop() {
    while (true) {
      co_await Delay(100ms);
      ++alive_ticks;
    }
  }

  Task<void> VisibleLoop() {
    while (true) {
      co_await Delay(100ms);
      ++visible_ticks;
    }
  }

  std::string name_;
};

void TestViewControllerLifecycleTasksAndOverlays() {
  auto vc = HxMake<InstrumentedController>("Home");
  // Pre-mount task launch must queue safely and flush on mount.
  vc->StartBothTasks();

  HxApplication app{vc};
  {
    UiTest ui(app, TestOptions({480.0F, 640.0F}));
    ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
    ui.Pump();

    CHECK(vc->IsViewLoaded());
    CHECK(vc->IsMounted());
    CHECK(vc->IsVisible());
    CHECK(vc->events == (std::vector<std::string>{"LoadView", "ViewDidLoad", "ViewDidAppear"}));
    CHECK(vc->body_label->ComposeCount() == 1);

    // Advance virtual clock: both alive and visible tasks tick.
    ui.PumpUntil(
        [&] { return vc->alive_ticks >= 2 && vc->visible_ticks >= 2; },
        {.timeout = std::chrono::seconds(1), .step = std::chrono::milliseconds(50)}
    );
    CHECK(vc->alive_ticks >= 2);
    CHECK(vc->visible_ticks >= 2);

    // Present a modal HxViewController in a Dialog and dismiss it via modal->Dismiss().
    auto modal = HxMake<InstrumentedController>("ModalScreen");
    const LayerId dialog_id = vc->PresentDialog(modal);
    CHECK(dialog_id != 0);
    ui.Pump();
    CHECK(modal->IsMounted());
    CHECK(modal->IsVisible());
    CHECK(ui.Find(UiSelector::Text("ModalScreen")).Exists());

    CHECK(modal->Dismiss());
    ui.PumpUntil(
        [&] { return !modal->IsMounted(); },
        {.timeout = std::chrono::seconds(2), .step = std::chrono::milliseconds(16)}
    );
    CHECK(!modal->IsMounted());
    CHECK(!modal->IsVisible());
    CHECK(!modal->events.empty() && modal->events.back() == "ViewDidUnload");

    // ShowToast & ShowAlert work imperatively.
    const LayerId toast_id = vc->ShowToast("Saved!");
    CHECK(toast_id != 0);
    ui.Pump();
    CHECK(ui.Find(UiSelector::Text("Saved!")).Exists());
    CHECK(vc->DismissOverlay(toast_id));
    ui.PumpUntil(
        [&] { return !ui.Find(UiSelector::Text("Saved!")).Exists(); },
        {.timeout = std::chrono::seconds(2), .step = std::chrono::milliseconds(16)}
    );
  }
  // After UiTest window teardown, ViewDidDisappear -> ViewDidUnload must have fired cleanly.
  CHECK(!vc->IsMounted());
  CHECK(!vc->IsVisible());
  CHECK(vc->events.size() == 5);
  CHECK(vc->events[3] == "ViewDidDisappear");
  CHECK(vc->events[4] == "ViewDidUnload");
}

void TestNavigationAndTabBarControllers() {
  auto home = HxMake<InstrumentedController>("RootPage");
  auto detail = HxMake<InstrumentedController>("DetailPage");
  auto second_tab = HxMake<InstrumentedController>("SecondTab");

  auto nav = HxMake<HxNavigationController>(home);
  nav->SetNavigationStyle(NavigationStyle{.motion = PageTransition{}}); // Immediate transitions for crisp checks.

  auto tabs = HxMake<HxTabBarController>(HxTabBarPlacement::Top);
  tabs->SetTabs({
      {.title = "Main", .controller = nav},
      {.title = "Other", .controller = second_tab},
  });

  // Validate Bottom placement icon requirement.
  CHECK_THROWS(std::invalid_argument, tabs->SetPlacement(HxTabBarPlacement::Bottom));

  // Launch both alive and visible tasks on home before mount.
  home->StartBothTasks();

  HxApplication app{tabs};
  UiTest ui(app, TestOptions({600.0F, 640.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  CHECK(home->IsVisible());
  CHECK(!second_tab->IsVisible());
  CHECK(second_tab->IsMounted()); // Retained by IndexedPages!

  // Changing title refreshes TopAppBar without recomposing home's body label.
  const std::uint64_t body_composes = home->body_label->ComposeCount();
  home->SetTitle("UpdatedRootTitle");
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("UpdatedRootTitle")).Exists());
  CHECK(home->body_label->ComposeCount() == body_composes);

  // Push DetailPage onto NavigationController: Home disappears & cancels visible tasks while alive task continues!
  nav->Push(detail);
  ui.Pump();
  CHECK(nav->Depth() == 2);
  CHECK(nav->TopViewController() == detail);
  CHECK(detail->NavigationController() == nav);
  CHECK(detail->TabBarController() == tabs);
  CHECK(!home->IsVisible());
  CHECK(detail->IsVisible());

  const int home_visible_at_push = home->visible_ticks;
  const int home_alive_at_push = home->alive_ticks;
  ui.PumpUntil(
      [&] { return home->alive_ticks > home_alive_at_push; },
      {.timeout = std::chrono::seconds(1), .step = std::chrono::milliseconds(50)}
  );
  CHECK(home->visible_ticks == home_visible_at_push); // Visible task canceled on ViewDidDisappear!
  CHECK(home->alive_ticks > home_alive_at_push);      // Alive task stayed running while mounted!

  // Tap built-in TopAppBar "Back" button -> pops DetailPage, restores Home visibility!
  ui.Find(UiSelector::Text("Back")).Tap();
  ui.Pump();
  CHECK(nav->Depth() == 1);
  CHECK(nav->TopViewController() == home);
  CHECK(home->IsVisible());
  CHECK(!detail->IsMounted());

  // Push two pages, then switch to Tab 1 and back to Tab 0: stack and visibility propagate accurately.
  auto step1 = HxMake<InstrumentedController>("Step1");
  auto step2 = HxMake<InstrumentedController>("Step2");
  step2->StartBothTasks();
  nav->Push(step1);
  nav->Push(step2);
  ui.Pump();
  CHECK(nav->Depth() == 3);
  CHECK(step2->IsVisible());

  // Switch to Tab 1 ("Other") via UI tap -> cascades ViewDidDisappear into step2!
  ui.Find(UiSelector::Text("Other")).Tap();
  ui.Pump();
  CHECK(tabs->SelectedIndex() == 1);
  CHECK(second_tab->IsVisible());
  CHECK(!nav->IsVisible());
  CHECK(!step2->IsVisible());

  const int step2_visible_paused = step2->visible_ticks;
  ui.Pump(std::chrono::milliseconds(200));
  CHECK(step2->visible_ticks == step2_visible_paused);

  // Switch back to Tab 0 ("Main") -> step2 becomes visible again, stack depth preserved!
  ui.Find(UiSelector::Text("Main")).Tap();
  ui.Pump();
  CHECK(tabs->SelectedIndex() == 0);
  CHECK(nav->Depth() == 3);
  CHECK(step2->IsVisible());
  CHECK(!second_tab->IsVisible());

  // PopToRoot returns to home cleanly.
  CHECK(nav->PopToRoot());
  ui.Pump();
  CHECK(nav->Depth() == 1);
  CHECK(home->IsVisible());

  // Replace root via SetViewControllers.
  auto new_root = HxMake<InstrumentedController>("NewRoot");
  nav->SetViewControllers({new_root});
  ui.Pump();
  CHECK(nav->Depth() == 1);
  CHECK(nav->RootViewController() == new_root);
  CHECK(new_root->IsVisible());
  CHECK(ui.Find(UiSelector::Text("NewRoot")).Exists());
}

void TestSplitView() {
  auto split = HxMake<HxSplitView>(Axis::Horizontal);
  split->SetFrame(Frame{.width = 600.0F, .height = 300.0F});

  auto left = HxMake<HxLabel>("LeftPane");
  auto right = HxMake<HxLabel>("RightPane");
  split->AddPane(left, {.frame = {.width = 200.0F, .min_width = 100.0F}, .grow = Grow{0.0F}});
  split->AddPane(right, {.frame = {.min_width = 100.0F}, .grow = Grow{1.0F}});

  HxApplication app{split};
  UiTest ui(app, TestOptions({640.0F, 360.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  CHECK(ui.Find(UiSelector::Text("LeftPane")).Exists());
  CHECK(ui.Find(UiSelector::Text("RightPane")).Exists());
  CHECK(split->PaneConfig(0).frame.width == std::optional<float>{200.0F});

  split->SetPaneConfig(0, {.frame = {.width = 260.0F, .min_width = 100.0F}, .grow = Grow{0.0F}});
  ui.Pump();
  CHECK(split->PaneConfig(0).frame.width == std::optional<float>{260.0F});
}

void TestScrollViewAdaptiveTabsAndMountRoot() {
  // 1. Pre-mount HxScrollView::ScrollTo() flushes cleanly on mount via HxMountRoot().
  HxRef<HxScrollView> captured_scroll;
  {
    HxApplication app([&captured_scroll] {
      auto scroll = HxMake<HxScrollView>(Axis::Vertical);
      scroll->SetFrame(Frame{.width = 320.0F, .height = 160.0F});
      auto content = scroll->EmplaceContent<HxVStack>(4.0F);
      for (int i = 0; i < 30; ++i) {
        auto row = content->Emplace<HxLabel>("Line " + std::to_string(i));
        row->SetFrame(Frame{.height = 30.0F});
      }
      CHECK(!scroll->ScrollTo(120.0F)); // Queued pre-mount.
      captured_scroll = scroll;
      return scroll;
    });

    UiTest ui(app, TestOptions({400.0F, 300.0F}));
    ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
    ui.Pump();

    CHECK(captured_scroll != nullptr);
    CHECK(captured_scroll->IsMounted());
    CHECK(captured_scroll->Offset() >= 115.0F && captured_scroll->Offset() <= 125.0F);

    CHECK(captured_scroll->ScrollBy(40.0F));
    ui.Pump();
    CHECK(captured_scroll->Offset() >= 155.0F && captured_scroll->Offset() <= 165.0F);
  }

  // 2. Adaptive HxTabBarController + HxNavigationController PopTo/ReplaceTop + Post/Overlays.
  const ImageVariant check_icon = ImageResource("huxerui", "images/check");
  auto page_a = HxMake<InstrumentedController>("PageA");
  auto page_b = HxMake<InstrumentedController>("PageB");
  auto page_c = HxMake<InstrumentedController>("PageC");
  auto tab_two = HxMake<InstrumentedController>("TabTwo");

  int posted_count = 0;
  page_a->Post([&posted_count] { ++posted_count; });

  auto nav = HxMake<HxNavigationController>(page_a);
  nav->SetNavigationStyle(NavigationStyle{.motion = PageTransition{}});
  auto tabs = HxMake<HxTabBarController>(HxTabBarPlacement::Adaptive);
  tabs->SetTabs({
      {.title = "Browse", .icon = check_icon, .controller = nav},
      {.title = "Profile", .icon = check_icon, .controller = tab_two},
  });

  HxApplication app([tabs] { return tabs; });
  UiTest ui(app, TestOptions({420.0F, 640.0F}));
  ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
  ui.Pump();

  CHECK(posted_count == 1);
  CHECK(page_a->IsVisible());

  // Transition Adaptive tab bar across Compact -> Medium -> Expanded viewport classes.
  ui.SetWindowMetrics({.viewport = {720.0F, 640.0F}});
  ui.Pump();
  ui.SetWindowMetrics({.viewport = {1100.0F, 640.0F}});
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("Browse")).Exists());
  CHECK(ui.Find(UiSelector::Text("Profile")).Exists());

  // Push PageB -> PageC, ReplaceTop with PageD, then PopTo(PageA).
  nav->Push(page_b);
  nav->Push(page_c);
  ui.Pump();
  CHECK(nav->Depth() == 3);
  CHECK(page_c->IsVisible());

  auto page_d = HxMake<InstrumentedController>("PageD");
  nav->ReplaceTop(page_d);
  ui.Pump();
  CHECK(nav->Depth() == 3);
  CHECK(nav->TopViewController() == page_d);
  CHECK(page_d->IsVisible());
  CHECK(!page_c->IsMounted());

  CHECK(nav->PopTo(page_a));
  ui.Pump();
  CHECK(nav->Depth() == 1);
  CHECK(page_a->IsVisible());

  // Test PresentBottomSheet, standalone HxViewController::SetView(), ShowAlert, and ShowPopupAt.
  auto standalone_vc = HxMake<HxViewController>();
  standalone_vc->SetView(HxMake<HxLabel>("StandaloneSheet"));
  const LayerId sheet_id = page_a->PresentBottomSheet(standalone_vc);
  CHECK(sheet_id != 0);
  ui.Pump();
  CHECK(standalone_vc->IsMounted());
  CHECK(ui.Find(UiSelector::Text("StandaloneSheet")).Exists());
  CHECK(standalone_vc->Dismiss());
  ui.PumpUntil(
      [&] { return !standalone_vc->IsMounted(); },
      {.timeout = std::chrono::seconds(2), .step = std::chrono::milliseconds(16)}
  );

  // Verify SetSelectedIndex, boolean getters, and new weak-binding overloads compile and work.
  tabs->SetSelectedIndex(1);
  ui.Pump();
  CHECK(tabs->SelectedIndex() == 1);
  tabs->SetSelectedIndex(0);
  ui.Pump();
  CHECK(tabs->SelectedIndex() == 0);
  CHECK(!captured_scroll->ScrollsBothAxes());
  CHECK(!captured_scroll->FillsViewport());
  CHECK(captured_scroll->ShowsScrollBar());
  CHECK(!captured_scroll->ClipsChildren());
  auto test_slider = HxMake<HxSlider>(0.5F, 0.0F, 1.0F);
  test_slider->SetStep(0.1F);
  CHECK(test_slider->Step() == std::optional<float>{0.1F});
  test_slider->SetOnCommitted(page_a, [](InstrumentedController&, float) {});
  auto test_select = HxMake<HxSelect>(std::vector<StringVariant>{"A", "B"});
  test_select->SetOnExpandedChanged(page_a, [](InstrumentedController&, bool) {});

  int alert_confirmed = 0;
  const LayerId alert_id = page_a->ShowAlert("ConfirmAction", "Proceed?", "Accept", [&] { ++alert_confirmed; });
  CHECK(alert_id != 0);
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("ConfirmAction")).Exists());
  ui.Find(UiSelector::Text("Accept")).Tap();
  ui.PumpUntil(
      [&] { return alert_confirmed == 1; },
      {.timeout = std::chrono::seconds(1), .step = std::chrono::milliseconds(16)}
  );
  CHECK(alert_confirmed == 1);

  auto popup_view = HxMake<HxLabel>("QuickPopup");
  const LayerId popup_id = page_a->ShowPopupAt({120.0F, 120.0F}, popup_view);
  CHECK(popup_id != 0);
  ui.Pump();
  CHECK(ui.Find(UiSelector::Text("QuickPopup")).Exists());
  CHECK(page_a->DismissOverlay(popup_id));
  ui.PumpUntil(
      [&] { return !ui.Find(UiSelector::Text("QuickPopup")).Exists(); },
      {.timeout = std::chrono::seconds(2), .step = std::chrono::milliseconds(16)}
  );
}

class ThemeProbeController final : public HxViewController {
public:
  ThemeProbeController() { ++instances_created; }
  ~ThemeProbeController() override { ++destroyed_count; }

  static int instances_created;
  static int unload_count;
  static int destroyed_count;
  static Color last_observed_surface;

protected:
  void ViewDidLoad() override {
    auto root = HxMake<HxVStack>(8.0F);
    SetView(root);
    field_ = root->Emplace<HxTextField>("KeepMe");
    auto btn = root->Emplace<HxButton>("SwitchToHuxer");
    btn->SetOnClick([] { HxApplication::SetCurrentTheme(HxTheme::HuxerLight()); });
    root->Emplace<HxHostView>([] {
      last_observed_surface = UseTheme().colors.surface;
      return Text("ThemeProbe");
    });
  }

  void ViewDidUnload() override { ++unload_count; }

private:
  HxRef<HxTextField> field_;
};

int ThemeProbeController::instances_created = 0;
int ThemeProbeController::unload_count = 0;
int ThemeProbeController::destroyed_count = 0;
Color ThemeProbeController::last_observed_surface{};

void TestHxApplicationAndRuntimeTheme() {
  // Null root rejection.
  CHECK_THROWS(std::invalid_argument, HxApplication(HxRef<HxView>{}));
  CHECK_THROWS(std::invalid_argument, HxApplication(HxRef<HxViewController>{}));
  CHECK_THROWS(std::invalid_argument, HxTheme::Custom(std::function<ThemeDefinition()>{}));

  // HxApplication::Make<T>() with zero boilerplate + runtime SetTheme / SetCurrentTheme preserving mounted state.
  ThemeProbeController::instances_created = 0;
  ThemeProbeController::unload_count = 0;
  ThemeProbeController::destroyed_count = 0;
  const HxApplication app = HxApplication::Make<ThemeProbeController>(
      {.window = {.title = "ThemeTest"}},
      HxTheme::MaterialLight()
  );
  CHECK_THROWS(std::invalid_argument, app.SetTheme(HxTheme::None()));

  {
    UiTest ui(app, TestOptions({400.0F, 300.0F}));
    ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
    ui.Pump();
    CHECK(ThemeProbeController::instances_created == 1);
    CHECK(ui.Find(UiSelector::Value("KeepMe")).Exists());
    const Color light_surface = ThemeProbeController::last_observed_surface;

    // Runtime theme switch via app.SetTheme() updates Theme Environment without unmounting controller/field.
    app.SetTheme(HxTheme::MaterialDark());
    ui.Pump();
    CHECK(ThemeProbeController::unload_count == 0);
    CHECK(ui.Find(UiSelector::Value("KeepMe")).Exists());
    CHECK(ThemeProbeController::last_observed_surface != light_surface);

    // Runtime theme switch via static HxApplication::SetCurrentTheme() inside button click callback.
    ui.Find(UiSelector::Text("SwitchToHuxer")).Tap();
    ui.Pump();
    CHECK(ThemeProbeController::unload_count == 0);
    CHECK(ui.Find(UiSelector::Value("KeepMe")).Exists());
  }
  CHECK(ThemeProbeController::unload_count == 1);
  CHECK(ThemeProbeController::destroyed_count == 1);

  // Reusing the same HxApplication in a second UiTest constructs a fresh isolated root controller.
  {
    UiTest ui(app, TestOptions({400.0F, 300.0F}));
    ui.UpdateWindowLifecycleState(WindowLifecycleState::Active);
    ui.Pump();
    CHECK(ThemeProbeController::instances_created == 2);
  }

  // HxTheme::None() disables root theme wrapping and rejects runtime SetTheme().
  const HxApplication unstyled_app = HxApplication::Make<ThemeProbeController>({}, HxTheme::None());
  CHECK(unstyled_app.Theme().IsNone());
  {
    UiTest ui(unstyled_app, TestOptions({400.0F, 300.0F}));
    ui.Pump();
    CHECK_THROWS(std::logic_error, unstyled_app.SetTheme(HxTheme::MaterialDark()));
  }
}

} // namespace

int main() {
  struct TestCase {
    const char* name;
    void (*fn)();
  };

  const TestCase tests[] = {
      {"TestObjectWeakBindAndSignal", TestObjectWeakBindAndSignal},
      {"TestTreeOwnershipInvariants", TestTreeOwnershipInvariants},
      {"TestPreMountAndFineGrainedRecomposition", TestPreMountAndFineGrainedRecomposition},
      {"TestSiblingReorderSameFrameReparentAndVisibility", TestSiblingReorderSameFrameReparentAndVisibility},
      {"TestControlledWidgetsAndEscapeHatch", TestControlledWidgetsAndEscapeHatch},
      {"TestListViewRecyclingAndReloadItem", TestListViewRecyclingAndReloadItem},
      {"TestViewControllerLifecycleTasksAndOverlays", TestViewControllerLifecycleTasksAndOverlays},
      {"TestNavigationAndTabBarControllers", TestNavigationAndTabBarControllers},
      {"TestSplitView", TestSplitView},
      {"TestScrollViewAdaptiveTabsAndMountRoot", TestScrollViewAdaptiveTabsAndMountRoot},
      {"TestHxApplicationAndRuntimeTheme", TestHxApplicationAndRuntimeTheme},
  };

  int passed = 0;
  for (const auto& test : tests) {
    try {
      test.fn();
      std::cout << "[PASS] " << test.name << '\n';
      ++passed;
    } catch (const std::exception& error) {
      std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  std::cout << "All " << passed << " Lib-MVC test suites passed.\n";
  return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
