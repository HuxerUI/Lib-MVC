#include <huxerui/mvc/app.h>

#include <cstdint>
#include <mutex>
#include <stdexcept>

#include <huxerui/state.h>

namespace huxerui::mvc {

namespace detail {

struct AppThemeAccess {
  static std::optional<huxerui::ThemeDefinition> Resolve(const HxTheme& theme) {
    return theme.Resolve();
  }
};

struct HxAppConfig;

struct HxAppRuntimeState {
  std::function<huxerui::View()> content_factory;
  std::weak_ptr<HxAppConfig> config;
  mutable std::mutex mutex;
  HxTheme theme;
  std::optional<huxerui::ThemeDefinition> cached_theme;
  bool resolved = false;
  bool initial_none = false;
  huxerui::State<std::uint64_t> theme_revision;

  std::optional<huxerui::ThemeDefinition> ResolveCurrentTheme() {
    std::scoped_lock lock(mutex);
    if (!resolved) {
      cached_theme = AppThemeAccess::Resolve(theme);
      resolved = true;
    }
    return cached_theme;
  }

  void UpdateTheme(HxTheme next);
};

struct HxAppConfig {
  std::function<huxerui::View()> content_factory;
  mutable std::mutex mutex;
  HxTheme theme;
  std::weak_ptr<HxAppRuntimeState> active_runtime;
};

void HxAppRuntimeState::UpdateTheme(HxTheme next) {
  if (next.IsNone()) {
    throw std::invalid_argument("HuxerUI MVC SetTheme() requires a concrete HxTheme (not HxTheme::None())");
  }
  {
    std::scoped_lock lock(mutex);
    if (initial_none) {
      throw std::logic_error("HuxerUI MVC cannot apply SetTheme() to an application started with HxTheme::None()");
    }
    theme = next;
    cached_theme.reset();
    resolved = false;
  }
  if (auto owner = config.lock()) {
    std::scoped_lock lock(owner->mutex);
    owner->theme = std::move(next);
  }
  if (theme_revision.IsValid()) {
    ++theme_revision;
  }
}

namespace {

struct ViewRootBox {
  HxRef<HxView> root;
};

struct ControllerRootBox {
  HxRef<HxViewController> root;
};

[[huxerui::composable]]
huxerui::View RenderHxThemedRoot(std::shared_ptr<HxAppRuntimeState> runtime_state,
                                 std::function<huxerui::View()> content_factory) {
  (void)runtime_state->theme_revision.Get();
  huxerui::View content = content_factory();
  std::optional<huxerui::ThemeDefinition> resolved = runtime_state->ResolveCurrentTheme();
  if (!resolved) {
    return content;
  }
  return huxerui::Theme(std::move(*resolved), std::move(content));
}

[[huxerui::composable]]
huxerui::View RenderHxStaticThemedRoot(HxTheme theme, std::function<huxerui::View()> content_factory) {
  huxerui::View content = content_factory();
  std::optional<huxerui::ThemeDefinition> resolved = AppThemeAccess::Resolve(theme);
  if (!resolved) {
    return content;
  }
  return huxerui::Theme(std::move(*resolved), std::move(content));
}

} // namespace

[[huxerui::composable]]
huxerui::View MountRootView(std::function<HxRef<HxView>()> factory) {
  const auto box = huxerui::UseState(std::make_shared<ViewRootBox>()).Get();
  if (!box->root) {
    HxRef<HxView> created = factory ? factory() : HxRef<HxView>{};
    if (!created) {
      throw std::invalid_argument("HuxerUI MVC HxMountRoot() factory must not return null");
    }
    box->root = std::move(created);
  }
  return box->root->AsView();
}

[[huxerui::composable]]
huxerui::View MountRootController(std::function<HxRef<HxViewController>()> factory) {
  const auto box = huxerui::UseState(std::make_shared<ControllerRootBox>()).Get();
  if (!box->root) {
    HxRef<HxViewController> created = factory ? factory() : HxRef<HxViewController>{};
    if (!created) {
      throw std::invalid_argument("HuxerUI MVC HxMountRoot() factory must not return null");
    }
    box->root = std::move(created);
  }
  return box->root->AsView();
}

huxerui::AppOptions PrepareApplicationOptions(std::shared_ptr<HxAppConfig> config, huxerui::AppOptions options) {
  huxerui::ApplicationHook installer = [config = std::move(config)](huxerui::ApplicationContext& context) {
    auto runtime_state = std::make_shared<HxAppRuntimeState>();
    runtime_state->content_factory = config->content_factory;
    runtime_state->config = config;
    {
      std::scoped_lock lock(config->mutex);
      runtime_state->theme = config->theme;
      runtime_state->initial_none = config->theme.IsNone();
      config->active_runtime = runtime_state;
    }
    runtime_state->theme_revision = huxerui::State<std::uint64_t>{0};
    context.Provide(std::move(runtime_state));
  };
  options.application_hooks.insert(options.application_hooks.begin(), std::move(installer));
  return options;
}

huxerui::View DispatchApplicationRoot() {
  auto runtime_state = huxerui::UseService<HxAppRuntimeState>();
  return RenderHxThemedRoot(runtime_state, runtime_state->content_factory);
}

huxerui::WindowHandle OpenWindowView(std::function<huxerui::View()> content_factory, huxerui::WindowOptions options,
                                     std::optional<HxTheme> theme) {
  const huxerui::ApplicationHandle app = huxerui::UseApplication();
  if (theme.has_value()) {
    HxTheme explicit_theme = std::move(*theme);
    return app.OpenWindow(
        [explicit_theme = std::move(explicit_theme), content_factory = std::move(content_factory)]() -> huxerui::View {
          return RenderHxStaticThemedRoot(explicit_theme, content_factory);
        },
        std::move(options)
    );
  }

  std::shared_ptr<HxAppRuntimeState> runtime_state;
  try {
    runtime_state = huxerui::UseService<HxAppRuntimeState>();
  } catch (const std::logic_error&) {
    runtime_state.reset();
  }

  if (runtime_state) {
    return app.OpenWindow(
        [runtime_state = std::move(runtime_state), content_factory = std::move(content_factory)]() -> huxerui::View {
          return RenderHxThemedRoot(runtime_state, content_factory);
        },
        std::move(options)
    );
  }

  return app.OpenWindow(
      [content_factory = std::move(content_factory)]() -> huxerui::View {
        return RenderHxStaticThemedRoot(HxTheme::MaterialLight(), content_factory);
      },
      std::move(options)
  );
}

} // namespace detail

HxTheme::HxTheme(huxerui::ThemeDefinition definition)
    : preset_(Preset::MaterialLight), custom_definition_(std::move(definition)) {}

HxTheme HxTheme::Custom(std::function<huxerui::ThemeDefinition()> factory) {
  if (!factory) {
    throw std::invalid_argument("HuxerUI MVC HxTheme::Custom() factory must not be empty");
  }
  HxTheme theme(Preset::MaterialLight);
  theme.custom_factory_ = std::move(factory);
  return theme;
}

std::optional<huxerui::ThemeDefinition> HxTheme::Resolve() const {
  if (custom_definition_.has_value()) {
    return *custom_definition_;
  }
  if (custom_factory_) {
    return custom_factory_();
  }
  switch (preset_) {
    case Preset::MaterialLight:
      return huxerui::MaterialThemeDefinition();
    case Preset::MaterialDark:
      return huxerui::MaterialDarkThemeDefinition();
    case Preset::HuxerLight:
      return huxerui::HuxerThemeDefinition();
    case Preset::HuxerDark:
      return huxerui::HuxerDarkThemeDefinition();
    case Preset::None:
      return std::nullopt;
  }
  return huxerui::MaterialThemeDefinition();
}

huxerui::View HxMount(HxRef<HxView> root) {
  if (!root) {
    throw std::invalid_argument("HuxerUI MVC HxMount() view must not be null");
  }
  const std::uint64_t key = root->Id();
  return huxerui::Scope([root = std::move(root)]() -> huxerui::View { return root->AsView(); }).Key(key);
}

huxerui::View HxMount(HxRef<HxViewController> root) {
  if (!root) {
    throw std::invalid_argument("HuxerUI MVC HxMount() controller must not be null");
  }
  const std::uint64_t key = root->Id();
  return huxerui::Scope([root = std::move(root)]() -> huxerui::View { return root->AsView(); }).Key(key);
}

HxApplication::HxApplication(HxRef<HxView> root, huxerui::AppOptions options, HxTheme theme)
    : HxApplication(
          [root = [&]() {
            if (!root) {
              throw std::invalid_argument("HuxerUI MVC HxApplication root view must not be null");
            }
            return std::move(root);
          }()]() -> huxerui::View { return HxMount(root); },
          std::move(options),
          std::move(theme),
          PrivateTag{}
      ) {}

HxApplication::HxApplication(HxRef<HxViewController> root, huxerui::AppOptions options, HxTheme theme)
    : HxApplication(
          [root = [&]() {
            if (!root) {
              throw std::invalid_argument("HuxerUI MVC HxApplication root controller must not be null");
            }
            return std::move(root);
          }()]() -> huxerui::View { return HxMount(root); },
          std::move(options),
          std::move(theme),
          PrivateTag{}
      ) {}

HxApplication::HxApplication(std::function<huxerui::View()> content_factory, huxerui::AppOptions options,
                             HxTheme theme, PrivateTag)
    : config_([&]() {
        auto config = std::make_shared<detail::HxAppConfig>();
        config->content_factory = std::move(content_factory);
        config->theme = std::move(theme);
        return config;
      }()),
      application_(&detail::DispatchApplicationRoot,
                   detail::PrepareApplicationOptions(config_, std::move(options))) {}

HxApplication::~HxApplication() = default;

void HxApplication::SetTheme(HxTheme theme) const {
  if (theme.IsNone()) {
    throw std::invalid_argument("HuxerUI MVC SetTheme() requires a concrete HxTheme (not HxTheme::None())");
  }
  std::shared_ptr<detail::HxAppRuntimeState> active;
  {
    std::scoped_lock lock(config_->mutex);
    active = config_->active_runtime.lock();
    if (!active) {
      config_->theme = std::move(theme);
      return;
    }
  }
  active->UpdateTheme(std::move(theme));
}

HxTheme HxApplication::Theme() const {
  std::scoped_lock lock(config_->mutex);
  return config_->theme;
}

void HxApplication::SetCurrentTheme(HxTheme theme) {
  auto runtime_state = huxerui::UseService<detail::HxAppRuntimeState>();
  runtime_state->UpdateTheme(std::move(theme));
}

huxerui::WindowHandle HxOpenWindow(HxRef<HxView> root, huxerui::WindowOptions options, std::optional<HxTheme> theme) {
  if (!root) {
    throw std::invalid_argument("HuxerUI MVC HxOpenWindow() view must not be null");
  }
  return detail::OpenWindowView(
      [root = std::move(root)]() -> huxerui::View { return HxMount(root); },
      std::move(options),
      std::move(theme)
  );
}

huxerui::WindowHandle HxOpenWindow(HxRef<HxViewController> root, huxerui::WindowOptions options,
                                   std::optional<HxTheme> theme) {
  if (!root) {
    throw std::invalid_argument("HuxerUI MVC HxOpenWindow() controller must not be null");
  }
  return detail::OpenWindowView(
      [root = std::move(root)]() -> huxerui::View { return HxMount(root); },
      std::move(options),
      std::move(theme)
  );
}

} // namespace huxerui::mvc
