#pragma once

/// @file
/// @brief Zero-boilerplate application entry point, lazy theme selection, multi-window opening, and root mount helpers.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/app.h> and link HuxerUI::MVC. Pure MVC applications declare one process-level
/// const HxApplication (no manual View App() wrapper, MaterialTheme, or HxMountRoot needed) and open secondary windows
/// via HxOpenWindow(). Declarative applications embedding isolated MVC islands can use HxMount() and HxMountRoot().

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include <huxerui/app.h>
#include <huxerui/theme.h>
#include <huxerui/view.h>
#include <huxerui/window.h>

#include <huxerui/mvc/object.h>
#include <huxerui/mvc/view.h>
#include <huxerui/mvc/view_controller.h>

namespace huxerui::mvc {

class HxTheme;

namespace detail {

struct AppThemeAccess;
struct HxAppConfig;

huxerui::View MountRootView(std::function<HxRef<HxView>()> factory);
huxerui::View MountRootController(std::function<HxRef<HxViewController>()> factory);
huxerui::AppOptions PrepareApplicationOptions(std::shared_ptr<HxAppConfig> config, huxerui::AppOptions options);
huxerui::View DispatchApplicationRoot();
huxerui::WindowHandle OpenWindowView(std::function<huxerui::View()> content_factory, huxerui::WindowOptions options,
                                     std::optional<HxTheme> theme);

} // namespace detail

/// @brief Lightweight root theme descriptor resolved lazily during composition without static-initialization overhead.
///
/// Safe to construct at namespace scope before main(): built-in presets store only an enum value until a window first
/// composes. Pass HxTheme::None() at startup to omit automatic root theme wrapping.
/// @code{.cpp}
/// const HxApplication application = HxApplication::Make<MainController>(
///     {.window = {.title = "Demo", .initial_size = {860.0F, 620.0F}}},
///     HxTheme::MaterialDark()
/// );
/// @endcode
class HxTheme final {
public:
  /// @brief Built-in HuxerUI theme presets.
  enum class Preset {
    /// Material Design light theme (default).
    MaterialLight,
    /// Material Design dark theme.
    MaterialDark,
    /// Huxer Design light theme.
    HuxerLight,
    /// Huxer Design dark theme.
    HuxerDark,
    /// Disables automatic root theme wrapping.
    None,
  };

  /// @brief Creates a theme descriptor selecting a built-in HuxerUI theme preset.
  /// @param preset Built-in theme preset (defaults to MaterialLight).
  HxTheme(Preset preset = Preset::MaterialLight) noexcept : preset_(preset) {}

  /// @brief Creates a theme descriptor wrapping an explicit Core ThemeDefinition.
  /// @param definition Core ThemeDefinition applied at the root.
  explicit HxTheme(huxerui::ThemeDefinition definition);

  /// @brief Selects the built-in Material light theme.
  /// @return HxTheme descriptor for MaterialTheme.
  static HxTheme MaterialLight() noexcept {
    return HxTheme(Preset::MaterialLight);
  }

  /// @brief Selects the built-in Material dark theme.
  /// @return HxTheme descriptor for MaterialDarkTheme.
  static HxTheme MaterialDark() noexcept {
    return HxTheme(Preset::MaterialDark);
  }

  /// @brief Selects the built-in Huxer light theme.
  /// @return HxTheme descriptor for HuxerTheme.
  static HxTheme HuxerLight() noexcept {
    return HxTheme(Preset::HuxerLight);
  }

  /// @brief Selects the built-in Huxer dark theme.
  /// @return HxTheme descriptor for HuxerDarkTheme.
  static HxTheme HuxerDark() noexcept {
    return HxTheme(Preset::HuxerDark);
  }

  /// @brief Disables automatic root theme wrapping at application startup.
  /// @return HxTheme descriptor leaving theme management to application views or external libraries.
  static HxTheme None() noexcept {
    return HxTheme(Preset::None);
  }

  /// @brief Creates a custom theme descriptor from an explicit Core ThemeDefinition.
  /// @param definition Explicit Core ThemeDefinition.
  /// @return HxTheme descriptor applying definition.
  static HxTheme Custom(huxerui::ThemeDefinition definition) {
    return HxTheme(std::move(definition));
  }

  /// @brief Creates a lazily evaluated custom theme descriptor safe for namespace-scope initialization.
  /// @param factory Non-empty callable returning a Core ThemeDefinition on first window composition.
  /// @return HxTheme descriptor invoking factory lazily.
  /// @throws std::invalid_argument If factory is empty.
  static HxTheme Custom(std::function<huxerui::ThemeDefinition()> factory);

  /// @brief Reports whether this descriptor disables automatic root theming.
  /// @return True when constructed with Preset::None / HxTheme::None().
  bool IsNone() const noexcept {
    return preset_ == Preset::None && !custom_definition_.has_value() && !custom_factory_;
  }

private:
  std::optional<huxerui::ThemeDefinition> Resolve() const;

  Preset preset_ = Preset::MaterialLight;
  std::optional<huxerui::ThemeDefinition> custom_definition_;
  std::function<huxerui::ThemeDefinition()> custom_factory_;

  friend struct detail::AppThemeAccess;
};

/// @brief Retains a strong reference to an existing HxView for the lifetime of the returned declarative View.
///
/// Useful when embedding an imperative HxView island inside a declarative HuxerUI application.
/// @param root Non-null HxView to retain and render.
/// @return Declarative View keeping root alive while mounted.
/// @throws std::invalid_argument If root is null.
huxerui::View HxMount(HxRef<HxView> root);

/// @brief Retains a strong reference to an existing HxViewController for the lifetime of the returned declarative View.
///
/// Useful when embedding an imperative HxViewController island inside a declarative HuxerUI application.
/// @param root Non-null HxViewController to retain and render.
/// @return Declarative View keeping root alive while mounted.
/// @throws std::invalid_argument If root is null.
huxerui::View HxMount(HxRef<HxViewController> root);

/// @brief Lazily creates and retains one root HxView or HxViewController per mounted window Scope.
///
/// Useful when embedding an isolated MVC root inside a declarative HuxerUI View tree.
/// @tparam Factory Callable returning an HxRef convertible to HxRef<HxView> or HxRef<HxViewController>.
/// @param factory Factory invoked once when the window Scope first mounts.
/// @return Declarative View owning the created root for the Scope's lifetime.
template <class Factory>
  requires std::constructible_from<std::decay_t<Factory>, Factory&&> && std::invocable<std::decay_t<Factory>&> &&
           (std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxView>> ||
            std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxViewController>>)
huxerui::View HxMountRoot(Factory&& factory) {
  using StoredFactory = std::decay_t<Factory>;
  using Result = std::invoke_result_t<StoredFactory&>;
  auto shared_factory = std::make_shared<StoredFactory>(std::forward<Factory>(factory));
  if constexpr (std::convertible_to<Result, HxRef<HxViewController>>) {
    return detail::MountRootController(
        [shared_factory = std::move(shared_factory)]() -> HxRef<HxViewController> { return std::invoke(*shared_factory); }
    );
  } else {
    return detail::MountRootView(
        [shared_factory = std::move(shared_factory)]() -> HxRef<HxView> { return std::invoke(*shared_factory); }
    );
  }
}

/// @brief Process-level MVC application declaration wrapping HuxerUI Core Application with automatic mounting and theme.
///
/// Declare one stable instance at namespace scope for platform shells and RunApplication(), or construct a local
/// instance directly inside HuxerUI UiTest fixtures without writing a declarative root View function or HxMountRoot().
/// @code{.cpp}
/// const huxerui::mvc::HxApplication application = huxerui::mvc::HxApplication::Make<MainController>({
///     .window = {.title = "My App", .initial_size = {860.0F, 620.0F}},
/// });
/// @endcode
class HxApplication final {
public:
  HxApplication(const HxApplication&) = delete;
  HxApplication& operator=(const HxApplication&) = delete;
  HxApplication(HxApplication&&) = delete;
  HxApplication& operator=(HxApplication&&) = delete;
  ~HxApplication();

  /// @brief Creates an application constructing a fresh default-constructible root HxView or HxViewController per window.
  /// @tparam RootType Concrete class derived from HxView or HxViewController that is default-constructible.
  /// @param options Core application and initial window options.
  /// @param theme Root theme descriptor (defaults to HxTheme::MaterialLight()).
  /// @return Newly constructed HxApplication owning the underlying Core Application registration.
  template <class RootType>
    requires(std::derived_from<RootType, HxView> || std::derived_from<RootType, HxViewController>) &&
            std::default_initializable<RootType>
  static HxApplication Make(huxerui::AppOptions options = {}, HxTheme theme = HxTheme::MaterialLight()) {
    return HxApplication(std::in_place_type<RootType>, std::move(options), std::move(theme));
  }

  /// @brief Constructs an application creating a fresh RootType instance for each mounted window.
  /// @tparam RootType Concrete class derived from HxView or HxViewController that is default-constructible.
  /// @param tag Standard in-place type tag selecting RootType.
  /// @param options Core application and initial window options.
  /// @param theme Root theme descriptor (defaults to HxTheme::MaterialLight()).
  template <class RootType>
    requires(std::derived_from<RootType, HxView> || std::derived_from<RootType, HxViewController>) &&
            std::default_initializable<RootType>
  explicit HxApplication(std::in_place_type_t<RootType> tag, huxerui::AppOptions options = {},
                         HxTheme theme = HxTheme::MaterialLight())
      : HxApplication([] { return HxMake<RootType>(); }, std::move(options), std::move(theme)) {
    (void)tag;
  }

  /// @brief Constructs an application from a factory returning a root HxView or HxViewController per mounted window.
  ///
  /// Preferred for multi-window production applications because each window receives an isolated root instance.
  /// @tparam Factory Callable returning an HxRef convertible to HxRef<HxView> or HxRef<HxViewController>.
  /// @param root_factory Factory invoked lazily when each window first composes.
  /// @param options Core application and initial window options.
  /// @param theme Root theme descriptor (defaults to HxTheme::MaterialLight()).
  template <class Factory>
    requires std::constructible_from<std::decay_t<Factory>, Factory&&> && std::invocable<std::decay_t<Factory>&> &&
             (std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxView>> ||
              std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxViewController>>)
  explicit HxApplication(Factory&& root_factory, huxerui::AppOptions options = {},
                         HxTheme theme = HxTheme::MaterialLight())
      : HxApplication(
            [factory = std::make_shared<std::decay_t<Factory>>(std::forward<Factory>(root_factory))]() -> huxerui::View {
              return HxMountRoot([factory]() { return std::invoke(*factory); });
            },
            std::move(options),
            std::move(theme),
            PrivateTag{}
        ) {}

  /// @brief Constructs an application hosting an existing HxView instance (intended for single-window apps and UiTest).
  /// @param root Non-null HxView retained for this application's lifetime.
  /// @param options Core application and initial window options.
  /// @param theme Root theme descriptor (defaults to HxTheme::MaterialLight()).
  /// @throws std::invalid_argument If root is null.
  explicit HxApplication(HxRef<HxView> root, huxerui::AppOptions options = {},
                         HxTheme theme = HxTheme::MaterialLight());

  /// @brief Constructs an application hosting an existing HxViewController (intended for single-window apps and UiTest).
  /// @param root Non-null HxViewController retained for this application's lifetime.
  /// @param options Core application and initial window options.
  /// @param theme Root theme descriptor (defaults to HxTheme::MaterialLight()).
  /// @throws std::invalid_argument If root is null.
  explicit HxApplication(HxRef<HxViewController> root, huxerui::AppOptions options = {},
                         HxTheme theme = HxTheme::MaterialLight());

  /// @brief Updates this application's root theme and triggers in-place theme recomposition without unmounting views.
  ///
  /// Safe to call before RunApplication(), during runtime callbacks, or inside UiTest fixtures.
  /// @param theme Concrete HxTheme to apply (must not be HxTheme::None()).
  /// @throws std::invalid_argument If theme is HxTheme::None().
  void SetTheme(HxTheme theme) const;

  /// @brief Returns the currently configured theme descriptor for this application.
  /// @return Copy of the active HxTheme descriptor.
  HxTheme Theme() const;

  /// @brief Updates the active theme of the currently running HxApplication from any UI-thread callback.
  ///
  /// Preserves mounted HxView and HxViewController state while updating the root Theme Environment in place across all
  /// windows inheriting the application theme.
  /// @param theme Concrete HxTheme to apply (must not be HxTheme::None()).
  /// @throws std::invalid_argument If theme is HxTheme::None().
  /// @throws std::logic_error If no HxApplication Runtime is currently active.
  static void SetCurrentTheme(HxTheme theme);

  /// @brief Returns the underlying Core Application declaration managed by this HxApplication.
  /// @return Const reference to the owned huxerui::Application.
  const huxerui::Application& CoreApplication() const noexcept {
    return application_;
  }

  /// @brief Implicitly converts to const huxerui::Application& for seamless use with HuxerUI::testing::UiTest.
  /// @return Const reference to the owned huxerui::Application.
  operator const huxerui::Application&() const noexcept {
    return application_;
  }

private:
  struct PrivateTag {};

  HxApplication(std::function<huxerui::View()> content_factory, huxerui::AppOptions options, HxTheme theme,
                PrivateTag);

  std::shared_ptr<detail::HxAppConfig> config_;
  huxerui::Application application_;
};

/// @brief Opens a new native window hosting an existing HxView without manual HxMount() or Theme wrapping.
/// @param root Non-null HxView to display in the new window.
/// @param options Initial native window options.
/// @param theme Optional window-specific theme override; std::nullopt inherits the active HxApplication theme.
/// @return WindowHandle controlling the newly opened window.
/// @throws std::invalid_argument If root is null or window options are invalid.
huxerui::WindowHandle HxOpenWindow(HxRef<HxView> root, huxerui::WindowOptions options = {},
                                   std::optional<HxTheme> theme = std::nullopt);

/// @brief Opens a new native window hosting an existing HxViewController without manual HxMount() or Theme wrapping.
/// @param root Non-null HxViewController to display in the new window.
/// @param options Initial native window options.
/// @param theme Optional window-specific theme override; std::nullopt inherits the active HxApplication theme.
/// @return WindowHandle controlling the newly opened window.
/// @throws std::invalid_argument If root is null or window options are invalid.
huxerui::WindowHandle HxOpenWindow(HxRef<HxViewController> root, huxerui::WindowOptions options = {},
                                   std::optional<HxTheme> theme = std::nullopt);

/// @brief Opens a new native window lazily constructing a root HxView or HxViewController via factory.
/// @tparam Factory Callable returning an HxRef convertible to HxRef<HxView> or HxRef<HxViewController>.
/// @param root_factory Factory invoked when the new window first composes.
/// @param options Initial native window options.
/// @param theme Optional window-specific theme override; std::nullopt inherits the active HxApplication theme.
/// @return WindowHandle controlling the newly opened window.
template <class Factory>
  requires std::constructible_from<std::decay_t<Factory>, Factory&&> && std::invocable<std::decay_t<Factory>&> &&
           (std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxView>> ||
            std::convertible_to<std::invoke_result_t<std::decay_t<Factory>&>, HxRef<HxViewController>>)
huxerui::WindowHandle HxOpenWindow(Factory&& root_factory, huxerui::WindowOptions options = {},
                                   std::optional<HxTheme> theme = std::nullopt) {
  auto shared_factory = std::make_shared<std::decay_t<Factory>>(std::forward<Factory>(root_factory));
  return detail::OpenWindowView(
      [shared_factory = std::move(shared_factory)]() -> huxerui::View {
        return HxMountRoot([shared_factory]() { return std::invoke(*shared_factory); });
      },
      std::move(options),
      std::move(theme)
  );
}

/// @brief Opens a new native window creating a fresh default-constructible RootType instance.
/// @tparam RootType Concrete class derived from HxView or HxViewController that is default-constructible.
/// @param options Initial native window options.
/// @param theme Optional window-specific theme override; std::nullopt inherits the active HxApplication theme.
/// @return WindowHandle controlling the newly opened window.
template <class RootType>
  requires(std::derived_from<RootType, HxView> || std::derived_from<RootType, HxViewController>) &&
          std::default_initializable<RootType>
huxerui::WindowHandle HxOpenWindow(huxerui::WindowOptions options = {}, std::optional<HxTheme> theme = std::nullopt) {
  return HxOpenWindow([] { return HxMake<RootType>(); }, std::move(options), std::move(theme));
}

} // namespace huxerui::mvc
