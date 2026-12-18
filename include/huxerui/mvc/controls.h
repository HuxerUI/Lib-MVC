#pragma once

/// @file
/// @brief Imperative wrappers around HuxerUI Core display and controlled interactive widgets.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/controls.h> and link HuxerUI::MVC. Controlled widgets (such as HxTextField,
/// HxSwitch, HxCheckbox, HxRadioButton, HxSlider, HxSegmentedControl, and HxSelect) manage their authoritative Core
/// state internally so interactive editing works out of the box, while programmatic setters update state without
/// firing user-change callbacks.

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <huxerui/color.h>
#include <huxerui/external_texture.h>
#include <huxerui/paint.h>
#include <huxerui/resource.h>
#include <huxerui/text.h>
#include <huxerui/text_input.h>
#include <huxerui/validation.h>
#include <huxerui/view.h>

#include <huxerui/mvc/view.h>

namespace huxerui::mvc {

/// @brief Displays plain, localized, or attributed text backed by HuxerUI Core Text.
/// @code{.cpp}
/// auto label = HxMake<HxLabel>("Welcome", huxerui::TextRole::Title);
/// label->SetTextColor(huxerui::Color::Rgb(31, 111, 235));
/// @endcode
class HxLabel : public HxView {
public:
  /// @brief Creates a label with optional text and typography role.
  /// @param text Initial literal or localized text.
  /// @param role Theme typography role used when no explicit TextStyle overrides it.
  explicit HxLabel(huxerui::StringVariant text = {}, huxerui::TextRole role = huxerui::TextRole::Body);

  /// @brief Creates a label displaying attributed rich text.
  /// @param attributed_text Styled paragraph runs.
  /// @param role Fallback typography role.
  explicit HxLabel(huxerui::AttributedText attributed_text, huxerui::TextRole role = huxerui::TextRole::Body);

  /// @brief Replaces the displayed text with a plain or localized string.
  /// @param text New text value.
  void SetText(huxerui::StringVariant text);

  /// @brief Replaces the displayed content with attributed text.
  /// @param attributed_text Styled paragraph runs.
  void SetAttributedText(huxerui::AttributedText attributed_text);

  /// @brief Returns the plain/localized text when not displaying attributed text, or empty StringVariant otherwise.
  /// @return Current StringVariant value, or default empty variant when attributed text is active.
  huxerui::StringVariant Text() const;

  /// @brief Returns the active attributed text if configured via SetAttributedText().
  /// @return Optional AttributedText value.
  std::optional<huxerui::AttributedText> AttributedText() const;

  /// @brief Sets the theme typography role.
  /// @param role Body, Label, or Title role.
  void SetRole(huxerui::TextRole role);

  /// @brief Returns the configured theme typography role.
  /// @return Current TextRole value.
  huxerui::TextRole Role() const noexcept {
    return role_;
  }

  /// @brief Overrides the resolved typography style.
  /// @param style Explicit TextStyle, or std::nullopt to follow the theme role.
  void SetTextStyle(std::optional<huxerui::TextStyle> style);

  /// @brief Returns the configured typography style override, if any.
  /// @return Optional TextStyle value.
  const std::optional<huxerui::TextStyle>& TextStyle() const noexcept {
    return style_;
  }

  /// @brief Sets a foreground color override applied via Core Foreground modifier.
  /// @param color Text foreground color, or std::nullopt to use theme/style color.
  void SetTextColor(std::optional<huxerui::Color> color);

  /// @brief Returns the configured foreground color override, if any.
  /// @return Optional Color value.
  const std::optional<huxerui::Color>& TextColor() const noexcept {
    return text_color_;
  }

  /// @brief Sets a font size override in logical pixels via Core FontSize modifier.
  /// @param size Font size in logical pixels, or std::nullopt to use theme/style size.
  void SetFontSize(std::optional<float> size);

  /// @brief Returns the configured font size override, if any.
  /// @return Optional font size in logical pixels.
  const std::optional<float>& FontSize() const noexcept {
    return font_size_;
  }

  /// @brief Configures text direction and optional locale shaping override.
  /// @param shaping Text shaping options, or std::nullopt for default shaping.
  void SetShaping(std::optional<huxerui::TextShapingOptions> shaping);

  /// @brief Sets horizontal paragraph alignment inside measured text bounds.
  /// @param align Horizontal TextAlign value.
  void SetTextAlign(huxerui::TextAlign align);

  /// @brief Returns the configured horizontal paragraph alignment.
  /// @return Current TextAlign value.
  huxerui::TextAlign TextAlign() const noexcept {
    return text_align_;
  }

  /// @brief Sets vertical paragraph alignment when given extra vertical space.
  /// @param align Vertical TextVerticalAlign value, or std::nullopt for default.
  void SetVerticalAlign(std::optional<huxerui::TextVerticalAlign> align);

  /// @brief Returns the configured vertical paragraph alignment override, if any.
  /// @return Optional TextVerticalAlign value.
  const std::optional<huxerui::TextVerticalAlign>& VerticalAlign() const noexcept {
    return vertical_align_;
  }

  /// @brief Limits the maximum number of visible lines (pass std::nullopt to clear the limit).
  /// @param maximum Positive maximum visible line count, or std::nullopt for unlimited wrapping.
  /// @throws std::invalid_argument If maximum is present and equal to zero.
  void SetLineLimit(std::optional<std::size_t> maximum);

  /// @brief Returns the configured maximum visible line limit, if any.
  /// @return Optional positive line count.
  const std::optional<std::size_t>& LineLimit() const noexcept {
    return line_limit_;
  }

  /// @brief Configures how overflowing text is clipped or ellipsized.
  /// @param overflow TextOverflow mode.
  void SetOverflow(huxerui::TextOverflow overflow);

  /// @brief Returns the configured text overflow policy.
  /// @return Current TextOverflow value.
  huxerui::TextOverflow Overflow() const noexcept {
    return overflow_;
  }

protected:
  huxerui::View BuildView() override;

private:
  std::variant<huxerui::StringVariant, huxerui::AttributedText> content_;
  huxerui::TextRole role_ = huxerui::TextRole::Body;
  std::optional<huxerui::TextStyle> style_;
  std::optional<huxerui::Color> text_color_;
  std::optional<float> font_size_;
  std::optional<huxerui::TextShapingOptions> shaping_;
  huxerui::TextAlign text_align_ = huxerui::TextAlign::Leading;
  std::optional<huxerui::TextVerticalAlign> vertical_align_;
  std::optional<std::size_t> line_limit_;
  huxerui::TextOverflow overflow_ = huxerui::TextOverflow::Clip;
};

/// @brief Displays an ImageVariant or ExternalTexture backed by HuxerUI Core Image.
class HxImageView : public HxView {
public:
  HxImageView() = default;

  /// @brief Creates an image view displaying the supplied image resource, vector, bitmap, or encoded asset.
  /// @param image Image source to render.
  explicit HxImageView(huxerui::ImageVariant image);

  /// @brief Creates an image view displaying a live ExternalTexture surface.
  /// @param texture Shared ExternalTexture instance.
  explicit HxImageView(std::shared_ptr<huxerui::ExternalTexture> texture);

  /// @brief Replaces the image source.
  /// @param image New ImageVariant source.
  void SetImage(huxerui::ImageVariant image);

  /// @brief Replaces the source with an ExternalTexture.
  /// @param texture Shared ExternalTexture instance.
  void SetTexture(std::shared_ptr<huxerui::ExternalTexture> texture);

  /// @brief Clears the image source so this view renders empty.
  void ClearImage();

  /// @brief Sets how source content scales into measured bounds.
  /// @param fit ImageFit scaling mode.
  void SetFit(huxerui::ImageFit fit);

  /// @brief Returns the configured image scaling mode override, if any.
  /// @return Optional ImageFit value.
  const std::optional<huxerui::ImageFit>& Fit() const noexcept {
    return fit_;
  }

  /// @brief Sets content alignment inside measured bounds.
  /// @param horizontal Horizontal alignment (excluding Stretch).
  /// @param vertical Vertical alignment (excluding Stretch).
  void SetAlignment(huxerui::HorizontalAlignment horizontal, huxerui::VerticalAlignment vertical);

  /// @brief Sets raster filtering mode for bitmap/encoded sources.
  /// @param sampling Raster sampling mode, or std::nullopt for default.
  void SetSampling(std::optional<huxerui::ImageSampling> sampling);

  /// @brief Sets a color tint for vector images and vector-backed image resources.
  /// @param tint Tint color, or std::nullopt to clear tinting.
  void SetTint(std::optional<huxerui::Color> tint);

  /// @brief Returns the configured vector tint color override, if any.
  /// @return Optional Color value.
  const std::optional<huxerui::Color>& Tint() const noexcept {
    return tint_;
  }

protected:
  huxerui::View BuildView() override;

private:
  std::variant<std::monostate, huxerui::ImageVariant, std::shared_ptr<huxerui::ExternalTexture>> source_;
  std::optional<huxerui::ImageFit> fit_;
  std::optional<std::pair<huxerui::HorizontalAlignment, huxerui::VerticalAlignment>> alignment_;
  std::optional<huxerui::ImageSampling> sampling_;
  std::optional<huxerui::Color> tint_;
};

/// @brief Custom 2D drawing surface backed by HuxerUI Core Canvas.
class HxCanvasView : public HxView {
public:
  HxCanvasView() = default;

  /// @brief Creates a canvas view with the supplied drawing callback.
  /// @param painter Platform-neutral painter invoked with PaintContext and logical size.
  explicit HxCanvasView(huxerui::CanvasPainter painter);

  /// @brief Replaces the drawing callback and invalidates this canvas.
  /// @param painter New CanvasPainter callback.
  void SetPainter(huxerui::CanvasPainter painter);

  /// @brief Requests a redraw of this canvas on the next frame.
  void Redraw();

protected:
  huxerui::View BuildView() override;

private:
  huxerui::CanvasPainter painter_;
};

/// @brief Labeled action button backed by HuxerUI Core Button.
///
/// Bind clicks using inherited HxView::SetOnClick(...) overloads.
class HxButton : public HxView {
public:
  /// @brief Creates a button with the specified label.
  /// @param label Literal or localized button label.
  explicit HxButton(huxerui::StringVariant label = {});

  /// @brief Updates the button's displayed label.
  /// @param label New literal or localized label.
  void SetLabel(huxerui::StringVariant label);

  /// @brief Returns the current button label.
  /// @return Current StringVariant label.
  const huxerui::StringVariant& Label() const noexcept {
    return label_;
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::StringVariant label_;
};

/// @brief Image-only action button with a required accessible label, backed by HuxerUI Core IconButton.
class HxIconButton : public HxView {
public:
  /// @brief Creates an icon button with an image and accessible semantic label.
  /// @param icon Image or vector icon to display.
  /// @param semantic_label Non-empty accessible label for screen readers.
  HxIconButton(huxerui::ImageVariant icon, huxerui::StringVariant semantic_label);

  /// @brief Replaces the displayed icon.
  /// @param icon New ImageVariant icon.
  void SetIcon(huxerui::ImageVariant icon);

  /// @brief Returns the currently configured button icon.
  /// @return Current ImageVariant value.
  const huxerui::ImageVariant& Icon() const noexcept {
    return icon_;
  }

  /// @brief Updates the accessible semantic label.
  /// @param semantic_label Non-empty accessible label.
  void SetSemanticLabel(huxerui::StringVariant semantic_label);

  /// @brief Returns the configured accessible semantic label.
  /// @return Current semantic label StringVariant.
  const huxerui::StringVariant& SemanticLabel() const noexcept {
    return semantic_label_;
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::ImageVariant icon_;
  huxerui::StringVariant semantic_label_;
};

/// @brief Compact action or selectable chip backed by HuxerUI Core Chip.
class HxChip : public HxView {
public:
  /// @brief Creates an action or selectable chip.
  /// @param label Chip text label.
  /// @param selected Optional initial selection state; std::nullopt creates a non-toggle action chip.
  explicit HxChip(huxerui::StringVariant label, std::optional<bool> selected = std::nullopt);

  /// @brief Creates an action or selectable chip with a leading icon.
  /// @param icon Leading image or vector icon.
  /// @param label Chip text label.
  /// @param selected Optional initial selection state.
  HxChip(huxerui::ImageVariant icon, huxerui::StringVariant label, std::optional<bool> selected = std::nullopt);

  /// @brief Updates the chip label.
  /// @param label New chip label.
  void SetLabel(huxerui::StringVariant label);

  /// @brief Returns the current chip label.
  /// @return Current StringVariant label.
  const huxerui::StringVariant& Label() const noexcept {
    return label_;
  }

  /// @brief Sets or clears the leading icon.
  /// @param icon Optional leading icon.
  void SetIcon(std::optional<huxerui::ImageVariant> icon);

  /// @brief Returns the configured leading icon, if any.
  /// @return Optional leading ImageVariant.
  const std::optional<huxerui::ImageVariant>& Icon() const noexcept {
    return icon_;
  }

  /// @brief Sets or clears controlled toggle selection state without firing OnChanged.
  /// @param selected True/false to enable toggle selection, or std::nullopt for an action chip.
  void SetSelected(std::optional<bool> selected);

  /// @brief Returns the current selection state, or std::nullopt when acting as an action chip.
  /// @return Optional boolean selection state.
  std::optional<bool> Selected() const noexcept {
    return selected_;
  }

  /// @brief Binds a callback invoked after user interaction changes selection state.
  /// @param handler Callback receiving the new selected state, or empty to clear.
  void SetOnChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver callback invoked after user interaction changes selection state.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::StringVariant label_;
  std::optional<huxerui::ImageVariant> icon_;
  std::optional<bool> selected_;
  std::function<void(bool)> on_changed_;
};

/// @brief Imperative text input field managing complete Core TextEditingValue and IME session state internally.
///
/// Direct user typing updates the internal TextEditingValue automatically (unless rejected by an optional input
/// filter) and invokes OnEditingValueChanged / OnTextChanged. Programmatic SetText() and SetEditingValue() update the
/// field without firing user-change events.
/// @code{.cpp}
/// auto email = HxMake<HxTextField>();
/// email->SetLabel("Email");
/// email->SetPlaceholder("you@example.com");
/// email->SetOnTextChanged(this, &LoginController::OnEmailChanged);
/// @endcode
class HxTextField : public HxView {
public:
  /// @brief Creates a text field initialized with plain UTF-8 text.
  /// @param text Initial valid UTF-8 text value.
  /// @throws std::invalid_argument If text is non-empty and not valid UTF-8.
  explicit HxTextField(std::string text = {});

  /// @brief Replaces the field's text with a collapsed caret at the end without firing change callbacks.
  /// @param text Valid UTF-8 text value.
  /// @throws std::invalid_argument If text is not valid UTF-8.
  void SetText(std::string text);

  /// @brief Returns the current UTF-8 text body.
  /// @return Borrowed reference to the current text string.
  const std::string& Text() const noexcept {
    return value_.text;
  }

  /// @brief Replaces the complete TextEditingValue (text, selection, IME composition) without firing change callbacks.
  /// @param value Complete controlled editing value.
  void SetEditingValue(huxerui::TextEditingValue value);

  /// @brief Returns the current complete TextEditingValue snapshot.
  /// @return Borrowed reference to the internal TextEditingValue.
  const huxerui::TextEditingValue& EditingValue() const noexcept {
    return value_;
  }

  /// @brief Sets the field label and accessible name.
  /// @param label Literal or localized label.
  void SetLabel(huxerui::StringVariant label);

  /// @brief Returns the configured field label.
  /// @return Current StringVariant label.
  const huxerui::StringVariant& Label() const noexcept {
    return label_;
  }

  /// @brief Sets placeholder text displayed when the field is empty.
  /// @param placeholder Literal or localized placeholder text.
  void SetPlaceholder(huxerui::StringVariant placeholder);

  /// @brief Returns the configured placeholder text.
  /// @return Current placeholder StringVariant.
  const huxerui::StringVariant& Placeholder() const noexcept {
    return placeholder_;
  }

  /// @brief Sets or clears a decorative leading icon.
  /// @param icon Optional leading image or vector icon.
  void SetLeadingIcon(std::optional<huxerui::ImageVariant> icon);

  /// @brief Sets or clears a decorative trailing icon.
  /// @param icon Optional trailing icon.
  void SetTrailingIcon(std::optional<huxerui::ImageVariant> icon);

  /// @brief Configures an interactive trailing icon button with an accessible label.
  /// @param icon Trailing image or vector icon.
  /// @param semantic_label Accessible label enabling SetOnTrailingIconClick().
  void SetTrailingActionIcon(huxerui::ImageVariant icon, huxerui::StringVariant semantic_label);

  /// @brief Selects the themed filled, outlined, or standard field surface.
  /// @param variant Visual variant, or std::nullopt for Theme default.
  void SetVariant(std::optional<huxerui::TextFieldVariant> variant);

  /// @brief Configures single-line or bounded/unbounded multiline behavior.
  /// @param limits SingleLine or MultiLine limits.
  void SetLineLimits(huxerui::TextFieldLineLimits limits);

  /// @brief Returns the configured line-limit behavior.
  /// @return Current TextFieldLineLimits value.
  const huxerui::TextFieldLineLimits& LineLimits() const noexcept {
    return line_limits_;
  }

  /// @brief Configures text direction and locale shaping override.
  /// @param shaping Shaping options.
  void SetShaping(huxerui::TextShapingOptions shaping);

  /// @brief Sets horizontal text alignment inside the input viewport.
  /// @param align Horizontal TextAlign mode.
  void SetTextAlign(huxerui::TextAlign align);

  /// @brief Sets vertical text alignment inside the input viewport.
  /// @param align Optional vertical TextVerticalAlign mode.
  void SetVerticalAlign(std::optional<huxerui::TextVerticalAlign> align);

  /// @brief Sets a maximum grapheme-cluster length limit.
  /// @param max_length Maximum length, or std::nullopt for unlimited input.
  void SetMaxLength(std::optional<std::size_t> max_length);

  /// @brief Returns the configured maximum grapheme-cluster length, if any.
  /// @return Optional length limit.
  const std::optional<std::size_t>& MaxLength() const noexcept {
    return max_length_;
  }

  /// @brief Sets validation feedback displayed by the field.
  /// @param validation Application-owned ValidationResult.
  void SetValidation(huxerui::ValidationResult validation);

  /// @brief Returns the current validation feedback.
  /// @return Current ValidationResult.
  const huxerui::ValidationResult& Validation() const noexcept {
    return validation_;
  }

  /// @brief Enables or disables masked password entry.
  /// @param secure True to mask text and suppress clipboard/semantic disclosure.
  void SetSecure(bool secure);

  /// @brief Reports whether masked password entry is enabled.
  /// @return True when secure entry is active.
  bool IsSecure() const noexcept {
    return input_configuration_.secure;
  }

  /// @brief Enables or disables read-only mode (preserves selection while preventing edits).
  /// @param read_only True for read-only; false for editable.
  void SetReadOnly(bool read_only);

  /// @brief Reports whether read-only mode is enabled.
  /// @return True when read-only mode is active.
  bool IsReadOnly() const noexcept {
    return input_configuration_.read_only;
  }

  /// @brief Replaces platform text-input configuration (keyboard type, capitalization, action, autocorrect).
  /// @param configuration TextInputConfiguration applied to the input session.
  void SetInputConfiguration(huxerui::TextInputConfiguration configuration);

  /// @brief Returns the current platform text-input configuration.
  /// @return Current TextInputConfiguration.
  const huxerui::TextInputConfiguration& InputConfiguration() const noexcept {
    return input_configuration_;
  }

  /// @brief Installs an optional synchronous filter deciding whether user edits are accepted.
  ///
  /// Return false from the predicate to reject a proposed TextEditingValue without modifying stored state.
  /// @param filter Predicate accepting the proposed TextEditingValue, or empty to accept all edits.
  void SetInputFilter(std::function<bool(const huxerui::TextEditingValue&)> filter);

  /// @brief Binds a callback invoked when user input changes the UTF-8 text string.
  /// @param handler Callback receiving the updated text, or empty to clear.
  void SetOnTextChanged(std::function<void(const std::string&)> handler);

  /// @brief Binds a weak-receiver callback invoked when user input changes the UTF-8 text string.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const std::string&).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnTextChanged(Receiver&& receiver, Callable&& callable) {
    SetOnTextChanged(std::function<void(const std::string&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds a callback invoked when user input updates text, selection, or IME composition.
  /// @param handler Callback receiving the complete TextEditingValue, or empty to clear.
  void SetOnEditingValueChanged(std::function<void(const huxerui::TextEditingValue&)> handler);

  /// @brief Binds a weak-receiver callback invoked when user input updates the complete TextEditingValue.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, const TextEditingValue&).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnEditingValueChanged(Receiver&& receiver, Callable&& callable) {
    SetOnEditingValueChanged(std::function<void(const huxerui::TextEditingValue&)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds a callback invoked when the user triggers the platform submission action (such as Enter).
  /// @param handler Callback invoked on submission, or empty to clear.
  void SetOnSubmitted(std::function<void()> handler);

  /// @brief Binds a weak-receiver submission callback.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnSubmitted(Receiver&& receiver, Callable&& callable) {
    SetOnSubmitted(
        std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

  /// @brief Binds a callback invoked when an interactive trailing icon is activated.
  /// @param handler Callback invoked on trailing icon click, or empty to clear.
  void SetOnTrailingIconClick(std::function<void()> handler);

  /// @brief Binds a weak-receiver trailing icon click callback.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnTrailingIconClick(Receiver&& receiver, Callable&& callable) {
    SetOnTrailingIconClick(
        std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  huxerui::TextEditingValue value_;
  huxerui::StringVariant label_;
  huxerui::StringVariant placeholder_;
  std::optional<huxerui::ImageVariant> leading_icon_;
  std::optional<huxerui::ImageVariant> trailing_icon_;
  std::optional<huxerui::StringVariant> trailing_icon_semantic_label_;
  std::optional<huxerui::TextFieldVariant> variant_;
  huxerui::TextFieldLineLimits line_limits_ = huxerui::TextFieldLineLimits::SingleLine();
  huxerui::TextShapingOptions shaping_;
  huxerui::TextAlign text_align_ = huxerui::TextAlign::Leading;
  std::optional<huxerui::TextVerticalAlign> vertical_align_;
  std::optional<std::size_t> max_length_;
  huxerui::ValidationResult validation_;
  huxerui::TextInputConfiguration input_configuration_;

  std::function<bool(const huxerui::TextEditingValue&)> input_filter_;
  std::function<void(const std::string&)> on_text_changed_;
  std::function<void(const huxerui::TextEditingValue&)> on_editing_value_changed_;
  std::function<void()> on_submitted_;
  std::function<void()> on_trailing_icon_click_;
};

/// @brief Imperative on/off switch control backed by HuxerUI Core Switch.
class HxSwitch : public HxView {
public:
  /// @brief Creates an unlabeled switch with the specified initial checked state.
  /// @param checked Initial checked state.
  explicit HxSwitch(bool checked = false);

  /// @brief Creates a labeled switch with the specified initial checked state.
  /// @param label Literal or localized switch label.
  /// @param checked Initial checked state.
  HxSwitch(huxerui::StringVariant label, bool checked = false);

  /// @brief Updates the checked state programmatically without firing OnChanged.
  /// @param checked New checked state.
  void SetChecked(bool checked);

  /// @brief Returns the current checked state.
  /// @return True when switched on; false when off.
  bool IsChecked() const noexcept {
    return checked_;
  }

  /// @brief Sets or clears the switch label.
  /// @param label Optional label string.
  void SetLabel(std::optional<huxerui::StringVariant> label);

  /// @brief Returns the configured switch label, if any.
  /// @return Optional StringVariant label.
  const std::optional<huxerui::StringVariant>& Label() const noexcept {
    return label_;
  }

  /// @brief Binds a callback invoked after user interaction toggles the switch.
  /// @param handler Callback receiving the new checked state, or empty to clear.
  void SetOnChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver callback invoked after user interaction toggles the switch.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  std::optional<huxerui::StringVariant> label_;
  bool checked_ = false;
  std::function<void(bool)> on_changed_;
};

/// @brief Imperative checkbox control backed by HuxerUI Core Checkbox.
class HxCheckbox : public HxView {
public:
  /// @brief Creates an unlabeled checkbox with the specified initial checked state.
  /// @param checked Initial checked state.
  explicit HxCheckbox(bool checked = false);

  /// @brief Creates a labeled checkbox with the specified initial checked state.
  /// @param label Literal or localized checkbox label.
  /// @param checked Initial checked state.
  HxCheckbox(huxerui::StringVariant label, bool checked = false);

  /// @brief Updates the checked state programmatically without firing OnChanged.
  /// @param checked New checked state.
  void SetChecked(bool checked);

  /// @brief Returns the current checked state.
  /// @return True when checked; false otherwise.
  bool IsChecked() const noexcept {
    return checked_;
  }

  /// @brief Sets or clears the checkbox label.
  /// @param label Optional label string.
  void SetLabel(std::optional<huxerui::StringVariant> label);

  /// @brief Returns the configured checkbox label, if any.
  /// @return Optional StringVariant label.
  const std::optional<huxerui::StringVariant>& Label() const noexcept {
    return label_;
  }

  /// @brief Binds a callback invoked after user interaction changes the checkbox state.
  /// @param handler Callback receiving the new checked state, or empty to clear.
  void SetOnChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver callback invoked after user interaction changes the checkbox state.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  std::optional<huxerui::StringVariant> label_;
  bool checked_ = false;
  std::function<void(bool)> on_changed_;
};

/// @brief Imperative radio button control backed by HuxerUI Core RadioButton.
///
/// Group exclusivity remains application-owned (update sibling radio buttons inside OnChanged).
class HxRadioButton : public HxView {
public:
  /// @brief Creates an unlabeled radio button.
  /// @param selected Initial selected state.
  explicit HxRadioButton(bool selected = false);

  /// @brief Creates a labeled radio button.
  /// @param label Literal or localized radio button label.
  /// @param selected Initial selected state.
  HxRadioButton(huxerui::StringVariant label, bool selected = false);

  /// @brief Updates the selected state programmatically without firing OnChanged.
  /// @param selected New selected state.
  void SetSelected(bool selected);

  /// @brief Returns the current selected state.
  /// @return True when selected; false otherwise.
  bool IsSelected() const noexcept {
    return selected_;
  }

  /// @brief Sets or clears the radio button label.
  /// @param label Optional label string.
  void SetLabel(std::optional<huxerui::StringVariant> label);

  /// @brief Returns the configured radio button label, if any.
  /// @return Optional StringVariant label.
  const std::optional<huxerui::StringVariant>& Label() const noexcept {
    return label_;
  }

  /// @brief Binds a callback invoked when the user requests a selection change.
  /// @param handler Callback receiving the proposed selected state, or empty to clear.
  void SetOnChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver callback invoked when the user requests a selection change.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  std::optional<huxerui::StringVariant> label_;
  bool selected_ = false;
  std::function<void(bool)> on_changed_;
};

/// @brief Imperative continuous slider backed by HuxerUI Core Slider.
class HxSlider : public HxView {
public:
  /// @brief Creates a slider with initial value and finite increasing range.
  /// @param value Initial finite value.
  /// @param minimum Lower range bound (default 0.0).
  /// @param maximum Upper range bound (default 1.0, must be greater than minimum).
  /// @throws std::invalid_argument If value, minimum, or maximum is non-finite or minimum >= maximum.
  explicit HxSlider(float value = 0.0F, float minimum = 0.0F, float maximum = 1.0F);

  /// @brief Updates the slider value programmatically without firing OnChanged.
  /// @param value New finite slider value.
  /// @throws std::invalid_argument If value is non-finite.
  void SetValue(float value);

  /// @brief Returns the current slider value.
  /// @return Current numeric value.
  float Value() const noexcept {
    return value_;
  }

  /// @brief Sets the finite increasing range [minimum, maximum].
  /// @param minimum Lower range bound.
  /// @param maximum Upper range bound (must be strictly greater than minimum).
  /// @throws std::invalid_argument If bounds are non-finite or minimum >= maximum.
  void SetRange(float minimum, float maximum);

  /// @brief Returns the lower range bound.
  /// @return Minimum slider value.
  float Minimum() const noexcept {
    return minimum_;
  }

  /// @brief Returns the upper range bound.
  /// @return Maximum slider value.
  float Maximum() const noexcept {
    return maximum_;
  }

  /// @brief Sets or clears the positive step increment used to quantize user adjustments.
  /// @param step Positive step increment, or std::nullopt for continuous adjustment.
  /// @throws std::invalid_argument If step is present and not finite and positive.
  void SetStep(std::optional<float> step);

  /// @brief Returns the configured positive step increment, if any.
  /// @return Optional step increment.
  const std::optional<float>& Step() const noexcept {
    return step_;
  }

  /// @brief Binds a callback invoked while user interaction updates the slider value.
  /// @param handler Callback receiving the new value, or empty to clear.
  void SetOnChanged(std::function<void(float)> handler);

  /// @brief Binds a weak-receiver callback invoked while user interaction updates the slider value.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, float).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(
        std::function<void(float)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

  /// @brief Binds a callback invoked when a slider adjustment starts.
  /// @param handler Callback receiving the initial value, or empty to clear.
  void SetOnStarted(std::function<void(float)> handler);

  /// @brief Binds a weak-receiver callback invoked when a slider adjustment starts.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, float).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnStarted(Receiver&& receiver, Callable&& callable) {
    SetOnStarted(
        std::function<void(float)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

  /// @brief Binds a callback invoked when a slider adjustment commits its final value.
  /// @param handler Callback receiving the committed value, or empty to clear.
  void SetOnCommitted(std::function<void(float)> handler);

  /// @brief Binds a weak-receiver callback invoked when a slider adjustment commits its final value.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, float).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnCommitted(Receiver&& receiver, Callable&& callable) {
    SetOnCommitted(
        std::function<void(float)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

  /// @brief Binds a callback invoked when a pointer slider adjustment is canceled.
  /// @param handler Callback invoked on cancellation, or empty to clear.
  void SetOnCanceled(std::function<void()> handler);

  /// @brief Binds a weak-receiver callback invoked when a pointer slider adjustment is canceled.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking Receiver&.
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnCanceled(Receiver&& receiver, Callable&& callable) {
    SetOnCanceled(
        std::function<void()>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  float value_ = 0.0F;
  float minimum_ = 0.0F;
  float maximum_ = 1.0F;
  std::optional<float> step_;
  std::function<void(float)> on_changed_;
  std::function<void(float)> on_started_;
  std::function<void(float)> on_committed_;
  std::function<void()> on_canceled_;
};

/// @brief Imperative mutually exclusive segmented choice control backed by HuxerUI Core SegmentedButton.
class HxSegmentedControl : public HxView {
public:
  /// @brief Creates a segmented control from text labels and an initial selected index.
  /// @param labels Non-empty list of segment labels.
  /// @param selected_index Initial zero-based selected index.
  explicit HxSegmentedControl(std::vector<huxerui::StringVariant> labels = {}, std::size_t selected_index = 0);

  /// @brief Creates a segmented control from rich SegmentedButtonItem descriptors.
  /// @param items Ordered segment items.
  /// @param selected_index Initial zero-based selected index.
  explicit HxSegmentedControl(std::vector<huxerui::SegmentedButtonItem> items, std::size_t selected_index = 0);

  /// @brief Replaces all segments with plain text labels.
  /// @param labels Ordered segment labels.
  void SetLabels(std::vector<huxerui::StringVariant> labels);

  /// @brief Replaces all segments with rich SegmentedButtonItem descriptors.
  /// @param items Ordered segment items.
  void SetItems(std::vector<huxerui::SegmentedButtonItem> items);

  /// @brief Returns the configured segment item descriptors.
  /// @return Borrowed reference to the segment items vector.
  const std::vector<huxerui::SegmentedButtonItem>& Items() const noexcept {
    return items_;
  }

  /// @brief Updates the selected segment index programmatically without firing OnChanged.
  /// @param index Zero-based selected index.
  void SetSelectedIndex(std::size_t index);

  /// @brief Returns the currently selected zero-based index.
  /// @return Selected index.
  std::size_t SelectedIndex() const noexcept {
    return selected_index_;
  }

  /// @brief Binds a callback invoked when the user selects a different segment.
  /// @param handler Callback receiving the selected index, or empty to clear.
  void SetOnChanged(std::function<void(std::size_t)> handler);

  /// @brief Binds a weak-receiver callback invoked when the user selects a different segment.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, std::size_t).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(std::function<void(std::size_t)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

protected:
  huxerui::View BuildView() override;

private:
  std::vector<huxerui::SegmentedButtonItem> items_;
  std::size_t selected_index_ = 0;
  std::function<void(std::size_t)> on_changed_;
};

/// @brief Imperative dropdown selector backed by HuxerUI Core Select.
class HxSelect : public HxView {
public:
  /// @brief Creates a dropdown selector from text options and an initial selected index.
  /// @param options Ordered option labels.
  /// @param selected_index Initial zero-based selected index.
  explicit HxSelect(std::vector<huxerui::StringVariant> options = {}, std::size_t selected_index = 0);

  /// @brief Replaces the list of selectable options.
  /// @param options Ordered option labels.
  void SetOptions(std::vector<huxerui::StringVariant> options);

  /// @brief Returns the current option labels.
  /// @return Borrowed reference to the option vector.
  const std::vector<huxerui::StringVariant>& Options() const noexcept {
    return options_;
  }

  /// @brief Updates the selected option index programmatically without firing OnChanged.
  /// @param index Zero-based selected index.
  void SetSelectedIndex(std::size_t index);

  /// @brief Returns the currently selected zero-based option index.
  /// @return Selected index.
  std::size_t SelectedIndex() const noexcept {
    return selected_index_;
  }

  /// @brief Sets the field label and accessible name.
  /// @param label Literal or localized label.
  void SetLabel(huxerui::StringVariant label);

  /// @brief Returns the configured selector label.
  /// @return Current StringVariant label.
  const huxerui::StringVariant& Label() const noexcept {
    return label_;
  }

  /// @brief Sets validation feedback displayed by the selector.
  /// @param validation Application-owned ValidationResult.
  void SetValidation(huxerui::ValidationResult validation);

  /// @brief Returns the configured validation feedback.
  /// @return Current ValidationResult.
  const huxerui::ValidationResult& Validation() const noexcept {
    return validation_;
  }

  /// @brief Binds a callback invoked when the user chooses an option.
  /// @param handler Callback receiving the chosen index, or empty to clear.
  void SetOnChanged(std::function<void(std::size_t)> handler);

  /// @brief Binds a weak-receiver callback invoked when the user chooses an option.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, std::size_t).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnChanged(Receiver&& receiver, Callable&& callable) {
    SetOnChanged(std::function<void(std::size_t)>(
        HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable))
    ));
  }

  /// @brief Binds a callback observing popup open/close state changes.
  /// @param handler Callback receiving true on open and false on close start, or empty to clear.
  void SetOnExpandedChanged(std::function<void(bool)> handler);

  /// @brief Binds a weak-receiver callback observing popup open/close state changes.
  /// @tparam Receiver Object type accepted by HxWeakBind().
  /// @tparam Callable Member function pointer or callable taking (Receiver&, bool).
  /// @param receiver Target receiver tracked weakly.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  template <class Receiver, class Callable>
  void SetOnExpandedChanged(Receiver&& receiver, Callable&& callable) {
    SetOnExpandedChanged(
        std::function<void(bool)>(HxWeakBind(std::forward<Receiver>(receiver), std::forward<Callable>(callable)))
    );
  }

protected:
  huxerui::View BuildView() override;

private:
  std::vector<huxerui::StringVariant> options_;
  std::size_t selected_index_ = 0;
  huxerui::StringVariant label_;
  huxerui::ValidationResult validation_;
  std::function<void(std::size_t)> on_changed_;
  std::function<void(bool)> on_expanded_changed_;
};

/// @brief Linear progress indicator backed by HuxerUI Core ProgressBar.
class HxProgressBar : public HxView {
public:
  /// @brief Creates an indeterminate or determinate linear progress bar.
  /// @param progress Optional normalized progress in [0, 1]; std::nullopt renders indeterminate progress.
  explicit HxProgressBar(std::optional<float> progress = std::nullopt);

  /// @brief Sets determinate progress or clears it to enter indeterminate mode.
  /// @param progress Optional normalized progress value in [0, 1].
  void SetProgress(std::optional<float> progress);

  /// @brief Returns the configured progress value, or std::nullopt when indeterminate.
  /// @return Optional progress value.
  std::optional<float> Progress() const noexcept {
    return progress_;
  }

protected:
  huxerui::View BuildView() override;

private:
  std::optional<float> progress_;
};

/// @brief Circular progress indicator backed by HuxerUI Core ProgressCircle.
class HxProgressCircle : public HxView {
public:
  /// @brief Creates an indeterminate or determinate circular progress indicator.
  /// @param progress Optional normalized progress in [0, 1]; std::nullopt renders indeterminate progress.
  explicit HxProgressCircle(std::optional<float> progress = std::nullopt);

  /// @brief Sets determinate progress or clears it to enter indeterminate mode.
  /// @param progress Optional normalized progress value in [0, 1].
  void SetProgress(std::optional<float> progress);

  /// @brief Returns the configured progress value, or std::nullopt when indeterminate.
  /// @return Optional progress value.
  std::optional<float> Progress() const noexcept {
    return progress_;
  }

protected:
  huxerui::View BuildView() override;

private:
  std::optional<float> progress_;
};

} // namespace huxerui::mvc
