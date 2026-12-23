# Lib-MVC

Lib-MVC is an official imperative C++20 OOP UI library built on [HuxerUI](https://github.com/HuxerUI/HuxerUI) Core. It provides a UIKit / Qt Widgets / Android View style programming model—stateful views, layout containers, controlled widgets, virtualized cell recycling, view controllers, navigation stacks, tab bars, and overlays—while preserving HuxerUI's cross-platform rendering, fine-grained recomposition, and declarative interoperability.

- **Library ID**: `org.huxerui.lib.mvc`
- **CMake target**: `HuxerUI::MVC` (`huxerui_mvc`)
- **Headers**: `#include <huxerui/mvc.h>` (or granular `<huxerui/mvc/...>` sub-headers)
- **C++20 module**: `import huxerui.mvc;`
- **Namespace**: `huxerui::mvc` (every type and free function carries the `Hx` prefix, preventing symbol collisions when combining `using namespace huxerui;` and `using namespace huxerui::mvc;` across all platforms)
- **Zero consumer codegen**: consumer applications do **not** need `hcg` or `[[huxerui::composable]]` annotations, and `Lib-MVC` uses strictly public HuxerUI Core APIs.

## Integration

### CMake

Use CMake 3.20 or later with HuxerUI SDK 0.8.0+ and add **one** of the following calls after declaring your application target.

**Git tag**

```cmake
huxerui_use_library(your_app
    TARGET HuxerUI::MVC
    URL "https://github.com/HuxerUI/Lib-MVC.git"
    TAG "<release-tag>"
)
```

**Git commit**

```cmake
huxerui_use_library(your_app
    TARGET HuxerUI::MVC
    URL "https://github.com/HuxerUI/Lib-MVC.git"
    COMMIT "<full-40-char-sha>"
)
```

### mcpp (C++ modules)

In an mcpp project that depends on `huxerui.mvc`, import the module directly:

```cpp
import huxerui;
import huxerui.mvc;
```

## Quick start

Pure MVC applications need no manual `View App()` wrapper, `MaterialTheme`, or `HxMountRoot`. Declare a root `HxViewController` (or `HxView`) and register it with `HxApplication::Make<T>()`:

```cpp
#include <string>

#include <huxerui/mvc.h>

using namespace huxerui;
using namespace huxerui::mvc;

class CounterController final : public HxViewController {
protected:
  void ViewDidLoad() override {
    auto root = HxMake<HxVStack>(14.0F);
    SetView(root);
    root->SetPadding(24.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    root->Emplace<HxLabel>("HuxerUI Lib-MVC", TextRole::Title);
    count_label_ = root->Emplace<HxLabel>("Count: 0");

    auto increment = root->Emplace<HxButton>("+1");
    increment->SetOnClick(this, &CounterController::OnIncrement);
  }

private:
  void OnIncrement() {
    ++count_;
    count_label_->SetText("Count: " + std::to_string(count_));
  }

  int count_ = 0;
  HxRef<HxLabel> count_label_;
};

const HxApplication application = HxApplication::Make<CounterController>({
    .window = {
        .title = "Quickstart",
        .initial_size = {480.0F, 340.0F},
    },
});
```

## Core concepts

### Ownership, tree invariants, and leak-free events

- Allocate views, controllers, and observable models with `HxMake<T>(...)` (`HxRef<T>` = `std::shared_ptr<T>`, `HxWeak<T>` = `std::weak_ptr<T>`).
- Parents own children strongly (`HxRef<HxView>`), while children reference parents weakly (`HxWeak<HxView>`).
- Every `HxView` obeys a **strict single-parent constraint**: attaching an already-attached view via `Add()` or `Insert()` throws `std::logic_error`. Use `child->RemoveFromParent()` or `container->Adopt(child)` for intentional moves.
- Every view/controller event setter accepts a weak-receiver overload (`SetOnClick(this, &MyController::OnClick)` or `SetOnChanged(this, [](MyController& self, ...) { ... })`) backed by `HxWeakBind`. Callbacks automatically become safe no-ops after the receiver is destroyed—even when registered inside a subclass constructor.
- Programmatic setters (`SetText`, `SetChecked`, `SetValue`, `SetSelectedIndex`) update state without firing user-change callbacks.
- For Model-to-Controller multicast notifications, use `HxSignal<Args...>` with weak `Connect(this, ...)` and optional `HxScopedConnection`.

### Fine-grained recomposition and pre-mount safety

- Every `HxView` owns an isolated `huxerui::Scope` and a lazily bound revision `State`. Calling `label->SetText(...)` recomposes **only that leaf**, leaving ancestors and siblings untouched.
- `HxContainer` automatically attaches `.Key(child->Id())` to every child so insertions, removals, and `Move(from, to)` reorderings preserve keyboard focus, IME composition, and scroll offsets.
- All properties and imperative actions (`RequestFocus()`, `ScrollTo()`, `ScrollToItem()`, `Launch()`, `LaunchWhileVisible()`, `Post()`) are safe to call **before mount** and before `RunApplication()`. Pending actions queue cleanly and flush inside `Lifecycle` setup once mounted.

### Controlled widgets and layouts

- **Layouts**: `HxContainer`, `HxVStack`, `HxHStack`, `HxZStack`, `HxFlowView`, `HxSplitView` (with per-pane `HxSplitPaneConfig`), `HxScrollView` (single or dual axis), `HxSpacer`, `HxDivider`, `HxHostView`.
- **Display & interactive controls**: `HxLabel`, `HxImageView`, `HxCanvasView`, `HxButton`, `HxIconButton`, `HxChip`, `HxTextField` (internally manages `TextEditingValue`, IME, validation, and optional `SetInputFilter`), `HxSwitch`, `HxCheckbox`, `HxRadioButton`, `HxSlider`, `HxSegmentedControl`, `HxSelect`, `HxProgressBar`, `HxProgressCircle`.

### Virtualized lists with cell recycling

`HxListView` wraps HuxerUI Core `VirtualList` and maintains a per-`view_type` recycling pool of `HxListCell` instances:

- Implement `HxListDataSource` or pass lambdas to `HxLambdaListDataSource` (`item_count`, `item_id`, `view_type`, `create_cell`, `bind_cell`).
- Offscreen evicted cells automatically call `PrepareForReuse()` and return to the pool; scrolling rebinds leaf views in place without allocating new view subtrees.
- `ReloadItem(index)` rebinds a single realized row in place so only mutated leaf views inside that cell recompose.

### Controllers, navigation, tasks, and overlays

- **`HxViewController`** separates mounted lifetime (`LoadView` → `ViewDidLoad` → `ViewDidUnload`) from foreground visibility (`ViewDidAppear` / `ViewDidDisappear`), and can also be instantiated directly with `HxMake<HxViewController>()` + `SetView(root)`.
- **Dual coroutine scopes**: `Launch(...)` runs for the controller's mounted lifetime (surviving background tabs and pushed pages); `LaunchWhileVisible(...)` cancels automatically on `ViewDidDisappear()`.
- **Overlays**: `ShowToast`, `ShowSnackBar`, `ShowAlert`, `PresentDialog` (with themed surface wrapper by default via `HxDialogPresentationOptions::themed_surface`), `PresentBottomSheet`, `Present`, `ShowPopup`/`ShowPopupAt`, `ShowMenu`/`ShowMenuAt`, `DismissOverlay`, and modal `Dismiss()`.
- **`HxNavigationController`**: backed by Core routed `NavigationStack` + an isolated sibling `TopAppBar` scope (updating `SetTitle()` refreshes only the bar without recomposing page content) with predictive Back synchronization.
- **`HxTabBarController`**: backed by Core `IndexedPages` with `Top` (`Tabs`), `Bottom` (`NavigationBar`), `Side` / `SideExpanded` (`NavigationPane`), and `Adaptive` (`UseViewportClass()`) placements, propagating visibility cleanly to nested controllers.

### Theming, multi-window, and declarative interop

- **`HxTheme`**: lazy theme descriptor (`MaterialLight()`, `MaterialDark()`, `HuxerLight()`, `HuxerDark()`, `Custom(...)`, `None()`) with zero static-initialization overhead. Switch themes at runtime without unmounting views via `HxApplication::SetCurrentTheme(...)` or `app.SetTheme(...)`.
- **`HxOpenWindow`**: open secondary native windows directly from a `RootType`, factory, or `HxRef`, automatically inheriting and tracking the active `HxApplication` theme.
- **Bidirectional interop**:
  - Embed imperative views/controllers inside declarative HuxerUI trees via `view->AsView()`, `controller->AsView()`, `HxMount(...)`, or `HxMountRoot(...)`.
  - Embed arbitrary declarative `huxerui::View` / factories inside imperative trees via `HxHostView`.
  - Attach any Core or third-party `Lib-*` modifiers and typed events via `SetModifiers(...)`, `AddModifiers(...)`, and `AddEventHandler<EventKey>(...)`.

## Headers

Include `<huxerui/mvc.h>` for the complete library, or include granular sub-headers:

| Header | Contents |
| --- | --- |
| `<huxerui/mvc/object.h>` | `HxRef`, `HxWeak`, `HxObject`, `HxMake`, `HxWeakBind`, `HxConnection`, `HxScopedConnection`, `HxSignal` |
| `<huxerui/mvc/task_bag.h>` | `HxTaskToken`, `HxTaskBag` |
| `<huxerui/mvc/view.h>` | `HxVisibility`, `HxView` |
| `<huxerui/mvc/layouts.h>` | `HxContainer`, `HxVStack`, `HxHStack`, `HxZStack`, `HxFlowView`, `HxSplitPaneConfig`, `HxSplitView`, `HxScrollView`, `HxSpacer`, `HxDivider`, `HxHostView` |
| `<huxerui/mvc/controls.h>` | `HxLabel`, `HxImageView`, `HxCanvasView`, `HxButton`, `HxIconButton`, `HxChip`, `HxTextField`, `HxSwitch`, `HxCheckbox`, `HxRadioButton`, `HxSlider`, `HxSegmentedControl`, `HxSelect`, `HxProgressBar`, `HxProgressCircle` |
| `<huxerui/mvc/list_view.h>` | `HxListCell`, `HxListDataSource`, `HxLambdaListDataSource`, `HxListView` |
| `<huxerui/mvc/overlay.h>` | `HxModalStyle`, `HxDialogPresentationOptions`, `HxOverlayHost` |
| `<huxerui/mvc/view_controller.h>` | `HxNavigationItem`, `HxViewController` |
| `<huxerui/mvc/navigation.h>` | `HxNavigationController`, `HxTabBarPlacement`, `HxTabItem`, `HxTabBarController` |
| `<huxerui/mvc/app.h>` | `HxTheme`, `HxMount`, `HxMountRoot`, `HxApplication`, `HxOpenWindow` |

## Examples

Three multi-platform example applications live under `examples/`:

| Example | Description |
| --- | --- |
| [`examples/quickstart`](examples/quickstart) | Minimal ~65-line counter and greeting app using `HxApplication::Make<T>()` and `HxWeakBind`. |
| [`examples/notes`](examples/notes) | Full Model / View / Controller master-detail notes app (`NoteStore` with `HxSignal`, `NoteRowCell` & `NoteEditorView`, `HxSplitView`, `HxListView::ReloadItem()`, debounced async autosave, `ShowAlert()`, live theme switching, and `HxOpenWindow()`). |
| [`examples/preview`](examples/preview) | Kitchen-sink showcase covering widgets, `HxNavigationController`, `HxTabBarController`, overlays, virtual list recycling, `HxSplitView`, live theming, and declarative interoperability. |

Build or run any example from the repository root with the `huxerui` CLI:

```sh
huxerui build macos -e quickstart
huxerui run macos -e notes
huxerui run macos -e preview
```

## Testing

Standalone desktop CMake builds enable the windowless `HuxerUI::testing` (`UiTest`) verification suite (`huxerui_mvc_tests`) by default:

```sh
cmake -G Ninja -S . -B build -DHUXERUI_HOME=/path/to/HuxerUI
cmake --build build
ctest --test-dir build --output-on-failure
```

Because `HxApplication` converts implicitly to `const huxerui::Application&`, MVC controllers and views test directly with `UiTest`:

```cpp
auto controller = HxMake<CounterController>();
HxApplication app{controller};
UiTest ui(app);
ui.Find(UiSelector::Text("+1")).Tap();
ui.Pump();
```
